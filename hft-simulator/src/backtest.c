#include "backtest.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define INITIAL_CAPACITY 10000

// 创建回测加载器
BacktestLoader* backtest_loader_create(void) {
    BacktestLoader *loader = (BacktestLoader*)malloc(sizeof(BacktestLoader));
    if (!loader) {
        log_message(LOG_ERROR, "Failed to allocate backtest loader");
        return NULL;
    }

    loader->entries = (BacktestEntry*)malloc(sizeof(BacktestEntry) * INITIAL_CAPACITY);
    if (!loader->entries) {
        log_message(LOG_ERROR, "Failed to allocate backtest entries");
        free(loader);
        return NULL;
    }

    loader->count = 0;
    loader->capacity = INITIAL_CAPACITY;
    loader->current_index = 0;

    return loader;
}

// 销毁回测加载器
void backtest_loader_destroy(BacktestLoader *loader) {
    if (loader) {
        if (loader->entries) {
            free(loader->entries);
        }
        free(loader);
    }
}

// 动态扩容
static int backtest_loader_expand(BacktestLoader *loader) {
    size_t new_capacity = loader->capacity * 2;
    BacktestEntry *new_entries = (BacktestEntry*)realloc(loader->entries,
                                                          sizeof(BacktestEntry) * new_capacity);
    if (!new_entries) {
        log_message(LOG_ERROR, "Failed to expand backtest loader capacity");
        return -1;
    }

    loader->entries = new_entries;
    loader->capacity = new_capacity;
    log_message(LOG_DEBUG, "Expanded backtest loader capacity to %zu", new_capacity);
    return 0;
}

// 从CSV文件加载数据
int backtest_load_csv(BacktestLoader *loader, const char *csv_file) {
    FILE *fp = fopen(csv_file, "r");
    if (!fp) {
        log_message(LOG_ERROR, "Cannot open backtest CSV file: %s", csv_file);
        return -1;
    }

    log_message(LOG_INFO, "Loading backtest data from: %s", csv_file);

    char line[512];
    int line_num = 0;
    int valid_entries = 0;

    // 跳过表头
    if (fgets(line, sizeof(line), fp)) {
        line_num++;
    }

    while (fgets(line, sizeof(line), fp)) {
        line_num++;

        // 跳过空行和注释
        if (line[0] == '\n' || line[0] == '#') {
            continue;
        }

        // 检查是否需要扩容
        if (loader->count >= loader->capacity) {
            if (backtest_loader_expand(loader) != 0) {
                fclose(fp);
                return -1;
            }
        }

        BacktestEntry *entry = &loader->entries[loader->count];

        // 解析CSV行: timestamp,symbol,price,bid_price,ask_price,bid_volume,ask_volume
        int ret = sscanf(line, "%llu,%7[^,],%lf,%lf,%lf,%d,%d",
                        &entry->original_timestamp,
                        entry->tick.symbol,
                        &entry->tick.price,
                        &entry->tick.bid_price,
                        &entry->tick.ask_price,
                        &entry->tick.bid_volume,
                        &entry->tick.ask_volume);

        if (ret != 7) {
            log_message(LOG_WARN, "Invalid CSV format at line %d, skipping", line_num);
            continue;
        }

        // 设置时间戳（回放时会重新设置）
        entry->tick.timestamp = entry->original_timestamp;

        // 基本数据验证
        if (entry->tick.price <= 0 || entry->tick.bid_price <= 0 ||
            entry->tick.ask_price <= 0 || entry->tick.bid_volume < 0 ||
            entry->tick.ask_volume < 0) {
            log_message(LOG_WARN, "Invalid data at line %d, skipping", line_num);
            continue;
        }

        loader->count++;
        valid_entries++;
    }

    fclose(fp);

    if (valid_entries == 0) {
        log_message(LOG_ERROR, "No valid entries loaded from CSV file");
        return -1;
    }

    log_message(LOG_INFO, "Loaded %d valid entries from %d lines", valid_entries, line_num);
    return 0;
}

// 回测数据生成线程
void* backtest_data_generator(void *arg) {
    BacktestContext *ctx = (BacktestContext*)arg;
    BacktestLoader *loader = ctx->loader;

    if (loader->count == 0) {
        log_message(LOG_ERROR, "No backtest data to replay");
        return NULL;
    }

    log_message(LOG_INFO, "Starting backtest replay with speed %.1fx", ctx->speed_multiplier);

    uint64_t start_time = get_timestamp_us();
    uint64_t first_timestamp = loader->entries[0].original_timestamp;
    size_t last_progress = 0;

    while (*ctx->running && loader->current_index < loader->count) {
        BacktestEntry *entry = &loader->entries[loader->current_index];

        // 计算应该等待的时间
        uint64_t elapsed_real = get_timestamp_us() - start_time;
        uint64_t elapsed_sim = (uint64_t)((entry->original_timestamp - first_timestamp) / ctx->speed_multiplier);

        if (elapsed_sim > elapsed_real) {
            usleep(elapsed_sim - elapsed_real);
        }

        // 更新时间戳为当前时间
        MarketTick tick = entry->tick;
        tick.timestamp = get_timestamp_us();

        // 推送到行情队列
        if (market_queue_push(ctx->queue, &tick) != 0) {
            log_message(LOG_WARN, "Failed to push backtest tick to queue");
        }

        loader->current_index++;

        // 打印进度（每10%）
        size_t progress = (loader->current_index * 100) / loader->count;
        if (progress >= last_progress + 10) {
            log_message(LOG_INFO, "Backtest replay progress: %zu%% (%zu/%zu)",
                       progress, loader->current_index, loader->count);
            last_progress = progress;
        }
    }

    if (loader->current_index >= loader->count) {
        log_message(LOG_INFO, "Backtest replay completed: %zu entries replayed", loader->count);
    }

    return NULL;
}
