#ifndef LOCKFREE_QUEUE_H
#define LOCKFREE_QUEUE_H

#include <stdint.h>
#include <stdatomic.h>

// 订单类型
typedef enum {
    ORDER_SIDE_BUY,
    ORDER_SIDE_SELL
} OrderSide;

// 订单结构
typedef struct {
    char symbol[16];
    double price;
    int volume;
    OrderSide side;
    uint64_t order_id;
    uint64_t timestamp;
    int strategy_id;
} Order;

// 队列节点
typedef struct {
    _Atomic uint64_t sequence;
    Order data;
} QueueNode;

// 无锁队列
typedef struct {
    QueueNode *buffer;
    int capacity;
    int mask;
    char padding1[64];  // 避免false sharing
    _Atomic uint64_t head;
    char padding2[64];
    _Atomic uint64_t tail;
    char padding3[64];
} LockFreeQueue;

// 创建无锁队列
LockFreeQueue* lfqueue_create(int capacity);

// 入队
int lfqueue_enqueue(LockFreeQueue *queue, const Order *order);

// 出队
int lfqueue_dequeue(LockFreeQueue *queue, Order *order);

// 获取队列大小
int lfqueue_size(LockFreeQueue *queue);

// 销毁队列
void lfqueue_destroy(LockFreeQueue *queue);

#endif // LOCKFREE_QUEUE_H
