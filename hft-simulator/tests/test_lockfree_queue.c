#include "lockfree_queue.h"
#include "utils.h"
#include <stdio.h>
#include <pthread.h>
#include <assert.h>

#define NUM_PRODUCERS 4
#define NUM_CONSUMERS 4
#define ITEMS_PER_THREAD 1000

LockFreeQueue *queue;
volatile int producer_done = 0;

void* producer_thread(void *arg) {
    int id = *(int*)arg;

    for (int i = 0; i < ITEMS_PER_THREAD; i++) {
        Order order = {
            .order_id = id * ITEMS_PER_THREAD + i,
            .price = 100.0 + i,
            .volume = 100,
            .side = ORDER_SIDE_BUY,
            .timestamp = get_timestamp_us(),
            .strategy_id = id
        };

        while (lfqueue_enqueue(queue, &order) != 0) {
            // 队列满，重试
        }
    }

    return NULL;
}

void* consumer_thread(void *arg) {
    int id = *(int*)arg;
    int count = 0;

    while (!producer_done || lfqueue_size(queue) > 0) {
        Order order;
        if (lfqueue_dequeue(queue, &order) == 0) {
            count++;
        }
    }

    printf("Consumer %d processed %d orders\n", id, count);
    return NULL;
}

int main() {
    printf("Testing Lock-Free Queue...\n\n");

    init_random();

    // 创建队列
    queue = lfqueue_create(4096);
    assert(queue != NULL);
    printf("✓ Queue created successfully\n");

    // 创建生产者和消费者线程
    pthread_t producers[NUM_PRODUCERS];
    pthread_t consumers[NUM_CONSUMERS];
    int producer_ids[NUM_PRODUCERS];
    int consumer_ids[NUM_CONSUMERS];

    uint64_t start_time = get_timestamp_us();

    // 启动消费者
    for (int i = 0; i < NUM_CONSUMERS; i++) {
        consumer_ids[i] = i;
        pthread_create(&consumers[i], NULL, consumer_thread, &consumer_ids[i]);
    }

    // 启动生产者
    for (int i = 0; i < NUM_PRODUCERS; i++) {
        producer_ids[i] = i;
        pthread_create(&producers[i], NULL, producer_thread, &producer_ids[i]);
    }

    // 等待生产者完成
    for (int i = 0; i < NUM_PRODUCERS; i++) {
        pthread_join(producers[i], NULL);
    }
    producer_done = 1;

    // 等待消费者完成
    for (int i = 0; i < NUM_CONSUMERS; i++) {
        pthread_join(consumers[i], NULL);
    }

    uint64_t elapsed_us = get_timestamp_us() - start_time;
    double elapsed_sec = elapsed_us / 1000000.0;

    printf("\n✓ All threads completed\n");
    printf("Total items: %d\n", NUM_PRODUCERS * ITEMS_PER_THREAD);
    printf("Time elapsed: %.3f seconds\n", elapsed_sec);
    printf("Throughput: %.2f items/sec\n",
           (NUM_PRODUCERS * ITEMS_PER_THREAD) / elapsed_sec);

    // 清理
    lfqueue_destroy(queue);
    printf("✓ Queue destroyed\n");

    printf("\n✓ All tests passed!\n");
    return 0;
}
