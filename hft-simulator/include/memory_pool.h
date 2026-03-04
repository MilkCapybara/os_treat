#ifndef MEMORY_POOL_H
#define MEMORY_POOL_H

#include <pthread.h>

// 内存块
typedef struct MemBlock {
    struct MemBlock *next;
} MemBlock;

// 内存池
typedef struct {
    void *memory;
    MemBlock *free_list;
    int block_size;
    int block_count;
    int allocated_count;
    pthread_mutex_t lock;
} MemoryPool;

// 创建内存池
MemoryPool* mempool_create(int block_size, int block_count);

// 分配内存
void* mempool_alloc(MemoryPool *pool);

// 释放内存
void mempool_free(MemoryPool *pool, void *ptr);

// 获取已分配块数
int mempool_allocated(MemoryPool *pool);

// 销毁内存池
void mempool_destroy(MemoryPool *pool);

#endif // MEMORY_POOL_H
