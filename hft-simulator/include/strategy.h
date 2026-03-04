#ifndef STRATEGY_H
#define STRATEGY_H

#include <pthread.h>
#include "market_data.h"
#include "lockfree_queue.h"

// 策略类型
typedef enum {
    STRATEGY_MEAN_REVERSION,
    STRATEGY_MOMENTUM,
    STRATEGY_MARKET_MAKING
} StrategyType;

// 策略结构
typedef struct {
    int strategy_id;
    StrategyType type;
    char symbol[16];
    double position;
    double capital;
    double avg_cost;
    uint64_t order_count;
    pthread_mutex_t position_lock;
} Strategy;

// 策略上下文
typedef struct {
    Strategy *strategy;
    MarketDataQueue *market_queue;
    LockFreeQueue *order_queue;
    volatile int *running;
} StrategyContext;

// 创建策略
Strategy* strategy_create(int id, StrategyType type, const char *symbol, double capital);

// 策略线程
void* strategy_thread(void *arg);

// 生成交易信号 - 均值回归
Order* generate_signal_mean_reversion(Strategy *s, const MarketTick *tick);

// 生成交易信号 - 动量策略
Order* generate_signal_momentum(Strategy *s, const MarketTick *tick);

// 生成交易信号 - 做市策略
Order* generate_signal_market_making(Strategy *s, const MarketTick *tick);

// 更新持仓
int update_position(Strategy *s, const Order *order, int filled_volume);

// 销毁策略
void strategy_destroy(Strategy *s);

#endif // STRATEGY_H
