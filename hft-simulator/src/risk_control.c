#include "risk_control.h"
#include "utils.h"
#include <stdlib.h>
#include <math.h>

// 创建风控控制器
RiskController* risk_controller_create(const RiskLimits *limits) {
    RiskController *rc = (RiskController*)malloc(sizeof(RiskController));
    if (!rc) {
        log_message(LOG_ERROR, "Failed to allocate risk controller");
        return NULL;
    }

    rc->limits = *limits;
    rc->order_count_current_second = 0;
    rc->last_check_time = get_timestamp_us();
    rc->total_rejected = 0;

    pthread_mutex_init(&rc->lock, NULL);

    log_message(LOG_INFO, "Risk controller created");
    return rc;
}

// 检查订单
int risk_check_order(RiskController *rc, const Order *order, const Strategy *strategy) {
    if (!rc || !order || !strategy) return -1;

    pthread_mutex_lock(&rc->lock);

    // 检查订单金额
    double order_value = order->price * order->volume;
    if (order_value > rc->limits.max_order_value) {
        log_message(LOG_WARN, "Order rejected: value %.2f exceeds limit %.2f",
                    order_value, rc->limits.max_order_value);
        rc->total_rejected++;
        pthread_mutex_unlock(&rc->lock);
        return -1;
    }

    // 检查持仓限制
    double new_position = strategy->position;
    if (order->side == ORDER_SIDE_BUY) {
        new_position += order->volume;
    } else {
        new_position -= order->volume;
    }

    if (fabs(new_position) > rc->limits.max_position) {
        log_message(LOG_WARN, "Order rejected: position %.2f exceeds limit %.2f",
                    fabs(new_position), rc->limits.max_position);
        rc->total_rejected++;
        pthread_mutex_unlock(&rc->lock);
        return -1;
    }

    // 检查频率限制
    uint64_t current_time = get_timestamp_us();
    if (current_time - rc->last_check_time > 1000000) {
        // 新的一秒
        rc->order_count_current_second = 0;
        rc->last_check_time = current_time;
    }

    rc->order_count_current_second++;
    if (rc->order_count_current_second > rc->limits.max_orders_per_second) {
        log_message(LOG_WARN, "Order rejected: exceeds rate limit");
        rc->total_rejected++;
        pthread_mutex_unlock(&rc->lock);
        return -1;
    }

    pthread_mutex_unlock(&rc->lock);
    return 0;
}

// 检查持仓
int risk_check_position(RiskController *rc, const Strategy *strategy) {
    if (!rc || !strategy) return -1;

    pthread_mutex_lock(&rc->lock);

    // 检查亏损限制
    double unrealized_pnl = strategy->capital - 1000000.0;  // 假设初始资金100万
    if (unrealized_pnl < -rc->limits.max_loss) {
        log_message(LOG_ERROR, "Position check failed: loss %.2f exceeds limit %.2f",
                    -unrealized_pnl, rc->limits.max_loss);
        pthread_mutex_unlock(&rc->lock);
        return -1;
    }

    pthread_mutex_unlock(&rc->lock);
    return 0;
}

// 更新指标
void risk_update_metrics(RiskController *rc) {
    if (!rc) return;

    pthread_mutex_lock(&rc->lock);

    uint64_t current_time = get_timestamp_us();
    if (current_time - rc->last_check_time > 1000000) {
        rc->order_count_current_second = 0;
        rc->last_check_time = current_time;
    }

    pthread_mutex_unlock(&rc->lock);
}

// 打印风控统计
void risk_print_stats(RiskController *rc) {
    if (!rc) return;

    pthread_mutex_lock(&rc->lock);

    printf("\n=== Risk Control Statistics ===\n");
    printf("Total rejected orders: %d\n", rc->total_rejected);
    printf("Current order rate: %d/sec\n", rc->order_count_current_second);

    pthread_mutex_unlock(&rc->lock);
}

// 销毁风控控制器
void risk_controller_destroy(RiskController *rc) {
    if (!rc) return;

    pthread_mutex_destroy(&rc->lock);
    free(rc);

    log_message(LOG_INFO, "Risk controller destroyed");
}
