#include "memory_pool.h"
#include "utils.h"
#include <stdio.h>
#include <pthread.h>
#include <assert.h>

#define NUM_THREADS 8
#define ALLOCS_PER_THREAD 1000

MemoryPool *pool;

void* test_thread(void *arg) {
    int id = *(int*)arg;
    void *ptrs[ALLOCS_PER_THREAD];

    // 分配
    for (int i = 0; i < ALLOCS_PER_THREAD; i++) {
        ptrs[i] = mempool_alloc(pool);
        if (!ptrs[i]) {
            printf("Thread %d: allocation failed at %d\n", id, i);
            return NULL;
        }
    }

    // 释放
    for (int i = 0; i < ALLOCS_PER_THREAD; i++) {
        mempool_free(pool, ptrs[i]);
    }

    return NULL;
}

int main() {
    printf("Testing Memory Pool...\n\n");

    // 创建内存池
    pool = mempool_create(256, 10000);
    assert(pool != NULL);
    printf("✓ Memory pool created: 10000 blocks of 256 bytes\n");

    // 测试单线程分配
    void *ptr1 = mempool_alloc(pool);
    assert(ptr1 != NULL);
    printf("✓ Single allocation successful\n");

    void *ptr2 = mempool_alloc(pool);
    assert(ptr2 != NULL);
    assert(ptr1 != ptr2);
    printf("✓ Multiple allocations return different pointers\n");

    mempool_free(pool, ptr1);
    mempool_free(pool, ptr2);
    printf("✓ Free successful\n");

    // 测试多线程
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];

    uint64_t start_time = get_timestamp_us();

    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, test_thread, &thread_ids[i]);
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    uint64_t elapsed_us = get_timestamp_us() - start_time;
    double elapsed_sec = elapsed_us / 1000000.0;

    printf("\n✓ Multi-threaded test completed\n");
    printf("Total operations: %d\n", NUM_THREADS * ALLOCS_PER_THREAD * 2);
    printf("Time elapsed: %.3f seconds\n", elapsed_sec);
    printf("Throughput: %.2f ops/sec\n",
           (NUM_THREADS * ALLOCS_PER_THREAD * 2) / elapsed_sec);

    int allocated = mempool_allocated(pool);
    printf("Allocated blocks: %d (should be 0)\n", allocated);
    assert(allocated == 0);

    // 清理
    mempool_destroy(pool);
    printf("✓ Memory pool destroyed\n");

    printf("\n✓ All tests passed!\n");
    return 0;
}
