#ifndef BACKTEST_H
#define BACKTEST_H

#include <stdint.h>
#include <pthread.h>
#include "market_data.h"

// 回测数据条目
typedef struct {
    MarketTick tick;
    uint64_t original_timestamp;  // 原始时间戳（微秒）
} BacktestEntry;

// 回测数据加载器
typedef struct {
    BacktestEntry *entries;       // 数据数组
    size_t count;                 // 当前数据条数
    size_t capacity;              // 数组容量
    size_t current_index;         // 当前回放位置
} BacktestLoader;

// 回测线程上下文
typedef struct {
    BacktestLoader *loader;
    MarketDataQueue *queue;
    volatile int *running;
    double speed_multiplier;      // 回放速度倍数
} BacktestContext;

// 创建回测加载器
BacktestLoader* backtest_loader_create(void);

// 销毁回测加载器
void backtest_loader_destroy(BacktestLoader *loader);

// 从CSV文件加载数据
int backtest_load_csv(BacktestLoader *loader, const char *csv_file);

// 回测数据生成线程
void* backtest_data_generator(void *arg);

#endif // BACKTEST_H
