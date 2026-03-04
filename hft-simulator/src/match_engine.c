#include "match_engine.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>

// 创建撮合引擎
MatchEngine* match_engine_create(OrderBook *orderbook, LockFreeQueue *order_queue, Monitor *monitor, int trade_log_capacity) {
    MatchEngine *engine = (MatchEngine*)malloc(sizeof(MatchEngine));
    if (!engine) {
        log_message(LOG_ERROR, "Failed to allocate match engine");
        return NULL;
    }

    engine->orderbook = orderbook;
    engine->order_queue = order_queue;
    engine->monitor = monitor;
    engine->match_count = 0;
    engine->next_trade_id = 1;

    // 创建成交日志
    engine->trade_log = (TradeLog*)malloc(sizeof(TradeLog));
    if (!engine->trade_log) {
        log_message(LOG_ERROR, "Failed to allocate trade log");
        free(engine);
        return NULL;
    }

    engine->trade_log->trades = (Trade*)malloc(sizeof(Trade) * trade_log_capacity);
    if (!engine->trade_log->trades) {
        log_message(LOG_ERROR, "Failed to allocate trade log buffer");
        free(engine->trade_log);
        free(engine);
        return NULL;
    }

    engine->trade_log->capacity = trade_log_capacity;
    engine->trade_log->count = 0;
    pthread_mutex_init(&engine->trade_log->lock, NULL);

    log_message(LOG_INFO, "Match engine created");
    return engine;
}

// 创建成交记录
Trade* create_trade(const Order *buy, const Order *sell, double price, int volume) {
    Trade *trade = (Trade*)malloc(sizeof(Trade));
    if (!trade) return NULL;

    trade->buy_order_id = buy->order_id;
    trade->sell_order_id = sell->order_id;
    strncpy(trade->symbol, buy->symbol, sizeof(trade->symbol));
    trade->price = price;
    trade->volume = volume;
    trade->timestamp = get_timestamp_us();

    return trade;
}

// 记录成交
void log_trade(TradeLog *log, const Trade *trade) {
    if (!log || !trade) return;

    pthread_mutex_lock(&log->lock);

    if (log->count < log->capacity) {
        memcpy(&log->trades[log->count], trade, sizeof(Trade));
        log->trades[log->count].trade_id = log->count + 1;
        log->count++;
    }

    pthread_mutex_unlock(&log->lock);
}

// 撮合单个订单
int match_order(MatchEngine *engine, Order *order) {
    if (!engine || !order) return -1;

    // 先添加到订单簿
    orderbook_add(engine->orderbook, order);

    // 尝试撮合
    if (order->side == ORDER_SIDE_BUY) {
        OrderNode *best_ask = orderbook_get_best_ask(engine->orderbook);
        if (best_ask && best_ask->order.price <= order->price) {
            // 可以成交
            int volume = (order->volume < best_ask->order.volume) ?
                         order->volume : best_ask->order.volume;

            Trade *trade = create_trade(order, &best_ask->order, best_ask->order.price, volume);
            if (trade) {
                trade->trade_id = engine->next_trade_id++;
                log_trade(engine->trade_log, trade);

                // 通知监控模块
                if (engine->monitor) {
                    monitor_record_trade(engine->monitor);
                }

                free(trade);
            }

            // 更新订单状态
            if (volume == best_ask->order.volume) {
                orderbook_cancel(engine->orderbook, best_ask->order.order_id);
            }

            engine->match_count++;
            return volume;
        }
    } else {
        OrderNode *best_bid = orderbook_get_best_bid(engine->orderbook);
        if (best_bid && best_bid->order.price >= order->price) {
            // 可以成交
            int volume = (order->volume < best_bid->order.volume) ?
                         order->volume : best_bid->order.volume;

            Trade *trade = create_trade(&best_bid->order, order, best_bid->order.price, volume);
            if (trade) {
                trade->trade_id = engine->next_trade_id++;
                log_trade(engine->trade_log, trade);

                // 通知监控模块
                if (engine->monitor) {
                    monitor_record_trade(engine->monitor);
                }

                free(trade);
            }

            // 更新订单状态
            if (volume == best_bid->order.volume) {
                orderbook_cancel(engine->orderbook, best_bid->order.order_id);
            }

            engine->match_count++;
            return volume;
        }
    }

    return 0;
}

// 撮合引擎线程
void* match_engine_thread(void *arg) {
    MatchEngine *engine = (MatchEngine*)arg;

    log_message(LOG_INFO, "Match engine thread started");

    while (*engine->running) {
        Order order;
        if (lfqueue_dequeue(engine->order_queue, &order) == 0) {
            uint64_t start_time = get_timestamp_us();
            match_order(engine, &order);
            uint64_t latency = get_timestamp_us() - start_time;

            // 通知监控模块记录订单
            if (engine->monitor) {
                monitor_record_order(engine->monitor, latency);
            }

            if (latency > 100) {
                log_message(LOG_WARN, "High matching latency: %llu us", (unsigned long long)latency);
            }
        }
    }

    log_message(LOG_INFO, "Match engine thread stopped: total_matches=%lu", engine->match_count);
    return NULL;
}

// 打印成交日志
void print_trade_log(TradeLog *log) {
    if (!log) return;

    pthread_mutex_lock(&log->lock);

    printf("\n=== Trade Log ===\n");
    printf("Total trades: %d\n\n", log->count);

    int display_count = (log->count < 10) ? log->count : 10;
    for (int i = 0; i < display_count; i++) {
        Trade *t = &log->trades[i];
        printf("Trade #%llu: %s @ %.2f x %d\n",
               (unsigned long long)t->trade_id, t->symbol, t->price, t->volume);
    }

    pthread_mutex_unlock(&log->lock);
}

// 销毁撮合引擎
void match_engine_destroy(MatchEngine *engine) {
    if (!engine) return;

    if (engine->trade_log) {
        pthread_mutex_destroy(&engine->trade_log->lock);
        free(engine->trade_log->trades);
        free(engine->trade_log);
    }

    free(engine);
    log_message(LOG_INFO, "Match engine destroyed");
}
