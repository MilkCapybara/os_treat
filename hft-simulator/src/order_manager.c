#include "order_manager.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>

// 创建订单簿
OrderBook* orderbook_create(void) {
    OrderBook *book = (OrderBook*)malloc(sizeof(OrderBook));
    if (!book) {
        log_message(LOG_ERROR, "Failed to allocate order book");
        return NULL;
    }

    book->buy_orders = NULL;
    book->sell_orders = NULL;
    book->total_orders = 0;
    book->active_orders = 0;

    pthread_rwlock_init(&book->rwlock, NULL);

    log_message(LOG_INFO, "Order book created");
    return book;
}

// 添加订单
int orderbook_add(OrderBook *book, const Order *order) {
    if (!book || !order) return -1;

    OrderNode *node = (OrderNode*)malloc(sizeof(OrderNode));
    if (!node) {
        log_message(LOG_ERROR, "Failed to allocate order node");
        return -1;
    }

    memcpy(&node->order, order, sizeof(Order));
    node->status = ORDER_NEW;
    node->filled_volume = 0;
    node->next = NULL;

    pthread_rwlock_wrlock(&book->rwlock);

    if (order->side == ORDER_SIDE_BUY) {
        // 插入买单链表（价格从高到低）
        OrderNode **curr = &book->buy_orders;
        while (*curr && (*curr)->order.price >= order->price) {
            curr = &(*curr)->next;
        }
        node->next = *curr;
        *curr = node;
    } else {
        // 插入卖单链表（价格从低到高）
        OrderNode **curr = &book->sell_orders;
        while (*curr && (*curr)->order.price <= order->price) {
            curr = &(*curr)->next;
        }
        node->next = *curr;
        *curr = node;
    }

    book->total_orders++;
    book->active_orders++;

    pthread_rwlock_unlock(&book->rwlock);

    return 0;
}

// 查找订单
OrderNode* orderbook_find(OrderBook *book, uint64_t order_id) {
    if (!book) return NULL;

    pthread_rwlock_rdlock(&book->rwlock);

    OrderNode *node = book->buy_orders;
    while (node) {
        if (node->order.order_id == order_id) {
            pthread_rwlock_unlock(&book->rwlock);
            return node;
        }
        node = node->next;
    }

    node = book->sell_orders;
    while (node) {
        if (node->order.order_id == order_id) {
            pthread_rwlock_unlock(&book->rwlock);
            return node;
        }
        node = node->next;
    }

    pthread_rwlock_unlock(&book->rwlock);
    return NULL;
}

// 取消订单
int orderbook_cancel(OrderBook *book, uint64_t order_id) {
    if (!book) return -1;

    pthread_rwlock_wrlock(&book->rwlock);

    // 在买单中查找
    OrderNode **curr = &book->buy_orders;
    while (*curr) {
        if ((*curr)->order.order_id == order_id) {
            OrderNode *node = *curr;
            *curr = node->next;
            free(node);
            book->active_orders--;
            pthread_rwlock_unlock(&book->rwlock);
            return 0;
        }
        curr = &(*curr)->next;
    }

    // 在卖单中查找
    curr = &book->sell_orders;
    while (*curr) {
        if ((*curr)->order.order_id == order_id) {
            OrderNode *node = *curr;
            *curr = node->next;
            free(node);
            book->active_orders--;
            pthread_rwlock_unlock(&book->rwlock);
            return 0;
        }
        curr = &(*curr)->next;
    }

    pthread_rwlock_unlock(&book->rwlock);
    return -1;
}

// 更新订单状态
int orderbook_update_status(OrderBook *book, uint64_t order_id, OrderStatus status, int filled_volume) {
    if (!book) return -1;

    pthread_rwlock_wrlock(&book->rwlock);

    OrderNode *node = book->buy_orders;
    while (node) {
        if (node->order.order_id == order_id) {
            node->status = status;
            node->filled_volume = filled_volume;
            pthread_rwlock_unlock(&book->rwlock);
            return 0;
        }
        node = node->next;
    }

    node = book->sell_orders;
    while (node) {
        if (node->order.order_id == order_id) {
            node->status = status;
            node->filled_volume = filled_volume;
            pthread_rwlock_unlock(&book->rwlock);
            return 0;
        }
        node = node->next;
    }

    pthread_rwlock_unlock(&book->rwlock);
    return -1;
}

// 获取最优买单
OrderNode* orderbook_get_best_bid(OrderBook *book) {
    if (!book) return NULL;

    pthread_rwlock_rdlock(&book->rwlock);
    OrderNode *node = book->buy_orders;
    pthread_rwlock_unlock(&book->rwlock);

    return node;
}

// 获取最优卖单
OrderNode* orderbook_get_best_ask(OrderBook *book) {
    if (!book) return NULL;

    pthread_rwlock_rdlock(&book->rwlock);
    OrderNode *node = book->sell_orders;
    pthread_rwlock_unlock(&book->rwlock);

    return node;
}

// 打印订单簿
void orderbook_print(OrderBook *book) {
    if (!book) return;

    pthread_rwlock_rdlock(&book->rwlock);

    printf("\n=== Order Book ===\n");
    printf("Total orders: %d, Active: %d\n", book->total_orders, book->active_orders);

    printf("\nBuy Orders:\n");
    OrderNode *node = book->buy_orders;
    int count = 0;
    while (node && count < 5) {
        printf("  Price: %.2f, Volume: %d\n", node->order.price, node->order.volume);
        node = node->next;
        count++;
    }

    printf("\nSell Orders:\n");
    node = book->sell_orders;
    count = 0;
    while (node && count < 5) {
        printf("  Price: %.2f, Volume: %d\n", node->order.price, node->order.volume);
        node = node->next;
        count++;
    }

    pthread_rwlock_unlock(&book->rwlock);
}

// 销毁订单簿
void orderbook_destroy(OrderBook *book) {
    if (!book) return;

    pthread_rwlock_wrlock(&book->rwlock);

    OrderNode *node = book->buy_orders;
    while (node) {
        OrderNode *next = node->next;
        free(node);
        node = next;
    }

    node = book->sell_orders;
    while (node) {
        OrderNode *next = node->next;
        free(node);
        node = next;
    }

    pthread_rwlock_unlock(&book->rwlock);
    pthread_rwlock_destroy(&book->rwlock);
    free(book);

    log_message(LOG_INFO, "Order book destroyed");
}
