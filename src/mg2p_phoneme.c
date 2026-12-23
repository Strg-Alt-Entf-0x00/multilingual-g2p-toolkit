/**
 * @file mg2p_phoneme.c
 * @brief Phoneme table management
 *
 * Implements phoneme table management and runtime symbol mapping.
 */

#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <string.h>
#include <stdlib.h>

static const char* TAG = "mg2p_phoneme";

/**
 * Phoneme table structure
 */
struct mg2p_phoneme_table_s {
    const char* locale;
    size_t num_phonemes;
    mg2p_phoneme_t* phonemes;  // Array in static Flash ROM
    size_t heap_used;
    const mg2p_config_t* config;
    bool is_static;
};

mg2p_err_t mg2p_phoneme_table_init(const char* lang,
                                       const mg2p_config_t* config,
                                       mg2p_phoneme_table_t** out) {
    if (!lang || !config || !out) {
        return MG2P_ERR_INVALID_ARG;
    }
    *out = NULL;

    const mg2p_locale_desc_t* desc = mg2p_locale_find(lang);
    if (!desc || !desc->phonemes || desc->num_phonemes == 0) {
        ESP_LOGE(TAG, "No phoneme inventory compiled for locale '%s'", lang);
        return MG2P_ERR_NOT_SUPPORTED;
    }

    ESP_LOGI(TAG, "Initializing phoneme table for locale '%s'", lang);

    mg2p_phoneme_table_t* table = mg2p_calloc(1,
        sizeof(mg2p_phoneme_table_t), config);
    if (!table) {
        ESP_LOGE(TAG, "Failed to allocate phoneme table structure");
        return MG2P_ERR_NO_MEM;
    }

    table->locale = desc->locale;
    table->config = config;
    table->heap_used = sizeof(mg2p_phoneme_table_t);
    table->phonemes = (mg2p_phoneme_t*)desc->phonemes;
    table->num_phonemes = desc->num_phonemes;
    table->is_static = true;
    *out = table;
    ESP_LOGI(TAG, "Phoneme table loaded from static Flash ROM: %zu phonemes (0 heap used)", table->num_phonemes);
    return MG2P_OK;
}

void mg2p_phoneme_table_deinit(mg2p_phoneme_table_t* table) {
    if (!table) {
        return;
    }

    ESP_LOGI(TAG, "Deinitializing phoneme table");

    if (table->phonemes && !table->is_static) {
        for (size_t i = 0; i < table->num_phonemes; i++) {
            free(table->phonemes[i].ipa);
            free(table->phonemes[i].program);
        }
        mg2p_free(table->phonemes);
    }

    mg2p_free(table);
}

size_t mg2p_phoneme_table_size(const mg2p_phoneme_table_t* table) {
    return table ? table->heap_used : 0;
}

size_t mg2p_phoneme_table_count(const mg2p_phoneme_table_t* table) {
    return table ? table->num_phonemes : 0;
}

const char* mg2p_phoneme_table_locale(const mg2p_phoneme_table_t* table) {
    return table ? table->locale : NULL;
}

const mg2p_phoneme_t* mg2p_phoneme_lookup(
    const mg2p_phoneme_table_t* table,
    const char* mnemonic
) {
    if (!table || !mnemonic) {
        return NULL;
    }

    for (size_t i = 0; i < table->num_phonemes; i++) {
        if (strcmp(table->phonemes[i].mnemonic, mnemonic) == 0) {
            return &table->phonemes[i];
        }
    }

    return NULL;
}
