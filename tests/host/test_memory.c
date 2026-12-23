#include <stdint.h>
#include <stdio.h>

#include "esp_heap_caps.h"
#include "mg2p_internal.h"

static int fail(const char* message) {
    fprintf(stderr, "%s\n", message);
    return 1;
}

static void reset_allocation_counters(void) {
    mg2p_test_spiram_alloc_attempts = 0;
    mg2p_test_internal_alloc_attempts = 0;
}

int main(void) {
    mg2p_config_t config = MG2P_CONFIG_DEFAULT();
    config.use_psram = true;
    mg2p_test_fail_spiram_alloc = 1;

    reset_allocation_counters();
    if (heap_caps_malloc(2048, MALLOC_CAP_SPIRAM) != NULL ||
        mg2p_test_spiram_alloc_attempts != 1) {
        return fail("host PSRAM allocator stub did not apply its failure hook");
    }

    reset_allocation_counters();
    void* allocation = mg2p_malloc(2048, &config);
    if (!allocation || mg2p_test_spiram_alloc_attempts != 1 ||
        mg2p_test_internal_alloc_attempts != 1) {
        fprintf(stderr,
                "malloc fallback mismatch: allocation=%p, PSRAM attempts=%zu, "
                "internal attempts=%zu, use_psram=%d\n",
                allocation, mg2p_test_spiram_alloc_attempts,
                mg2p_test_internal_alloc_attempts, config.use_psram);
        return fail("malloc did not fall back from PSRAM to internal memory");
    }
    mg2p_free(allocation);

    reset_allocation_counters();
    allocation = mg2p_calloc(2, 1024, &config);
    if (!allocation || mg2p_test_spiram_alloc_attempts != 1 ||
        mg2p_test_internal_alloc_attempts != 1) {
        return fail("calloc did not fall back from PSRAM to internal memory");
    }
    for (size_t i = 0; i < 2048; i++) {
        if (((const unsigned char*)allocation)[i] != 0) {
            return fail("calloc returned non-zeroed memory");
        }
    }
    mg2p_free(allocation);

    reset_allocation_counters();
    allocation = mg2p_malloc_aligned(2048, sizeof(void*), &config);
    if (!allocation || (uintptr_t)allocation % sizeof(void*) != 0 ||
        mg2p_test_spiram_alloc_attempts != 1 ||
        mg2p_test_internal_alloc_attempts != 1) {
        return fail("aligned allocation did not fall back to aligned internal memory");
    }
    mg2p_free(allocation);

    config.use_psram = false;
    reset_allocation_counters();
    allocation = mg2p_malloc(2048, &config);
    if (!allocation || mg2p_test_spiram_alloc_attempts != 0 ||
        mg2p_test_internal_alloc_attempts != 1) {
        return fail("malloc ignored the runtime PSRAM configuration");
    }
    mg2p_free(allocation);
    config.use_psram = true;

    reset_allocation_counters();
    if (mg2p_calloc(SIZE_MAX, 2, &config) != NULL ||
        mg2p_test_spiram_alloc_attempts != 0 ||
        mg2p_test_internal_alloc_attempts != 0) {
        return fail("calloc did not reject multiplication overflow before allocation");
    }

    mg2p_test_fail_spiram_alloc = 0;
    puts("Memory allocation tests passed");
    return 0;
}
