#include "strategy.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

// 创建策略
Strategy* strategy_create(int id, StrategyType type, const char *symbol, double capital) {
    Strategy *s = (Strategy*)malloc(sizeof(Strategy));
    if (!s) {
        log_message(LOG_ERROR, "Failed to allocate strategy");
        return NULL;
    }

    s->strategy_id = id;
    s->type = type;
    strncpy(s->symbol, symbol, sizeof(s->symbol) - 1);
    s->symbol[sizeof(s->symbol) - 1] = '\0';
    s->position = 0.0;
    s->capital = capital;
    s->avg_cost = 0.0;
    s->order_count = 0;

    pthread_mutex_init(&s->position_lock, NULL);

    const char *type_str[] = {"MEAN_REVERSION", "MOMENTUM", "MARKET_MAKING"};
    log_message(LOG_INFO, "Strategy created: id=%d, type=%s, symbol=%s",
                id, type_str[type], symbol);

    return s;
}

// 生成交易信号 - 均值回归
Order* generate_signal_mean_reversion(Strategy *s, const MarketTick *tick) {
    static double price_history[20] = {0};
    static int history_count = 0;

    // 更新价格历史
    if (history_count < 20) {
        price_history[history_count++] = tick->price;
        return NULL;
    }

    // 计算移动平均
    double sum = 0.0;
    for (int i = 0; i < 20; i++) {
        sum += price_history[i];
    }
    double ma = sum / 20.0;

    // 更新历史
    for (int i = 0; i < 19; i++) {
        price_history[i] = price_history[i + 1];
    }
    price_history[19] = tick->price;

    // 生成信号
    double deviation = (tick->price - ma) / ma;

    if (deviation < -0.01 && s->position < 500) {
        // 价格低于均值，买入
        Order *order = (Order*)malloc(sizeof(Order));
        strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
        order->price = tick->ask_price;
        order->volume = 100;
        order->side = ORDER_SIDE_BUY;
        order->order_id = s->order_count++;
        order->timestamp = get_timestamp_us();
        order->strategy_id = s->strategy_id;
        return order;
    } else if (deviation > 0.01 && s->position > -500) {
        // 价格高于均值，卖出
        Order *order = (Order*)malloc(sizeof(Order));
        strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
        order->price = tick->bid_price;
        order->volume = 100;
        order->side = ORDER_SIDE_SELL;
        order->order_id = s->order_count++;
        order->timestamp = get_timestamp_us();
        order->strategy_id = s->strategy_id;
        return order;
    }

    return NULL;
}

// 生成交易信号 - 动量策略
Order* generate_signal_momentum(Strategy *s, const MarketTick *tick) {
    static double last_price = 0.0;
    static int trend_count = 0;

    if (last_price == 0.0) {
        last_price = tick->price;
        return NULL;
    }

    double change = (tick->price - last_price) / last_price;

    if (change > 0.005) {
        trend_count++;
    } else if (change < -0.005) {
        trend_count--;
    }

    last_price = tick->price;

    // 趋势强度达到阈值
    if (trend_count >= 3 && s->position < 500) {
        trend_count = 0;
        Order *order = (Order*)malloc(sizeof(Order));
        strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
        order->price = tick->ask_price;
        order->volume = 100;
        order->side = ORDER_SIDE_BUY;
        order->order_id = s->order_count++;
        order->timestamp = get_timestamp_us();
        order->strategy_id = s->strategy_id;
        return order;
    } else if (trend_count <= -3 && s->position > -500) {
        trend_count = 0;
        Order *order = (Order*)malloc(sizeof(Order));
        strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
        order->price = tick->bid_price;
        order->volume = 100;
        order->side = ORDER_SIDE_SELL;
        order->order_id = s->order_count++;
        order->timestamp = get_timestamp_us();
        order->strategy_id = s->strategy_id;
        return order;
    }

    return NULL;
}

// 生成交易信号 - 做市策略
Order* generate_signal_market_making(Strategy *s, const MarketTick *tick) {
    // 简单做市：在买卖价差中间挂单
    double mid_price = (tick->bid_price + tick->ask_price) / 2.0;
    double spread = tick->ask_price - tick->bid_price;

    // 如果价差足够大，尝试做市
    if (spread > mid_price * 0.0002) {
        // 随机选择买或卖
        if (random_int(0, 1) == 0 && s->position < 500) {
            Order *order = (Order*)malloc(sizeof(Order));
            strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
            order->price = tick->bid_price + spread * 0.3;
            order->volume = 50;
            order->side = ORDER_SIDE_BUY;
            order->order_id = s->order_count++;
            order->timestamp = get_timestamp_us();
            order->strategy_id = s->strategy_id;
            return order;
        } else if (s->position > -500) {
            Order *order = (Order*)malloc(sizeof(Order));
            strncpy(order->symbol, tick->symbol, sizeof(order->symbol));
            order->price = tick->ask_price - spread * 0.3;
            order->volume = 50;
            order->side = ORDER_SIDE_SELL;
            order->order_id = s->order_count++;
            order->timestamp = get_timestamp_us();
            order->strategy_id = s->strategy_id;
            return order;
        }
    }

    return NULL;
}

// 更新持仓
int update_position(Strategy *s, const Order *order, int filled_volume) {
    if (!s || !order) return -1;

    pthread_mutex_lock(&s->position_lock);

    if (order->side == ORDER_SIDE_BUY) {
        s->position += filled_volume;
        s->capital -= order->price * filled_volume;
    } else {
        s->position -= filled_volume;
        s->capital += order->price * filled_volume;
    }

    pthread_mutex_unlock(&s->position_lock);

    return 0;
}

// 策略线程
void* strategy_thread(void *arg) {
    StrategyContext *ctx = (StrategyContext*)arg;
    Strategy *s = ctx->strategy;

    log_message(LOG_INFO, "Strategy thread started: id=%d", s->strategy_id);

    while (*ctx->running) {
        MarketTick tick;
        if (market_queue_pop(ctx->market_queue, &tick, 100) != 0) {
            continue;
        }

        // 只处理本策略关注的股票
        if (strcmp(tick.symbol, s->symbol) != 0) {
            continue;
        }

        // 根据策略类型生成信号
        Order *order = NULL;
        switch (s->type) {
            case STRATEGY_MEAN_REVERSION:
                order = generate_signal_mean_reversion(s, &tick);
                break;
            case STRATEGY_MOMENTUM:
                order = generate_signal_momentum(s, &tick);
                break;
            case STRATEGY_MARKET_MAKING:
                order = generate_signal_market_making(s, &tick);
                break;
        }

        // 发送订单
        if (order) {
            if (lfqueue_enqueue(ctx->order_queue, order) != 0) {
                log_message(LOG_WARN, "Failed to enqueue order");
            }
            free(order);
        }
    }

    log_message(LOG_INFO, "Strategy thread stopped: id=%d", s->strategy_id);
    return NULL;
}

// 销毁策略
void strategy_destroy(Strategy *s) {
    if (!s) return;

    pthread_mutex_destroy(&s->position_lock);
    free(s);

    log_message(LOG_INFO, "Strategy destroyed");
}
