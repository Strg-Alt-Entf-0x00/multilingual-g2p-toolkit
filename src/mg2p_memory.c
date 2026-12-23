/**
 * @file mg2p_memory.c
 * @brief ESP32-P4 optimized memory management
 *
 * Smart memory allocation with PSRAM/DRAM placement strategy:
 * - Hot path data → DRAM (low latency)
 * - Large runtime allocations → PSRAM when enabled
 * - Cache-aligned allocation for DMA
 */

#include "mg2p_internal.h"
#include <string.h>

static const char* TAG = "mg2p_mem";

/* Memory allocation strategy:
 * - If PSRAM enabled and available: prefer PSRAM for large allocations
 * - Fallback to DRAM if PSRAM unavailable or allocation fails
 * - Always use DRAM for small (<1KB) hot-path structures
 */

#define PSRAM_THRESHOLD 1024  /* Allocations >= 1KB go to PSRAM if enabled */
#define INTERNAL_CAPS (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)

static bool prefers_spiram(size_t size, const mg2p_config_t* config) {
    return config && config->use_psram && size >= PSRAM_THRESHOLD;
}

void* mg2p_malloc(size_t size, const mg2p_config_t* config) {
    if (size == 0) {
        return NULL;
    }

    bool use_spiram = prefers_spiram(size, config);
    uint32_t caps = use_spiram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : INTERNAL_CAPS;
    void* ptr = heap_caps_malloc(size, caps);
    if (!ptr && use_spiram) {
        ESP_LOGW(TAG, "PSRAM allocation failed (%zu bytes), falling back to DRAM", size);
        ptr = heap_caps_malloc(size, INTERNAL_CAPS);
    }
    if (!ptr) {
        ESP_LOGE(TAG, "Memory allocation failed: %zu bytes", size);
    }

    return ptr;
}

void* mg2p_calloc(size_t nmemb, size_t size, const mg2p_config_t* config) {
    if (nmemb == 0 || size == 0) {
        return NULL;
    }

    if (nmemb > SIZE_MAX / size) {
        ESP_LOGE(TAG, "Integer overflow in calloc: %zu * %zu", nmemb, size);
        return NULL;
    }

    size_t total = nmemb * size;
    bool use_spiram = prefers_spiram(total, config);
    uint32_t caps = use_spiram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : INTERNAL_CAPS;
    void* ptr = heap_caps_calloc(nmemb, size, caps);
    if (!ptr && use_spiram) {
        ESP_LOGW(TAG, "PSRAM calloc failed (%zu bytes), falling back to DRAM", total);
        ptr = heap_caps_calloc(nmemb, size, INTERNAL_CAPS);
    }
    if (!ptr) {
        ESP_LOGE(TAG, "Memory calloc failed: %zu * %zu = %zu bytes", nmemb, size, total);
    }

    return ptr;
}

void* mg2p_realloc(void* ptr, size_t size, const mg2p_config_t* config) {
    if (size == 0) {
        if (ptr) {
            heap_caps_free(ptr);
        }
        return NULL;
    }

    if (!ptr) {
        return mg2p_malloc(size, config);
    }

    /* heap_caps_realloc maintains the original memory type (PSRAM/DRAM) */
    void* new_ptr = heap_caps_realloc(ptr, size, MALLOC_CAP_8BIT);
    if (!new_ptr) {
        ESP_LOGE(TAG, "Memory realloc failed: %zu bytes", size);
    }

    return new_ptr;
}

void mg2p_free(void* ptr) {
    if (ptr) {
        heap_caps_free(ptr);
    }
}

char* mg2p_strdup(const char* s, const mg2p_config_t* config) {
    if (!s) {
        return NULL;
    }

    size_t len = strlen(s) + 1;
    char* copy = mg2p_malloc(len, config);
    if (copy) {
        memcpy(copy, s, len);
    }

    return copy;
}

/* ========================================================================
 * Cache-Aligned Allocation (for DMA buffers)
 * ======================================================================== */

void* mg2p_malloc_aligned(size_t size, size_t alignment,
                            const mg2p_config_t* config) {
    if (size == 0 || alignment == 0) {
        return NULL;
    }

    /* Alignment must be power of 2 */
    if ((alignment & (alignment - 1)) != 0) {
        ESP_LOGE(TAG, "Alignment must be power of 2: %zu", alignment);
        return NULL;
    }

    bool use_spiram = prefers_spiram(size, config);
    uint32_t caps = use_spiram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : INTERNAL_CAPS;
    void* ptr = heap_caps_aligned_alloc(alignment, size, caps);
    if (!ptr && use_spiram) {
        ESP_LOGW(TAG, "PSRAM aligned allocation failed (%zu bytes), falling back to DRAM", size);
        ptr = heap_caps_aligned_alloc(alignment, size, INTERNAL_CAPS);
    }
    if (!ptr) {
        ESP_LOGE(TAG, "Aligned allocation failed: %zu bytes (align %zu)", size, alignment);
    }

    return ptr;
}

/* ========================================================================
 * Memory Profiling (DEBUG)
 * ======================================================================== */

#ifdef CONFIG_MG2P_DEBUG_LOGGING

void mg2p_print_heap_info(void) {
    ESP_LOGI(TAG, "=== Heap Information ===");

    /* Internal DRAM */
    size_t internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t internal_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    if (internal_total > 0) {
        ESP_LOGI(TAG, "DRAM: %zu / %zu bytes free (%.1f%% used)",
                 internal_free, internal_total,
                 100.0 * (1.0 - (double)internal_free / internal_total));
    } else {
        ESP_LOGI(TAG, "DRAM: Not available");
    }

    /* External PSRAM */
    size_t spiram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t spiram_total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    if (spiram_total > 0) {
        ESP_LOGI(TAG, "PSRAM: %zu / %zu bytes free (%.1f%% used)",
                 spiram_free, spiram_total,
                 100.0 * (1.0 - (double)spiram_free / spiram_total));
    } else {
        ESP_LOGI(TAG, "PSRAM: Not available");
    }

    /* Largest free block */
    size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    ESP_LOGI(TAG, "Largest free block: %zu bytes", largest);

    /* Minimum ever free */
    size_t min_free = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    ESP_LOGI(TAG, "Minimum free (low water mark): %zu bytes", min_free);
}

#else

void mg2p_print_heap_info(void) {
    /* No-op in release builds */
}

#endif /* CONFIG_MG2P_DEBUG_LOGGING */
