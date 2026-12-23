/**
 * @file mg2p_dict_binary.c
 * @brief Binary dictionary loader for mg2p
 *
 * Loads compact binary dictionaries from FLASH/SPIFFS
 */

#include "mg2p_internal.h"
#include <inttypes.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _MSC_VER
#define __attribute__(x)
#endif

static const char *TAG = "mg2p_dictbin";

// Binary format constants
#define DICT_MAGIC     0x54434445  // "EDCT"
#define DICT_VERSION   0x00010000  // v1.0
#define FLAG_COMPRESSED 0x00000001

// Binary header structure (32 bytes)
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t version;
    uint32_t num_entries;
    uint32_t flags;
    uint32_t pool_size;
    uint32_t reserved[3];
} mg2p_dict_header_t;

// Binary entry structure (16 bytes)
typedef struct __attribute__((packed)) {
    uint32_t word_offset;
    uint32_t phoneme_offset;
    uint32_t flags;
    uint32_t reserved;
} mg2p_dict_entry_bin_t;

/**
 * @brief Load binary dictionary from memory
 *
 * @param data Binary dictionary data (must remain valid!)
 * @param size Size of binary data
 * @param out_dict Output dictionary structure
 * @return ESP_OK on success
 */
esp_err_t mg2p_dict_load_binary(const uint8_t *data, size_t size, mg2p_dictionary_t *out_dict) {
    const mg2p_dict_header_t *header;
    const mg2p_dict_entry_bin_t *entries;
    const char *string_pool;
    size_t expected_size;
    mg2p_dict_entry_t *dict_entries;
    uint32_t i;

    if (!data || !out_dict) {
        return MG2P_ERR_INVALID_ARG;
    }

    if (size < sizeof(mg2p_dict_header_t)) {
        ESP_LOGE(TAG, "Dictionary too small: %zu bytes", size);
        return MG2P_ERR_INVALID_SIZE;
    }

    // Parse header
    header = (const mg2p_dict_header_t *)data;

    if (header->magic != DICT_MAGIC) {
        ESP_LOGE(TAG, "Invalid magic: 0x%08" PRIx32 " (expected 0x%08x)", header->magic, (unsigned)DICT_MAGIC);
        return MG2P_ERR_INVALID_ARG;
    }

    if (header->version != DICT_VERSION) {
        ESP_LOGE(TAG, "Unsupported version: 0x%08" PRIx32, header->version);
        return MG2P_ERR_NOT_SUPPORTED;
    }

    // Calculate offsets
    entries = (const mg2p_dict_entry_bin_t *)(data + sizeof(mg2p_dict_header_t));
    string_pool = (const char *)(data + sizeof(mg2p_dict_header_t) +
                                              (header->num_entries * sizeof(mg2p_dict_entry_bin_t)));

    // Validate size
    expected_size = sizeof(mg2p_dict_header_t) +
                           (header->num_entries * sizeof(mg2p_dict_entry_bin_t)) +
                           header->pool_size;

    if (size < expected_size) {
        ESP_LOGE(TAG, "Dictionary truncated: %zu < %zu bytes", size, expected_size);
        return MG2P_ERR_INVALID_SIZE;
    }

    // Compression not yet supported in this version
    if (header->flags & FLAG_COMPRESSED) {
        ESP_LOGE(TAG, "Compressed dictionaries not yet supported");
        return MG2P_ERR_NOT_SUPPORTED;
    }

    // Allocate dictionary entries (pointers to FLASH data)
    dict_entries = calloc(header->num_entries, sizeof(mg2p_dict_entry_t));
    if (!dict_entries) {
        ESP_LOGE(TAG, "Failed to allocate %" PRIu32 " entries", header->num_entries);
        return MG2P_ERR_NO_MEM;
    }

    // Map binary entries to runtime entries
    for (i = 0; i < header->num_entries; i++) {
        dict_entries[i].word = string_pool + entries[i].word_offset;
        dict_entries[i].phonemes = string_pool + entries[i].phoneme_offset;
        dict_entries[i].flags = entries[i].flags;
    }

    // Fill output structure
    out_dict->entries = dict_entries;
    out_dict->count = header->num_entries;
    out_dict->binary_data = data;  // Keep reference to prevent free
    out_dict->use_compressed = false;

    ESP_LOGI(TAG, "Loaded binary dictionary: %" PRIu32 " entries, %zu bytes",
             header->num_entries, size);
    ESP_LOGI(TAG, "  Memory used: %zu KB (pointers only)",
             (header->num_entries * sizeof(mg2p_dict_entry_t)) / 1024);

    return ESP_OK;
}

/**
 * @brief Load binary dictionary from file
 *
 * @param path File path (e.g., "/spiffs/en.dictbin")
 * @param out_dict Output dictionary structure
 * @return ESP_OK on success
 */
esp_err_t mg2p_dict_load_file(const char *path, mg2p_dictionary_t *out_dict) {
    if (!path || !out_dict) {
        return MG2P_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Loading dictionary from: %s", path);

    // Open file
    FILE *f = fopen(path, "rb");
    if (!f) {
        ESP_LOGE(TAG, "Failed to open: %s", path);
        return MG2P_ERR_NOT_FOUND;
    }

    // Get file size
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0) {
        fclose(f);
        ESP_LOGE(TAG, "Invalid file size: %ld", size);
        return MG2P_ERR_INVALID_SIZE;
    }

    // Allocate buffer
    uint8_t *data = malloc(size);
    if (!data) {
        fclose(f);
        ESP_LOGE(TAG, "Failed to allocate %ld bytes", size);
        return MG2P_ERR_NO_MEM;
    }

    // Read file
    size_t read = fread(data, 1, size, f);
    fclose(f);

    if (read != (size_t)size) {
        free(data);
        ESP_LOGE(TAG, "Read failed: %zu/%ld bytes", read, size);
        return MG2P_ERR_INVALID_SIZE;
    }

    // Load dictionary
    esp_err_t err = mg2p_dict_load_binary(data, size, out_dict);
    if (err != ESP_OK) {
        free(data);
        return err;
    }

    // Dictionary now owns the data
    return ESP_OK;
}

/**
 * @brief Free binary dictionary
 *
 * @param dict Dictionary to free
 */
void mg2p_dict_free_binary(mg2p_dictionary_t *dict) {
    if (!dict) {
        return;
    }

    if (dict->entries) {
        free(dict->entries);
        dict->entries = NULL;
    }

    if (dict->binary_data) {
        free((void *)dict->binary_data);
        dict->binary_data = NULL;
    }

    dict->count = 0;
    dict->use_compressed = false;
}
