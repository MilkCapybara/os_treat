#include "lockfree_queue.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>

// 创建无锁队列
LockFreeQueue* lfqueue_create(int capacity) {
    // 容量必须是2的幂
    if ((capacity & (capacity - 1)) != 0) {
        log_message(LOG_ERROR, "Queue capacity must be power of 2");
        return NULL;
    }

    LockFreeQueue *queue = (LockFreeQueue*)malloc(sizeof(LockFreeQueue));
    if (!queue) {
        log_message(LOG_ERROR, "Failed to allocate queue structure");
        return NULL;
    }

    queue->buffer = (QueueNode*)aligned_alloc(64, sizeof(QueueNode) * capacity);
    if (!queue->buffer) {
        log_message(LOG_ERROR, "Failed to allocate queue buffer");
        free(queue);
        return NULL;
    }

    queue->capacity = capacity;
    queue->mask = capacity - 1;
    atomic_init(&queue->head, 0);
    atomic_init(&queue->tail, 0);

    // 初始化序列号
    for (int i = 0; i < capacity; i++) {
        atomic_init(&queue->buffer[i].sequence, i);
    }

    log_message(LOG_INFO, "Lock-free queue created: capacity=%d", capacity);
    return queue;
}

// 入队
int lfqueue_enqueue(LockFreeQueue *queue, const Order *order) {
    if (!queue || !order) return -1;

    uint64_t tail;
    QueueNode *node;
    uint64_t seq;

    while (1) {
        tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
        node = &queue->buffer[tail & queue->mask];
        seq = atomic_load_explicit(&node->sequence, memory_order_acquire);

        int64_t diff = (int64_t)seq - (int64_t)tail;

        if (diff == 0) {
            // 位置可用，尝试占用
            if (atomic_compare_exchange_weak_explicit(
                    &queue->tail, &tail, tail + 1,
                    memory_order_relaxed, memory_order_relaxed)) {
                break;
            }
        } else if (diff < 0) {
            // 队列满
            return -1;
        } else {
            // 其他线程正在操作，重试
        }
    }

    // 写入数据
    memcpy(&node->data, order, sizeof(Order));
    atomic_store_explicit(&node->sequence, tail + 1, memory_order_release);

    return 0;
}

// 出队
int lfqueue_dequeue(LockFreeQueue *queue, Order *order) {
    if (!queue || !order) return -1;

    uint64_t head;
    QueueNode *node;
    uint64_t seq;

    while (1) {
        head = atomic_load_explicit(&queue->head, memory_order_relaxed);
        node = &queue->buffer[head & queue->mask];
        seq = atomic_load_explicit(&node->sequence, memory_order_acquire);

        int64_t diff = (int64_t)seq - (int64_t)(head + 1);

        if (diff == 0) {
            // 数据可用，尝试读取
            if (atomic_compare_exchange_weak_explicit(
                    &queue->head, &head, head + 1,
                    memory_order_relaxed, memory_order_relaxed)) {
                break;
            }
        } else if (diff < 0) {
            // 队列空
            return -1;
        } else {
            // 其他线程正在操作，重试
        }
    }

    // 读取数据
    memcpy(order, &node->data, sizeof(Order));
    atomic_store_explicit(&node->sequence, head + queue->capacity, memory_order_release);

    return 0;
}

// 获取队列大小
int lfqueue_size(LockFreeQueue *queue) {
    if (!queue) return 0;

    uint64_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    uint64_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);

    return (int)(tail - head);
}

// 销毁队列
void lfqueue_destroy(LockFreeQueue *queue) {
    if (!queue) return;

    free(queue->buffer);
    free(queue);

    log_message(LOG_INFO, "Lock-free queue destroyed");
}
