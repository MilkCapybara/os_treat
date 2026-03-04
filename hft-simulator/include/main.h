#ifndef MAIN_H
#define MAIN_H

#include <pthread.h>
#include "utils.h"
#include "market_data.h"
#include "lockfree_queue.h"
#include "strategy.h"
#include "order_manager.h"
#include "match_engine.h"
#include "risk_control.h"
#include "monitor.h"
#include "memory_pool.h"
#include "backtest.h"

// 系统上下文
typedef struct {
    SystemConfig config;

    // 线程
    pthread_t *strategy_threads;
    pthread_t *market_threads;
    pthread_t match_thread;
    pthread_t monitor_thread;

    // 核心组件
    MarketDataQueue *market_queue;
    LockFreeQueue *order_queue;
    OrderBook *orderbook;
    MatchEngine *match_engine;
    RiskController *risk_controller;
    Monitor *monitor;
    MemoryPool *memory_pool;

    // 策略
    Strategy **strategies;
    StrategyContext *strategy_contexts;

    // 行情
    MarketContext *market_contexts;

    // 回测
    BacktestLoader *backtest_loader;
    BacktestContext *backtest_context;

    // 运行标志
    volatile int running;
} SystemContext;

// 系统初始化
int system_init(SystemContext *ctx, const char *config_file);

// 系统启动
void system_start(SystemContext *ctx);

// 系统关闭
void system_shutdown(SystemContext *ctx);

// 信号处理
void signal_handler(int signum);

#endif // MAIN_H
