#ifndef ESP_LOG_H
#define ESP_LOG_H
#include <stdio.h>
#include <stdlib.h>
static inline int mg2p_host_log_enabled(void) {
    return getenv("MG2P_QUIET_LOG") == NULL;
}
#define ESP_LOGI(tag, fmt, ...) do { if (mg2p_host_log_enabled()) printf("I [%s] " fmt "\n", tag, ##__VA_ARGS__); } while (0)
#define ESP_LOGE(tag, fmt, ...) do { if (mg2p_host_log_enabled()) fprintf(stderr, "E [%s] " fmt "\n", tag, ##__VA_ARGS__); } while (0)
#define ESP_LOGW(tag, fmt, ...) do { if (mg2p_host_log_enabled()) fprintf(stderr, "W [%s] " fmt "\n", tag, ##__VA_ARGS__); } while (0)
#ifdef MG2P_DEBUG_LOGS
#define ESP_LOGD(tag, fmt, ...) printf("D [%s] " fmt "\n", tag, ##__VA_ARGS__)
#define ESP_LOGV(tag, fmt, ...) printf("V [%s] " fmt "\n", tag, ##__VA_ARGS__)
#else
#define ESP_LOGD(tag, fmt, ...) do {} while(0)
#define ESP_LOGV(tag, fmt, ...) do {} while(0)
#endif
#endif
