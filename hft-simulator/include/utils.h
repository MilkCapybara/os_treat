#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>
#include <stdio.h>
#include <time.h>

// 日志级别
typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR
} LogLevel;

// 系统配置
typedef struct {
    int num_strategies;
    int num_market_threads;
    int simulation_duration;
    int order_queue_size;
    double tick_interval;
    double initial_capital;
    double max_position;
    double max_order_value;
    int max_orders_per_second;
    double max_loss;
    int report_interval;
    int pool_block_size;
    int pool_block_count;

    // 回测配置
    int backtest_mode;              // 0=模拟, 1=回测
    char backtest_csv_file[256];    // CSV文件路径
    double backtest_speed;          // 回放速度倍数
} SystemConfig;

// 获取微秒级时间戳
uint64_t get_timestamp_us(void);

// 获取毫秒级时间戳
uint64_t get_timestamp_ms(void);

// 日志输出
void log_message(LogLevel level, const char *format, ...);

// 配置文件解析
int parse_config(const char *filename, SystemConfig *config);

// 生成随机双精度浮点数 [min, max]
double random_double(double min, double max);

// 生成随机整数 [min, max]
int random_int(int min, int max);

// 设置线程CPU亲和性
int set_thread_affinity(int cpu_id);

// 初始化随机数种子
void init_random(void);

#endif // UTILS_H
