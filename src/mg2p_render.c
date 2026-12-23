/**
 * @file mg2p_render.c
 * @brief Phoneme rendering to IPA/Kirshenbaum
 *
 * Converts phoneme mnemonics to IPA (Unicode) or ASCII Kirshenbaum format.
 * Locale-specific IPA mappings are owned by each locale data directory.
 */

#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <string.h>

static const char* TAG = "mg2p_render";

typedef struct {
    const char* mnemonic;
    const char* ipa;
} phoneme_ipa_t;

static const phoneme_ipa_t COMMON_IPA_MAP[] = {
    {"%", ""},
    {",", "ˌ"},
    {",,", "ˌ"},
    {"_", ""},
    {"_|", ""},
};

/**
 * Find IPA representation for a phoneme mnemonic
 */
static const char* find_ipa(const mg2p_phoneme_table_t* table,
                            const char* mnemonic) {
    for (size_t i = 0; i < sizeof(COMMON_IPA_MAP) / sizeof(COMMON_IPA_MAP[0]); i++) {
        if (strcmp(COMMON_IPA_MAP[i].mnemonic, mnemonic) == 0) {
            return COMMON_IPA_MAP[i].ipa;
        }
    }
    const char* locale = mg2p_phoneme_table_locale(table);
    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    if (desc && desc->ipa_lookup) {
        return desc->ipa_lookup(mnemonic);
    }
    return NULL;
}

/**
 * Render phoneme string to IPA or Kirshenbaum format
 *
 * Input:  Space-separated phoneme mnemonics (e.g., "h e l @U")
 * Output: IPA (e.g., "heləʊ") or Kirshenbaum (e.g., "h e l @U")
 */
mg2p_err_t mg2p_render_phoneme_string(const mg2p_phoneme_table_t* table,
                                          const char* phonemes,
                                          char* output,
                                          size_t out_size,
                                          mg2p_format_t format,
                                          const char* separator,
                                          const char* tie) {
    if (!table || !phonemes || !output || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }
    output[0] = '\0';

    // Default separator (none for IPA, space for Kirshenbaum)
    if (!separator) {
        separator = (format == MG2P_FORMAT_IPA) ? "" : " ";
    }

    // Default tie (none)
    if (!tie) {
        tie = "";
    }

    char* out_ptr = output;
    size_t out_remaining = out_size;
    bool first = true;
    const char* pending_stress = NULL;

    // Parse phoneme string (space-separated)
    char ph_buffer[32];
    const char* p = phonemes;

    while (*p && out_remaining > 1) {
        // Skip whitespace
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;

        // Extract phoneme mnemonic
        size_t i = 0;
        while (*p && *p != ' ' && *p != '\t' && i < sizeof(ph_buffer) - 1) {
            ph_buffer[i++] = *p++;
        }
        ph_buffer[i] = '\0';

        if (i == 0) continue;  // Empty phoneme

        // Convert to IPA or keep as Kirshenbaum
        const char* rendered;
        const char* stress = NULL;
        if (strcmp(ph_buffer, "_^_") == 0) {
            ESP_LOGE(TAG, "Language-switch phoneme is unsupported in this build");
            output[0] = '\0';
            return MG2P_ERR_NOT_SUPPORTED;
        }
        if (format == MG2P_FORMAT_IPA) {
            const char* mnemonic = ph_buffer;
            if (strcmp(mnemonic, "'") == 0) {
                pending_stress = "ˈ";
                continue;
            }
            if (strcmp(mnemonic, "''") == 0 || strcmp(mnemonic, ",") == 0 || strcmp(mnemonic, ",,") == 0) {
                pending_stress = "ˌ";
                continue;
            }
            if (strcmp(mnemonic, "=") == 0) {
                pending_stress = "ˈ";
                continue;
            }
            if (mnemonic[0] == '\'') {
                if (mnemonic[1] == '\'') {
                    stress = "ˌ";
                    mnemonic += 2;
                } else {
                    stress = "ˈ";
                    mnemonic++;
                }
            } else if (mnemonic[0] == ',') {
                if (mnemonic[1] == ',') {
                    stress = "ˌ";
                    mnemonic += 2;
                } else {
                    stress = "ˌ";
                    mnemonic++;
                }
            } else {
                stress = pending_stress;
            }
            pending_stress = NULL;
            rendered = find_ipa(table, mnemonic);
            if (!rendered) {
                if (mnemonic[0] == '%' || mnemonic[0] == '_') {
                    rendered = find_ipa(table, mnemonic + 1);
                } else if (mnemonic[0] == '#') {
                    if (mnemonic[1] == 'X') {
                        rendered = "";
                    } else {
                        rendered = find_ipa(table, mnemonic + 1);
                    }
                }
                if (!rendered) {
                    size_t mlen = strlen(mnemonic);
                    if (mlen > 1 && mnemonic[mlen - 1] == '#') {
                        char base_m[16];
                        if (mlen < sizeof(base_m)) {
                            memcpy(base_m, mnemonic, mlen - 1);
                            base_m[mlen - 1] = '\0';
                            rendered = find_ipa(table, base_m);
                        }
                    }
                }
                if (!rendered) {
                    output[0] = '\0';
                    return MG2P_ERR_NOT_FOUND;
                }
            }
        } else {
            rendered = ph_buffer;  // Kirshenbaum = mnemonic
        }

        size_t separator_len = first ? 0 : strlen(separator);
        size_t stress_len = stress ? strlen(stress) : 0;
        size_t rendered_len = strlen(rendered);
        if (separator_len + stress_len + rendered_len >= out_remaining) {
            ESP_LOGE(TAG, "Output buffer too small while rendering '%s'", phonemes);
            output[0] = '\0';
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }

        if (separator_len > 0) {
            memcpy(out_ptr, separator, separator_len);
            out_ptr += separator_len;
            out_remaining -= separator_len;
        }
        if (stress_len > 0) {
            memcpy(out_ptr, stress, stress_len);
            out_ptr += stress_len;
            out_remaining -= stress_len;
        }
        memcpy(out_ptr, rendered, rendered_len);
        out_ptr += rendered_len;
        out_remaining -= rendered_len;
        *out_ptr = '\0';
        first = false;
    }

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p) {
        ESP_LOGE(TAG, "Output buffer too small while rendering '%s'", phonemes);
        output[0] = '\0';
        return MG2P_ERR_BUFFER_TOO_SMALL;
    }

    if (pending_stress) {
        output[0] = '\0';
        return MG2P_ERR_INVALID_ARG;
    }

    *out_ptr = '\0';

    ESP_LOGD(TAG, "Rendered '%s' to '%s' (format=%d)",
             phonemes, output, format);

    return MG2P_OK;
}
