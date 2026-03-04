#ifndef RISK_CONTROL_H
#define RISK_CONTROL_H

#include <pthread.h>
#include "strategy.h"
#include "lockfree_queue.h"

// 风险限制
typedef struct {
    double max_position;
    double max_order_value;
    int max_orders_per_second;
    double max_loss;
} RiskLimits;

// 风控控制器
typedef struct {
    RiskLimits limits;
    pthread_mutex_t lock;
    int order_count_current_second;
    uint64_t last_check_time;
    int total_rejected;
} RiskController;

// 创建风控控制器
RiskController* risk_controller_create(const RiskLimits *limits);

// 检查订单
int risk_check_order(RiskController *rc, const Order *order, const Strategy *strategy);

// 检查持仓
int risk_check_position(RiskController *rc, const Strategy *strategy);

// 更新指标
void risk_update_metrics(RiskController *rc);

// 打印风控统计
void risk_print_stats(RiskController *rc);

// 销毁风控控制器
void risk_controller_destroy(RiskController *rc);

#endif // RISK_CONTROL_H
