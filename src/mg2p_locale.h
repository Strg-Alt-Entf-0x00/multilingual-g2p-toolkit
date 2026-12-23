/**
 * @file mg2p_locale.h
 * @brief Pluggable Locale Descriptor Registry for Multilingual G2P
 *
 * Unifies all compiled language packs behind a single static const Flash ROM
 * descriptor table. Eliminates scattered per-locale if/else chains across
 * src/ and enables clean-room rule-first expansion to any number of languages.
 */

#ifndef MG2P_LOCALE_H
#define MG2P_LOCALE_H

#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Complete static Flash ROM descriptor for a compiled G2P locale.
 */
typedef struct {
    const char* locale;                         /**< Canonical BCP 47 tag (e.g., "es-ES") */
    const char* name;                           /**< Human-readable language name */
    const mg2p_phoneme_t* phonemes;           /**< Static ROM phoneme inventory */
    size_t num_phonemes;                        /**< Count of phonemes in inventory */
    const char* (*ipa_lookup)(const char* m);   /**< Mnemonic -> Unicode IPA lookup */

    const mg2p_dict_entry_t* dict_entries;    /**< Sorted exception dictionary (minimal) */
    size_t dict_count;                          /**< Exception entry count */
    bool dict_use_compressed;                   /**< True for Huffman compressed DE dict */

    const mg2p_normalize_ops_t* normalize_ops;/**< Stage 1 normalization ops */
    bool preserve_diacritics;                   /**< Keep Latin accents during Stage 1 */

    /** Stage 3: Rule-first grapheme-to-phoneme engine (returns raw mnemonics) */
    mg2p_err_t (*text_to_phonemes)(const char* word, char* out, size_t out_size);

    /** Stage 5: Locale post-lexical phonology (spaced mnemonics in-place) */
    mg2p_err_t (*apply_phonology)(char* spaced_phonemes, size_t buf_size);

    /** True if locale assigns exact lexical stress inside its own rule/phonology pass */
    bool custom_stress_engine;
} mg2p_locale_desc_t;

/**
 * @brief Look up a compiled locale descriptor by exact BCP 47 tag.
 */
const mg2p_locale_desc_t* mg2p_locale_find(const char* locale);

/**
 * @brief Return NULL-terminated static list of compiled locale tags.
 */
const char** mg2p_locale_list(size_t* out_count);

#ifdef __cplusplus
}
#endif

#endif /* MG2P_LOCALE_H */
