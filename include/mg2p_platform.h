/**
 * @file mg2p_platform.h
 * @brief Platform abstraction layer for ESP-IDF and portable ISO C99 hosts
 *
 * Allows the exact same C99 Multilingual G2P core to compile natively inside ESP-IDF
 * (ESP32 / ESP32-S3 / ESP32-P4) AND as a zero-dependency portable C/C++
 * library on Linux, macOS, Windows, Zephyr, or WebAssembly without needing
 * mock ESP-IDF stub headers.
 */

#ifndef MG2P_PLATFORM_H
#define MG2P_PLATFORM_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

#if defined(ESP_PLATFORM) || defined(MG2P_HOST_TEST)
  #include <esp_err.h>
  #include <esp_log.h>
  #include <esp_timer.h>
  #include <esp_heap_caps.h>
#else
  /* Standalone portable C99 platform shims (Linux / macOS / Windows / WASM) */
  #include <stdio.h>
  #include <time.h>

  typedef int esp_err_t;
  #ifndef ESP_OK
    #define ESP_OK 0
  #endif
  #ifndef ESP_FAIL
    #define ESP_FAIL -1
  #endif
  #ifndef ESP_ERR_NO_MEM
    #define ESP_ERR_NO_MEM 0x101
  #endif
  #ifndef ESP_ERR_INVALID_ARG
    #define ESP_ERR_INVALID_ARG 0x102
  #endif
  #ifndef ESP_ERR_INVALID_SIZE
    #define ESP_ERR_INVALID_SIZE 0x104
  #endif
  #ifndef ESP_ERR_NOT_FOUND
    #define ESP_ERR_NOT_FOUND 0x105
  #endif
  #ifndef ESP_ERR_NOT_SUPPORTED
    #define ESP_ERR_NOT_SUPPORTED 0x106
  #endif

  #ifndef MALLOC_CAP_SPIRAM
    #define MALLOC_CAP_SPIRAM   (1U << 10)
    #define MALLOC_CAP_INTERNAL (1U << 11)
    #define MALLOC_CAP_8BIT     (1U << 2)
  #endif

  static inline void* heap_caps_malloc(size_t size, uint32_t caps) {
      (void)caps;
      return malloc(size);
  }
  static inline void* heap_caps_calloc(size_t n, size_t size, uint32_t caps) {
      (void)caps;
      return calloc(n, size);
  }
  static inline void* heap_caps_realloc(void* ptr, size_t size, uint32_t caps) {
      (void)caps;
      return realloc(ptr, size);
  }
  static inline void heap_caps_free(void* ptr) {
      free(ptr);
  }
  static inline void* heap_caps_aligned_alloc(size_t alignment, size_t size, uint32_t caps) {
      (void)caps;
      if (alignment <= sizeof(void*)) return malloc(size);
  #ifdef _MSC_VER
      return _aligned_malloc(size, alignment);
  #else
      void* p = NULL;
      if (posix_memalign(&p, alignment, size) != 0) return NULL;
      return p;
  #endif
  }

  static inline uint64_t esp_timer_get_time(void) {
  #if defined(_WIN32)
      return (uint64_t)clock() * 1000000ULL / (uint64_t)CLOCKS_PER_SEC;
  #else
      struct timespec ts;
      clock_gettime(CLOCK_MONOTONIC, &ts);
      return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
  #endif
  }

  #ifndef ESP_LOGE
    #ifdef MG2P_VERBOSE_LOGS
      #define ESP_LOGE(tag, fmt, ...) fprintf(stderr, "E [%s] " fmt "\n", tag, ##__VA_ARGS__)
      #define ESP_LOGW(tag, fmt, ...) fprintf(stderr, "W [%s] " fmt "\n", tag, ##__VA_ARGS__)
      #define ESP_LOGI(tag, fmt, ...) fprintf(stderr, "I [%s] " fmt "\n", tag, ##__VA_ARGS__)
      #define ESP_LOGD(tag, fmt, ...) do {} while(0)
    #else
      #define ESP_LOGE(tag, fmt, ...) do { (void)(tag); } while(0)
      #define ESP_LOGW(tag, fmt, ...) do { (void)(tag); } while(0)
      #define ESP_LOGI(tag, fmt, ...) do { (void)(tag); } while(0)
      #define ESP_LOGD(tag, fmt, ...) do { (void)(tag); } while(0)
    #endif
  #endif
#endif

/* Portable safe string helpers (eliminate implicit-declaration warnings on glibc/Linux) */
static inline size_t mg2p_strlcpy(char* dst, const char* src, size_t size) {
    size_t ret = strlen(src);
    if (size > 0) {
        size_t len = (ret >= size) ? size - 1 : ret;
        memcpy(dst, src, len);
        dst[len] = '\0';
    }
    return ret;
}

static inline size_t mg2p_strlcat(char* dst, const char* src, size_t size) {
    size_t dlen = strlen(dst);
    if (dlen >= size) return size + strlen(src);
    size_t slen = strlen(src);
    size_t copy_len = (dlen + slen >= size) ? (size - dlen - 1) : slen;
    memcpy(dst + dlen, src, copy_len);
    dst[dlen + copy_len] = '\0';
    return dlen + slen;
}

static inline int mg2p_strncasecmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + ('a' - 'A'));
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == '\0') return 0;
    }
    return 0;
}

#ifndef strlcpy
  #define strlcpy mg2p_strlcpy
#endif
#ifndef strlcat
  #define strlcat mg2p_strlcat
#endif

#endif /* MG2P_PLATFORM_H */
