#ifndef ORDER_MANAGER_H
#define ORDER_MANAGER_H

#include <pthread.h>
#include "lockfree_queue.h"

// 订单状态
typedef enum {
    ORDER_NEW,
    ORDER_PENDING,
    ORDER_PARTIAL_FILLED,
    ORDER_FILLED,
    ORDER_CANCELLED,
    ORDER_REJECTED
} OrderStatus;

// 订单节点
typedef struct OrderNode {
    Order order;
    OrderStatus status;
    int filled_volume;
    struct OrderNode *next;
} OrderNode;

// 订单簿
typedef struct {
    OrderNode *buy_orders;
    OrderNode *sell_orders;
    pthread_rwlock_t rwlock;
    int total_orders;
    int active_orders;
} OrderBook;

// 创建订单簿
OrderBook* orderbook_create(void);

// 添加订单
int orderbook_add(OrderBook *book, const Order *order);

// 查找订单
OrderNode* orderbook_find(OrderBook *book, uint64_t order_id);

// 取消订单
int orderbook_cancel(OrderBook *book, uint64_t order_id);

// 更新订单状态
int orderbook_update_status(OrderBook *book, uint64_t order_id, OrderStatus status, int filled_volume);

// 获取最优买单
OrderNode* orderbook_get_best_bid(OrderBook *book);

// 获取最优卖单
OrderNode* orderbook_get_best_ask(OrderBook *book);

// 打印订单簿
void orderbook_print(OrderBook *book);

// 销毁订单簿
void orderbook_destroy(OrderBook *book);

#endif // ORDER_MANAGER_H
