#ifndef MONITOR_H
#define MONITOR_H

#include <stdint.h>
#include <pthread.h>

// 性能指标
typedef struct {
    uint64_t total_orders;
    uint64_t total_trades;
    uint64_t total_latency_us;
    uint64_t min_latency_us;
    uint64_t max_latency_us;
    double avg_latency_us;
    double throughput;
    uint64_t start_time;
    pthread_mutex_t lock;
} PerformanceMetrics;

// 监控器
typedef struct {
    PerformanceMetrics metrics;
    volatile int *running;
    int report_interval;
} Monitor;

// 创建监控器
Monitor* monitor_create(int report_interval);

// 监控线程
void* monitor_thread(void *arg);

// 记录订单
void monitor_record_order(Monitor *m, uint64_t latency_us);

// 记录成交
void monitor_record_trade(Monitor *m);

// 打印报告
void monitor_print_report(Monitor *m);

// 打印最终报告
void monitor_print_final_report(Monitor *m);

// 销毁监控器
void monitor_destroy(Monitor *m);

#endif // MONITOR_H
