#include "../include/monitor.h"
#include "../include/utils.h"
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>

// 创建监控器
Monitor* monitor_create(int report_interval) {
    Monitor *m = (Monitor*)malloc(sizeof(Monitor));
    if (!m) {
        log_message(LOG_ERROR, "Failed to allocate monitor");
        return NULL;
    }

    m->metrics.total_orders = 0;
    m->metrics.total_trades = 0;
    m->metrics.total_latency_us = 0;
    m->metrics.min_latency_us = ULLONG_MAX;
    m->metrics.max_latency_us = 0;
    m->metrics.avg_latency_us = 0.0;
    m->metrics.throughput = 0.0;
    m->metrics.start_time = get_timestamp_us();

    pthread_mutex_init(&m->metrics.lock, NULL);

    m->report_interval = report_interval;

    log_message(LOG_INFO, "Monitor created: report_interval=%d sec", report_interval);
    return m;
}

// 记录订单
void monitor_record_order(Monitor *m, uint64_t latency_us) {
    if (!m) return;

    pthread_mutex_lock(&m->metrics.lock);

    m->metrics.total_orders++;
    m->metrics.total_latency_us += latency_us;

    if (latency_us < m->metrics.min_latency_us) {
        m->metrics.min_latency_us = latency_us;
    }
    if (latency_us > m->metrics.max_latency_us) {
        m->metrics.max_latency_us = latency_us;
    }

    m->metrics.avg_latency_us = (double)m->metrics.total_latency_us / m->metrics.total_orders;

    pthread_mutex_unlock(&m->metrics.lock);
}

// 记录成交
void monitor_record_trade(Monitor *m) {
    if (!m) return;

    pthread_mutex_lock(&m->metrics.lock);
    m->metrics.total_trades++;
    pthread_mutex_unlock(&m->metrics.lock);
}

// 打印报告
void monitor_print_report(Monitor *m) {
    if (!m) return;

    pthread_mutex_lock(&m->metrics.lock);

    uint64_t elapsed_us = get_timestamp_us() - m->metrics.start_time;
    double elapsed_sec = elapsed_us / 1000000.0;

    m->metrics.throughput = m->metrics.total_orders / elapsed_sec;

    printf("\n========== Performance Report ==========\n");
    printf("Elapsed time: %.2f seconds\n", elapsed_sec);
    printf("Total orders: %llu\n", (unsigned long long)m->metrics.total_orders);
    printf("Total trades: %llu\n", (unsigned long long)m->metrics.total_trades);
    printf("Throughput: %.2f orders/sec\n", m->metrics.throughput);

    if (m->metrics.total_orders > 0) {
        printf("Latency (us):\n");
        printf("  Min: %llu\n", (unsigned long long)m->metrics.min_latency_us);
        printf("  Avg: %.2f\n", m->metrics.avg_latency_us);
        printf("  Max: %llu\n", (unsigned long long)m->metrics.max_latency_us);
    }

    printf("========================================\n\n");

    pthread_mutex_unlock(&m->metrics.lock);
}

// 打印最终报告
void monitor_print_final_report(Monitor *m) {
    if (!m) return;

    printf("\n");
    printf("╔════════════════════════════════════════════════╗\n");
    printf("║         FINAL PERFORMANCE REPORT              ║\n");
    printf("╚════════════════════════════════════════════════╝\n");

    monitor_print_report(m);
}

// 监控线程
void* monitor_thread(void *arg) {
    Monitor *m = (Monitor*)arg;

    log_message(LOG_INFO, "Monitor thread started");

    while (*m->running) {
        sleep(m->report_interval);
        monitor_print_report(m);
    }

    log_message(LOG_INFO, "Monitor thread stopped");
    return NULL;
}

// 销毁监控器
void monitor_destroy(Monitor *m) {
    if (!m) return;

    pthread_mutex_destroy(&m->metrics.lock);
    free(m);

    log_message(LOG_INFO, "Monitor destroyed");
}
