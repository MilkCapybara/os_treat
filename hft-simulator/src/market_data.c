#include "market_data.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>

// 创建行情队列
MarketDataQueue* market_queue_create(int capacity) {
    MarketDataQueue *queue = (MarketDataQueue*)malloc(sizeof(MarketDataQueue));
    if (!queue) {
        log_message(LOG_ERROR, "Failed to allocate market queue");
        return NULL;
    }

    queue->ticks = (MarketTick*)malloc(sizeof(MarketTick) * capacity);
    if (!queue->ticks) {
        log_message(LOG_ERROR, "Failed to allocate market queue buffer");
        free(queue);
        return NULL;
    }

    queue->capacity = capacity;
    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;

    pthread_mutex_init(&queue->lock, NULL);
    pthread_cond_init(&queue->not_empty, NULL);
    pthread_cond_init(&queue->not_full, NULL);

    log_message(LOG_INFO, "Market data queue created: capacity=%d", capacity);
    return queue;
}

// 入队
int market_queue_push(MarketDataQueue *queue, const MarketTick *tick) {
    if (!queue || !tick) return -1;

    pthread_mutex_lock(&queue->lock);

    while (queue->count >= queue->capacity) {
        pthread_cond_wait(&queue->not_full, &queue->lock);
    }

    memcpy(&queue->ticks[queue->tail], tick, sizeof(MarketTick));
    queue->tail = (queue->tail + 1) % queue->capacity;
    queue->count++;

    pthread_cond_signal(&queue->not_empty);
    pthread_mutex_unlock(&queue->lock);

    return 0;
}

// 出队
int market_queue_pop(MarketDataQueue *queue, MarketTick *tick, int timeout_ms) {
    if (!queue || !tick) return -1;

    pthread_mutex_lock(&queue->lock);

    if (timeout_ms > 0) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += timeout_ms / 1000;
        ts.tv_nsec += (timeout_ms % 1000) * 1000000;
        if (ts.tv_nsec >= 1000000000) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000;
        }

        while (queue->count == 0) {
            if (pthread_cond_timedwait(&queue->not_empty, &queue->lock, &ts) != 0) {
                pthread_mutex_unlock(&queue->lock);
                return -1;
            }
        }
    } else {
        while (queue->count == 0) {
            pthread_cond_wait(&queue->not_empty, &queue->lock);
        }
    }

    memcpy(tick, &queue->ticks[queue->head], sizeof(MarketTick));
    queue->head = (queue->head + 1) % queue->capacity;
    queue->count--;

    pthread_cond_signal(&queue->not_full);
    pthread_mutex_unlock(&queue->lock);

    return 0;
}

// 销毁队列
void market_queue_destroy(MarketDataQueue *queue) {
    if (!queue) return;

    pthread_mutex_destroy(&queue->lock);
    pthread_cond_destroy(&queue->not_empty);
    pthread_cond_destroy(&queue->not_full);
    free(queue->ticks);
    free(queue);

    log_message(LOG_INFO, "Market data queue destroyed");
}

// 生成单个tick
MarketTick generate_tick(const char *symbol, double *current_price, double volatility) {
    MarketTick tick;

    strncpy(tick.symbol, symbol, sizeof(tick.symbol) - 1);
    tick.symbol[sizeof(tick.symbol) - 1] = '\0';

    // 随机游走模型
    double change = random_double(-volatility, volatility);
    *current_price *= (1.0 + change);

    tick.price = *current_price;
    tick.bid_price = tick.price * 0.9999;
    tick.ask_price = tick.price * 1.0001;
    tick.bid_volume = random_int(100, 1000);
    tick.ask_volume = random_int(100, 1000);
    tick.timestamp = get_timestamp_us();

    return tick;
}

// 行情生成线程
void* market_data_generator(void *arg) {
    MarketContext *ctx = (MarketContext*)arg;

    log_message(LOG_INFO, "Market data generator started: thread=%d, symbol=%s",
                ctx->thread_id, ctx->symbol);

    while (*ctx->running) {
        MarketTick tick = generate_tick(ctx->symbol, &ctx->current_price, ctx->volatility);

        if (market_queue_push(ctx->queue, &tick) != 0) {
            log_message(LOG_WARN, "Failed to push market tick");
        }

        // 休眠指定间隔
        usleep((useconds_t)(ctx->tick_interval * 1000));
    }

    log_message(LOG_INFO, "Market data generator stopped: thread=%d", ctx->thread_id);
    return NULL;
}
