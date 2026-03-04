#ifndef MARKET_DATA_H
#define MARKET_DATA_H

#include <stdint.h>
#include <pthread.h>

// 市场行情数据
typedef struct {
    char symbol[16];
    double price;
    double bid_price;
    double ask_price;
    int bid_volume;
    int ask_volume;
    uint64_t timestamp;
} MarketTick;

// 行情队列
typedef struct {
    MarketTick *ticks;
    int capacity;
    int head;
    int tail;
    int count;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} MarketDataQueue;

// 行情生成器上下文
typedef struct {
    int thread_id;
    char symbol[16];
    double current_price;
    double volatility;
    MarketDataQueue *queue;
    volatile int *running;
    double tick_interval;
} MarketContext;

// 创建行情队列
MarketDataQueue* market_queue_create(int capacity);

// 入队
int market_queue_push(MarketDataQueue *queue, const MarketTick *tick);

// 出队
int market_queue_pop(MarketDataQueue *queue, MarketTick *tick, int timeout_ms);

// 销毁队列
void market_queue_destroy(MarketDataQueue *queue);

// 行情生成线程
void* market_data_generator(void *arg);

// 生成单个tick
MarketTick generate_tick(const char *symbol, double *current_price, double volatility);

#endif // MARKET_DATA_H
