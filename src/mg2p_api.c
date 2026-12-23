/**
 * @file mg2p_api.c
 * @brief Main API implementation for mg2p ESP32-P4
 *
 * Core G2P translator API optimized for ESP32-P4 Rev 1.3
 */

#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"

#include <string.h>
#include <stdlib.h>

static const char* TAG = "mg2p";

/* Version string */
const char* mg2p_version(void) {
    return MG2P_VERSION;
}

/* Error strings */
static const char* error_strings[] = {
    [MG2P_OK] = "Success",
    [MG2P_ERR_INVALID_ARG] = "Invalid argument",
    [MG2P_ERR_NO_MEM] = "Out of memory",
    [MG2P_ERR_NOT_FOUND] = "Resource not found",
    [MG2P_ERR_BUFFER_TOO_SMALL] = "Buffer too small",
    [MG2P_ERR_INVALID_LANG] = "Invalid locale identifier",
    [MG2P_ERR_INIT_FAILED] = "Initialization failed",
    [MG2P_ERR_NOT_INITIALIZED] = "Handle not initialized",
    [MG2P_ERR_INVALID_SIZE] = "Invalid size",
    [MG2P_ERR_NOT_SUPPORTED] = "Operation not supported",
};

const char* mg2p_err_str(mg2p_err_t err) {
    if (err < 0 || err >= sizeof(error_strings) / sizeof(error_strings[0])) {
        return "Unknown error";
    }
    return error_strings[err];
}

const char** mg2p_get_locales(size_t* count) {
    return mg2p_locale_list(count);
}

static const char* find_available_locale(const char* locale) {
    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    return desc ? desc->locale : NULL;
}

bool mg2p_locale_available(const char* locale) {
    return find_available_locale(locale) != NULL;
}

/* Internal handle structure */
struct mg2p_handle_s {
    uint32_t magic;                  /* Magic number for validation */
    const char* locale;              /* Canonical BCP 47 locale identifier */
    mg2p_config_t config;          /* Configuration */

    /* Core components */
    mg2p_phoneme_table_t* phoneme_table;
    mg2p_dictionary_t* dictionary;
    mg2p_translator_t* translator;

    /* Memory tracking */
    size_t heap_used;

#ifdef CONFIG_MG2P_STATS_COLLECTION
    mg2p_stats_t stats;
#endif
};

#define MG2P_MAGIC 0xE5F7A12C

/* Validate handle */
static inline bool is_valid_handle(mg2p_handle_t handle) {
    return handle != NULL && handle->magic == MG2P_MAGIC;
}

/* ========================================================================
 * Initialization & Cleanup
 * ======================================================================== */

mg2p_err_t mg2p_init(const char* locale, const mg2p_config_t* config,
                         mg2p_handle_t* out_handle) {
    if (!locale || !out_handle) {
        return MG2P_ERR_INVALID_ARG;
    }

    const char* canonical_locale = find_available_locale(locale);
    if (!canonical_locale) {
        ESP_LOGE(TAG, "Locale '%s' not available (not compiled in)", locale);
        return MG2P_ERR_INVALID_LANG;
    }
    locale = canonical_locale;

    /* Use default config if none provided */
    mg2p_config_t cfg = config ? *config : (mg2p_config_t)MG2P_CONFIG_DEFAULT();

    ESP_LOGI(TAG, "Initializing mg2p for locale '%s'", locale);
    ESP_LOGI(TAG, "  PSRAM: %s", cfg.use_psram ? "enabled" : "disabled");
    ESP_LOGI(TAG, "  HW Accel: %s", cfg.enable_hwaccel ? "enabled" : "disabled");

    /* Allocate handle (always in DRAM for fast access) */
    mg2p_handle_t handle = heap_caps_calloc(1, sizeof(struct mg2p_handle_s),
                                               MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!handle) {
        ESP_LOGE(TAG, "Failed to allocate handle");
        return MG2P_ERR_NO_MEM;
    }

    handle->magic = MG2P_MAGIC;
    handle->locale = locale;
    handle->config = cfg;
    handle->heap_used = sizeof(struct mg2p_handle_s);

    mg2p_err_t err;

    /* Initialize phoneme table */
    err = mg2p_phoneme_table_init(locale, &handle->config, &handle->phoneme_table);
    if (err != MG2P_OK) {
        ESP_LOGE(TAG, "Failed to initialize phoneme table: %s", mg2p_err_str(err));
        goto cleanup;
    }
    handle->heap_used += mg2p_phoneme_table_size(handle->phoneme_table);

    /* Initialize dictionary */
    err = mg2p_dictionary_init(locale, &handle->config, &handle->dictionary);
    if (err != MG2P_OK) {
        ESP_LOGE(TAG, "Failed to initialize dictionary: %s", mg2p_err_str(err));
        goto cleanup;
    }
    handle->heap_used += mg2p_dictionary_size(handle->dictionary);

    /* Load embedded dictionary data */
    err = mg2p_dictionary_load_embedded(handle->dictionary, locale);
    if (err != MG2P_OK) {
        ESP_LOGE(TAG, "Failed to load dictionary data: %s", mg2p_err_str(err));
        goto cleanup;
    }
    handle->heap_used += mg2p_dictionary_size(handle->dictionary);

    /* Initialize translator */
    err = mg2p_translator_init(locale, &handle->config, handle->phoneme_table,
                                 handle->dictionary, &handle->translator);
    if (err != MG2P_OK) {
        ESP_LOGE(TAG, "Failed to initialize translator: %s", mg2p_err_str(err));
        goto cleanup;
    }
    handle->heap_used += mg2p_translator_size(handle->translator);

    ESP_LOGI(TAG, "Initialization complete. Heap used: %zu bytes", handle->heap_used);

    *out_handle = handle;
    return MG2P_OK;

cleanup:
    if (handle->translator) mg2p_translator_deinit(handle->translator);
    if (handle->dictionary) mg2p_dictionary_deinit(handle->dictionary);
    if (handle->phoneme_table) mg2p_phoneme_table_deinit(handle->phoneme_table);
    free(handle);
    return err;
}

void mg2p_deinit(mg2p_handle_t handle) {
    if (!is_valid_handle(handle)) {
        return;
    }

    ESP_LOGI(TAG, "Deinitializing mg2p handle for '%s'", handle->locale);

    if (handle->translator) mg2p_translator_deinit(handle->translator);
    if (handle->dictionary) mg2p_dictionary_deinit(handle->dictionary);
    if (handle->phoneme_table) mg2p_phoneme_table_deinit(handle->phoneme_table);

    handle->magic = 0;  /* Invalidate */
    free(handle);
}

/* ========================================================================
 * Phonemization
 * ======================================================================== */

mg2p_err_t mg2p_phonemize(mg2p_handle_t handle, const char* text,
                              char* output, size_t out_size, bool ipa) {
    mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
    opts.format = ipa ? MG2P_FORMAT_IPA : MG2P_FORMAT_KIRSHENBAUM;
    return mg2p_phonemize_ex(handle, text, output, out_size, &opts);
}

mg2p_err_t mg2p_phonemize_ex(mg2p_handle_t handle, const char* text,
                                 char* output, size_t out_size,
                                 const mg2p_options_t* options) {
    if (!is_valid_handle(handle)) {
        return MG2P_ERR_NOT_INITIALIZED;
    }

    if (!text || !output || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    if (strlen(text) > handle->config.max_word_length) {
        ESP_LOGW(TAG, "Input text exceeds max length (%u bytes)",
                 handle->config.max_word_length);
        return MG2P_ERR_INVALID_ARG;
    }

    mg2p_options_t opts = options ? *options : (mg2p_options_t)MG2P_OPTIONS_DEFAULT();

#ifdef CONFIG_MG2P_STATS_COLLECTION
    uint64_t start = esp_timer_get_time();
    handle->stats.phonemize_calls++;
    handle->stats.total_chars += strlen(text);
#endif

    /* Main translation pipeline:
     * 1. Word split & normalization
     * 2. Dictionary lookup / rule matching
     * 3. Stress assignment
     * 4. Phoneme programs
     * 5. Render to IPA/Kirshenbaum
     */
    mg2p_err_t err = mg2p_translator_phonemize(
        handle->translator,
        text,
        output,
        out_size,
        &opts
    );

#ifdef CONFIG_MG2P_STATS_COLLECTION
    uint64_t elapsed = esp_timer_get_time() - start;
    handle->stats.total_time_us += elapsed;
    if (handle->heap_used > handle->stats.peak_heap_used) {
        handle->stats.peak_heap_used = handle->heap_used;
    }
#endif

    if (err == MG2P_OK) {
        ESP_LOGD(TAG, "Phonemized: '%s' -> '%s'", text, output);
    } else {
        ESP_LOGE(TAG, "Phonemization failed: %s", mg2p_err_str(err));
    }

    return err;
}

mg2p_err_t mg2p_phonemize_stream(mg2p_handle_t handle,
                                     const char* text,
                                     mg2p_segment_t* seg_buf,
                                     size_t max_segments,
                                     mg2p_stream_t* out_stream) {
    if (!is_valid_handle(handle)) {
        return MG2P_ERR_NOT_INITIALIZED;
    }
    if (!text || !seg_buf || max_segments == 0 || !out_stream) {
        return MG2P_ERR_INVALID_ARG;
    }

    out_stream->version = 0x0100;
    out_stream->segment_count = 0;
    out_stream->segments = seg_buf;

    char ph_buf[512];
    mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
    opts.format = MG2P_FORMAT_KIRSHENBAUM;
    opts.separator = "/";
    mg2p_err_t err = mg2p_phonemize_ex(handle, text, ph_buf, sizeof(ph_buf), &opts);
    if (err != MG2P_OK) {
        return err;
    }

    const char* p = ph_buf;
    size_t count = 0;
    bool word_has_stress = false;
    bool word_has_explicit_stress = false;
    mg2p_stress_t pending_stress = MG2P_STRESS_NONE;

    /* Helper check for explicit primary stress in upcoming word */
    {
        const char* scan = p;
        while (*scan && *scan != ' ') {
            if (*scan == '\'') { word_has_explicit_stress = true; break; }
            scan++;
        }
    }

    while (*p && count < max_segments) {
        while (*p == ' ' || *p == '/' || *p == '.') {
            if (*p == ' ') {
                if (count > 0) {
                    seg_buf[count - 1].boundary = MG2P_BOUNDARY_WORD;
                }
                word_has_stress = false;
                word_has_explicit_stress = false;
                pending_stress = MG2P_STRESS_NONE;
                const char* scan = p + 1;
                while (*scan == ' ') scan++;
                while (*scan && *scan != ' ') {
                    if (*scan == '\'') { word_has_explicit_stress = true; break; }
                    scan++;
                }
            } else if (*p == '.' && count > 0) {
                seg_buf[count - 1].boundary = MG2P_BOUNDARY_SYLLABLE;
            }
            p++;
        }
        if (!*p) break;

        /* Stress markers */
        if (*p == '\'') {
            pending_stress = MG2P_STRESS_PRIMARY;
            p++;
            continue;
        }
        if (*p == ',') {
            pending_stress = MG2P_STRESS_SECONDARY;
            p++;
            continue;
        }

        /* Extract mnemonic token */
        char m_buf[16];
        size_t m_len = 0;
        while (*p && *p != ' ' && *p != '/' && *p != '\'' && *p != ',' && *p != '.' && m_len < sizeof(m_buf) - 1) {
            m_buf[m_len++] = *p++;
        }
        m_buf[m_len] = '\0';

        if (m_len == 0) continue;

        /* Check for length modifier suffix ':' */
        uint8_t length_mod = 0;
        if (m_len > 1 && m_buf[m_len - 1] == ':') {
            length_mod = 2; // Long
        }

        /* Lookup phoneme in table */
        const mg2p_phoneme_t* ph = mg2p_phoneme_lookup(handle->phoneme_table, m_buf);
        uint8_t seg_id = ph ? ph->code : 0;
        bool is_vowel = (ph && ph->type == MG2P_PHONEME_VOWEL);

        uint8_t seg_stress = MG2P_STRESS_NONE;
        if (is_vowel) {
            if (pending_stress != MG2P_STRESS_NONE) {
                seg_stress = pending_stress;
                pending_stress = MG2P_STRESS_NONE;
                word_has_stress = true;
            } else if (!word_has_stress && !word_has_explicit_stress) {
                /* Root-initial default lexical stress only when no explicit stress exists */
                seg_stress = MG2P_STRESS_PRIMARY;
                word_has_stress = true;
            }
        }

        seg_buf[count].segment_id = seg_id;
        seg_buf[count].stress = seg_stress;
        seg_buf[count].boundary = MG2P_BOUNDARY_NONE;
        seg_buf[count].length_modifier = length_mod;
        seg_buf[count].reserved = 0;

        count++;
    }

    if (count > 0) {
        seg_buf[count - 1].boundary = MG2P_BOUNDARY_PAUSE;
    }

    out_stream->segment_count = (uint16_t)count;
    return MG2P_OK;
}

mg2p_err_t mg2p_render(mg2p_handle_t handle, const char* phonemes,
                           char* output, size_t out_size, bool ipa) {
    if (!is_valid_handle(handle)) {
        return MG2P_ERR_NOT_INITIALIZED;
    }

    if (!phonemes || !output || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    char spaced[512];
    const char* to_render = phonemes;
    if (strchr(phonemes, ' ') == NULL) {
        const mg2p_phoneme_t* parsed_ph[128];
        size_t num_parsed = 0;
        if (mg2p_parse_phoneme_string(handle->phoneme_table, phonemes, parsed_ph, 128, &num_parsed) == MG2P_OK && num_parsed > 0) {
            size_t pos = 0;
            for (size_t p = 0; p < num_parsed; p++) {
                if (p > 0 && pos < sizeof(spaced) - 1) spaced[pos++] = ' ';
                size_t mlen = strlen(parsed_ph[p]->mnemonic);
                if (pos + mlen < sizeof(spaced)) {
                    memcpy(spaced + pos, parsed_ph[p]->mnemonic, mlen);
                    pos += mlen;
                }
            }
            spaced[pos] = '\0';
            to_render = spaced;
        }
    }

    mg2p_format_t format = ipa ? MG2P_FORMAT_IPA : MG2P_FORMAT_KIRSHENBAUM;

    return mg2p_render_phoneme_string(
        handle->phoneme_table,
        to_render,
        output,
        out_size,
        format,
        NULL,  /* separator */
        NULL   /* tie */
    );
}

/* ========================================================================
 * Performance & Debugging
 * ======================================================================== */

#ifdef CONFIG_MG2P_STATS_COLLECTION
mg2p_err_t mg2p_get_stats(mg2p_handle_t handle, mg2p_stats_t* stats) {
    if (!is_valid_handle(handle)) {
        return MG2P_ERR_NOT_INITIALIZED;
    }

    if (!stats) {
        return MG2P_ERR_INVALID_ARG;
    }

    *stats = handle->stats;
    return MG2P_OK;
}

void mg2p_reset_stats(mg2p_handle_t handle) {
    if (!is_valid_handle(handle)) {
        return;
    }

    memset(&handle->stats, 0, sizeof(mg2p_stats_t));
}
#else
mg2p_err_t mg2p_get_stats(mg2p_handle_t handle, mg2p_stats_t* stats) {
    (void)handle;
    (void)stats;
    return MG2P_ERR_NOT_FOUND;
}

void mg2p_reset_stats(mg2p_handle_t handle) {
    (void)handle;
}
#endif

size_t mg2p_get_heap_usage(mg2p_handle_t handle) {
    if (!is_valid_handle(handle)) {
        return 0;
    }

    return handle->heap_used;
}

mg2p_err_t mg2p_get_dictionary(mg2p_handle_t handle,
                                   const mg2p_dict_entry_t** out_entries,
                                   size_t* out_count) {
    if (!is_valid_handle(handle) || !out_entries || !out_count) {
        return MG2P_ERR_INVALID_ARG;
    }
    if (!handle->dictionary) {
        return MG2P_ERR_NOT_INITIALIZED;
    }
    *out_entries = handle->dictionary->entries;
    *out_count = handle->dictionary->count;
    return MG2P_OK;
}
