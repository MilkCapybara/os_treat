#ifndef MATCH_ENGINE_H
#define MATCH_ENGINE_H

#include <pthread.h>
#include "order_manager.h"
#include "lockfree_queue.h"
#include "monitor.h"

// 成交记录
typedef struct {
    uint64_t trade_id;
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    char symbol[16];
    double price;
    int volume;
    uint64_t timestamp;
} Trade;

// 成交日志
typedef struct {
    Trade *trades;
    int capacity;
    int count;
    pthread_mutex_t lock;
} TradeLog;

// 撮合引擎
typedef struct {
    OrderBook *orderbook;
    LockFreeQueue *order_queue;
    TradeLog *trade_log;
    Monitor *monitor;
    volatile int *running;
    uint64_t match_count;
    uint64_t next_trade_id;
} MatchEngine;

// 创建撮合引擎
MatchEngine* match_engine_create(OrderBook *orderbook, LockFreeQueue *order_queue, Monitor *monitor, int trade_log_capacity);

// 撮合引擎线程
void* match_engine_thread(void *arg);

// 撮合单个订单
int match_order(MatchEngine *engine, Order *order);

// 创建成交记录
Trade* create_trade(const Order *buy, const Order *sell, double price, int volume);

// 记录成交
void log_trade(TradeLog *log, const Trade *trade);

// 打印成交日志
void print_trade_log(TradeLog *log);

// 销毁撮合引擎
void match_engine_destroy(MatchEngine *engine);

#endif // MATCH_ENGINE_H
