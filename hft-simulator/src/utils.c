#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/time.h>

// 获取微秒级时间戳
uint64_t get_timestamp_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

// 获取毫秒级时间戳
uint64_t get_timestamp_ms(void) {
    return get_timestamp_us() / 1000;
}

// 日志输出
void log_message(LogLevel level, const char *format, ...) {
    const char *level_str[] = {"DEBUG", "INFO", "WARN", "ERROR"};

    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm *tm_info = localtime(&tv.tv_sec);

    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);

    fprintf(stderr, "[%s.%06d] [%s] ", time_buf, (int)tv.tv_usec, level_str[level]);

    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fprintf(stderr, "\n");
    fflush(stderr);
}

// 简单的配置文件解析
int parse_config(const char *filename, SystemConfig *config) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        log_message(LOG_ERROR, "Cannot open config file: %s", filename);
        return -1;
    }

    // 设置默认值
    config->num_strategies = 4;
    config->num_market_threads = 2;
    config->simulation_duration = 60;
    config->order_queue_size = 4096;
    config->tick_interval = 1.0;
    config->initial_capital = 1000000.0;
    config->max_position = 1000.0;
    config->max_order_value = 100000.0;
    config->max_orders_per_second = 1000;
    config->max_loss = 50000.0;
    config->report_interval = 5;
    config->pool_block_size = 256;
    config->pool_block_count = 10000;

    // 回测默认值
    config->backtest_mode = 0;
    strncpy(config->backtest_csv_file, "data/backtest_data.csv", sizeof(config->backtest_csv_file));
    config->backtest_speed = 1.0;

    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        // 跳过注释和空行
        if (line[0] == '#' || line[0] == '\n' || line[0] == '[') {
            continue;
        }

        char key[64], value[64];
        if (sscanf(line, "%s = %s", key, value) == 2) {
            if (strcmp(key, "simulation_duration") == 0) {
                config->simulation_duration = atoi(value);
            } else if (strcmp(key, "num_strategies") == 0) {
                config->num_strategies = atoi(value);
            } else if (strcmp(key, "num_market_threads") == 0) {
                config->num_market_threads = atoi(value);
            } else if (strcmp(key, "order_queue_size") == 0) {
                config->order_queue_size = atoi(value);
            } else if (strcmp(key, "tick_interval") == 0) {
                config->tick_interval = atof(value);
            } else if (strcmp(key, "initial_capital") == 0) {
                config->initial_capital = atof(value);
            } else if (strcmp(key, "max_position") == 0) {
                config->max_position = atof(value);
            } else if (strcmp(key, "max_order_value") == 0) {
                config->max_order_value = atof(value);
            } else if (strcmp(key, "max_orders_per_second") == 0) {
                config->max_orders_per_second = atoi(value);
            } else if (strcmp(key, "max_loss") == 0) {
                config->max_loss = atof(value);
            } else if (strcmp(key, "report_interval") == 0) {
                config->report_interval = atoi(value);
            } else if (strcmp(key, "pool_block_size") == 0) {
                config->pool_block_size = atoi(value);
            } else if (strcmp(key, "pool_block_count") == 0) {
                config->pool_block_count = atoi(value);
            } else if (strcmp(key, "backtest_mode") == 0) {
                config->backtest_mode = atoi(value);
            } else if (strcmp(key, "backtest_csv_file") == 0) {
                strncpy(config->backtest_csv_file, value, sizeof(config->backtest_csv_file) - 1);
                config->backtest_csv_file[sizeof(config->backtest_csv_file) - 1] = '\0';
            } else if (strcmp(key, "backtest_speed") == 0) {
                config->backtest_speed = atof(value);
            }
        }
    }

    fclose(fp);
    log_message(LOG_INFO, "Config loaded successfully");
    return 0;
}

// 生成随机双精度浮点数
double random_double(double min, double max) {
    double scale = rand() / (double)RAND_MAX;
    return min + scale * (max - min);
}

// 生成随机整数
int random_int(int min, int max) {
    return min + rand() % (max - min + 1);
}

// 设置线程CPU亲和性 (macOS不支持pthread_setaffinity_np)
int set_thread_affinity(int cpu_id) {
    (void)cpu_id;  // macOS上不支持，忽略参数
    // 在Linux上可以使用pthread_setaffinity_np
    return 0;
}

// 初始化随机数种子
void init_random(void) {
    srand((unsigned int)time(NULL));
}
