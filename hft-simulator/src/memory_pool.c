#include "memory_pool.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>

// 创建内存池
MemoryPool* mempool_create(int block_size, int block_count) {
    MemoryPool *pool = (MemoryPool*)malloc(sizeof(MemoryPool));
    if (!pool) {
        log_message(LOG_ERROR, "Failed to allocate memory pool structure");
        return NULL;
    }

    // 确保块大小至少能容纳MemBlock指针
    if (block_size < (int)sizeof(MemBlock)) {
        block_size = sizeof(MemBlock);
    }

    pool->block_size = block_size;
    pool->block_count = block_count;
    pool->allocated_count = 0;

    // 分配整块内存
    pool->memory = malloc(block_size * block_count);
    if (!pool->memory) {
        log_message(LOG_ERROR, "Failed to allocate memory pool blocks");
        free(pool);
        return NULL;
    }

    // 初始化空闲链表
    pool->free_list = NULL;
    char *ptr = (char*)pool->memory;
    for (int i = 0; i < block_count; i++) {
        MemBlock *block = (MemBlock*)ptr;
        block->next = pool->free_list;
        pool->free_list = block;
        ptr += block_size;
    }

    pthread_mutex_init(&pool->lock, NULL);

    log_message(LOG_INFO, "Memory pool created: %d blocks of %d bytes",
                block_count, block_size);
    return pool;
}

// 分配内存
void* mempool_alloc(MemoryPool *pool) {
    if (!pool) return NULL;

    pthread_mutex_lock(&pool->lock);

    if (!pool->free_list) {
        pthread_mutex_unlock(&pool->lock);
        log_message(LOG_WARN, "Memory pool exhausted");
        return NULL;
    }

    MemBlock *block = pool->free_list;
    pool->free_list = block->next;
    pool->allocated_count++;

    pthread_mutex_unlock(&pool->lock);

    return (void*)block;
}

// 释放内存
void mempool_free(MemoryPool *pool, void *ptr) {
    if (!pool || !ptr) return;

    pthread_mutex_lock(&pool->lock);

    MemBlock *block = (MemBlock*)ptr;
    block->next = pool->free_list;
    pool->free_list = block;
    pool->allocated_count--;

    pthread_mutex_unlock(&pool->lock);
}

// 获取已分配块数
int mempool_allocated(MemoryPool *pool) {
    if (!pool) return 0;

    pthread_mutex_lock(&pool->lock);
    int count = pool->allocated_count;
    pthread_mutex_unlock(&pool->lock);

    return count;
}

// 销毁内存池
void mempool_destroy(MemoryPool *pool) {
    if (!pool) return;

    pthread_mutex_destroy(&pool->lock);
    free(pool->memory);
    free(pool);

    log_message(LOG_INFO, "Memory pool destroyed");
}
