#include "main.h"
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// 全局系统上下文（用于信号处理）
static SystemContext *g_ctx = NULL;

// 信号处理函数
void signal_handler(int signum) {
    if (signum == SIGINT || signum == SIGTERM) {
        log_message(LOG_INFO, "Received signal %d, shutting down...", signum);
        if (g_ctx) {
            g_ctx->running = 0;
        }
    }
}

// 系统初始化
int system_init(SystemContext *ctx, const char *config_file) {
    log_message(LOG_INFO, "Initializing system...");

    // 解析配置文件
    if (parse_config(config_file, &ctx->config) != 0) {
        log_message(LOG_ERROR, "Failed to parse config file");
        return -1;
    }

    // 初始化随机数
    init_random();

    // 创建行情队列
    ctx->market_queue = market_queue_create(1000);
    if (!ctx->market_queue) {
        log_message(LOG_ERROR, "Failed to create market queue");
        return -1;
    }

    // 创建订单队列
    ctx->order_queue = lfqueue_create(ctx->config.order_queue_size);
    if (!ctx->order_queue) {
        log_message(LOG_ERROR, "Failed to create order queue");
        return -1;
    }

    // 创建订单簿
    ctx->orderbook = orderbook_create();
    if (!ctx->orderbook) {
        log_message(LOG_ERROR, "Failed to create orderbook");
        return -1;
    }

    // 创建监控器（需要在撮合引擎之前创建）
    ctx->monitor = monitor_create(ctx->config.report_interval);
    if (!ctx->monitor) {
        log_message(LOG_ERROR, "Failed to create monitor");
        return -1;
    }
    ctx->monitor->running = &ctx->running;

    // 创建撮合引擎
    ctx->match_engine = match_engine_create(ctx->orderbook, ctx->order_queue, ctx->monitor, 10000);
    if (!ctx->match_engine) {
        log_message(LOG_ERROR, "Failed to create match engine");
        return -1;
    }
    ctx->match_engine->running = &ctx->running;

    // 创建风控控制器
    RiskLimits limits = {
        .max_position = ctx->config.max_position,
        .max_order_value = ctx->config.max_order_value,
        .max_orders_per_second = ctx->config.max_orders_per_second,
        .max_loss = ctx->config.max_loss
    };
    ctx->risk_controller = risk_controller_create(&limits);
    if (!ctx->risk_controller) {
        log_message(LOG_ERROR, "Failed to create risk controller");
        return -1;
    }

    // 创建内存池
    ctx->memory_pool = mempool_create(ctx->config.pool_block_size, ctx->config.pool_block_count);
    if (!ctx->memory_pool) {
        log_message(LOG_ERROR, "Failed to create memory pool");
        return -1;
    }

    // 创建策略
    const char *symbols[] = {"AAPL", "GOOGL", "MSFT", "TSLA"};
    StrategyType types[] = {STRATEGY_MEAN_REVERSION, STRATEGY_MOMENTUM,
                            STRATEGY_MARKET_MAKING, STRATEGY_MEAN_REVERSION};

    ctx->strategies = (Strategy**)malloc(sizeof(Strategy*) * ctx->config.num_strategies);
    ctx->strategy_contexts = (StrategyContext*)malloc(sizeof(StrategyContext) * ctx->config.num_strategies);

    for (int i = 0; i < ctx->config.num_strategies; i++) {
        ctx->strategies[i] = strategy_create(i, types[i % 4], symbols[i % 4], ctx->config.initial_capital);
        if (!ctx->strategies[i]) {
            log_message(LOG_ERROR, "Failed to create strategy %d", i);
            return -1;
        }

        ctx->strategy_contexts[i].strategy = ctx->strategies[i];
        ctx->strategy_contexts[i].market_queue = ctx->market_queue;
        ctx->strategy_contexts[i].order_queue = ctx->order_queue;
        ctx->strategy_contexts[i].running = &ctx->running;
    }

    // 初始化回测或模拟模式
    ctx->backtest_loader = NULL;
    ctx->backtest_context = NULL;

    if (ctx->config.backtest_mode) {
        // 回测模式
        log_message(LOG_INFO, "Initializing backtest mode");

        ctx->backtest_loader = backtest_loader_create();
        if (!ctx->backtest_loader) {
            log_message(LOG_ERROR, "Failed to create backtest loader");
            return -1;
        }

        if (backtest_load_csv(ctx->backtest_loader, ctx->config.backtest_csv_file) != 0) {
            log_message(LOG_ERROR, "Failed to load backtest data");
            return -1;
        }

        ctx->backtest_context = (BacktestContext*)malloc(sizeof(BacktestContext));
        if (!ctx->backtest_context) {
            log_message(LOG_ERROR, "Failed to allocate backtest context");
            return -1;
        }

        ctx->backtest_context->loader = ctx->backtest_loader;
        ctx->backtest_context->queue = ctx->market_queue;
        ctx->backtest_context->running = &ctx->running;
        ctx->backtest_context->speed_multiplier = ctx->config.backtest_speed;

        // 回测模式只需要1个行情线程
        ctx->market_threads = (pthread_t*)malloc(sizeof(pthread_t));
    } else {
        // 模拟模式
        log_message(LOG_INFO, "Initializing simulation mode");

        ctx->market_contexts = (MarketContext*)malloc(sizeof(MarketContext) * ctx->config.num_market_threads);
        for (int i = 0; i < ctx->config.num_market_threads; i++) {
            ctx->market_contexts[i].thread_id = i;
            strncpy(ctx->market_contexts[i].symbol, symbols[i % 4], sizeof(ctx->market_contexts[i].symbol));
            ctx->market_contexts[i].current_price = 100.0;
            ctx->market_contexts[i].volatility = 0.02;
            ctx->market_contexts[i].queue = ctx->market_queue;
            ctx->market_contexts[i].running = &ctx->running;
            ctx->market_contexts[i].tick_interval = ctx->config.tick_interval;
        }

        ctx->market_threads = (pthread_t*)malloc(sizeof(pthread_t) * ctx->config.num_market_threads);
    }

    // 分配策略线程数组
    ctx->strategy_threads = (pthread_t*)malloc(sizeof(pthread_t) * ctx->config.num_strategies);

    ctx->running = 1;

    log_message(LOG_INFO, "System initialized successfully");
    return 0;
}

// 系统启动
void system_start(SystemContext *ctx) {
    log_message(LOG_INFO, "Starting system...");

    // 启动行情线程（回测或模拟）
    if (ctx->config.backtest_mode) {
        pthread_create(&ctx->market_threads[0], NULL, backtest_data_generator, ctx->backtest_context);
        log_message(LOG_INFO, "Backtest data generator started");
    } else {
        for (int i = 0; i < ctx->config.num_market_threads; i++) {
            pthread_create(&ctx->market_threads[i], NULL, market_data_generator, &ctx->market_contexts[i]);
        }
        log_message(LOG_INFO, "Market data generators started");
    }

    // 启动策略线程
    for (int i = 0; i < ctx->config.num_strategies; i++) {
        pthread_create(&ctx->strategy_threads[i], NULL, strategy_thread, &ctx->strategy_contexts[i]);
    }

    // 启动撮合引擎线程
    pthread_create(&ctx->match_thread, NULL, match_engine_thread, ctx->match_engine);

    // 启动监控线程
    pthread_create(&ctx->monitor_thread, NULL, monitor_thread, ctx->monitor);

    log_message(LOG_INFO, "All threads started");

    // 运行指定时长
    log_message(LOG_INFO, "Simulation will run for %d seconds", ctx->config.simulation_duration);
    sleep(ctx->config.simulation_duration);

    // 停止系统
    log_message(LOG_INFO, "Simulation time completed, stopping system...");
    ctx->running = 0;
}

// 系统关闭
void system_shutdown(SystemContext *ctx) {
    log_message(LOG_INFO, "Shutting down system...");

    // 等待所有线程结束
    if (ctx->config.backtest_mode) {
        pthread_join(ctx->market_threads[0], NULL);
    } else {
        for (int i = 0; i < ctx->config.num_market_threads; i++) {
            pthread_join(ctx->market_threads[i], NULL);
        }
    }

    for (int i = 0; i < ctx->config.num_strategies; i++) {
        pthread_join(ctx->strategy_threads[i], NULL);
    }

    pthread_join(ctx->match_thread, NULL);
    pthread_join(ctx->monitor_thread, NULL);

    log_message(LOG_INFO, "All threads stopped");

    // 打印最终报告
    monitor_print_final_report(ctx->monitor);
    print_trade_log(ctx->match_engine->trade_log);
    risk_print_stats(ctx->risk_controller);

    // 清理资源
    for (int i = 0; i < ctx->config.num_strategies; i++) {
        strategy_destroy(ctx->strategies[i]);
    }
    free(ctx->strategies);
    free(ctx->strategy_contexts);

    if (ctx->market_contexts) {
        free(ctx->market_contexts);
    }

    free(ctx->strategy_threads);
    free(ctx->market_threads);

    // 清理回测资源
    if (ctx->backtest_context) {
        free(ctx->backtest_context);
    }
    if (ctx->backtest_loader) {
        backtest_loader_destroy(ctx->backtest_loader);
    }

    match_engine_destroy(ctx->match_engine);
    orderbook_destroy(ctx->orderbook);
    lfqueue_destroy(ctx->order_queue);
    market_queue_destroy(ctx->market_queue);
    risk_controller_destroy(ctx->risk_controller);
    monitor_destroy(ctx->monitor);
    mempool_destroy(ctx->memory_pool);

    log_message(LOG_INFO, "System shutdown complete");
}

int main(int argc, char *argv[]) {
    printf("\n");
    printf("╔════════════════════════════════════════════════╗\n");
    printf("║   High-Frequency Trading Simulator v1.0       ║\n");
    printf("║   Concurrency & Synchronization Control       ║\n");
    printf("╚════════════════════════════════════════════════╝\n");
    printf("\n");

    const char *config_file = "config.ini";
    if (argc > 1) {
        config_file = argv[1];
    }

    SystemContext ctx;
    memset(&ctx, 0, sizeof(SystemContext));
    g_ctx = &ctx;

    // 注册信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // 初始化系统
    if (system_init(&ctx, config_file) != 0) {
        log_message(LOG_ERROR, "System initialization failed");
        return 1;
    }

    // 启动系统
    system_start(&ctx);

    // 关闭系统
    system_shutdown(&ctx);

    printf("\n");
    printf("╔════════════════════════════════════════════════╗\n");
    printf("║         Simulation Complete. Goodbye!         ║\n");
    printf("╚════════════════════════════════════════════════╝\n");
    printf("\n");

    return 0;
}
