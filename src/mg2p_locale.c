/**
 * @file mg2p_locale.c
 * @brief Static Flash ROM Locale Registry for Multilingual G2P
 */

#include "mg2p_locale.h"
#include "mg2p_phonology.h"
#include <string.h>

/* ---- de-DE declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_DE_DE
extern const mg2p_phoneme_t MG2P_PHONEMES_DE_DE[];
extern const size_t MG2P_NUM_PHONEMES_DE_DE;
extern const char* mg2p_german_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_DE_DE;
#ifndef CONFIG_MG2P_DICT_HUFFMAN_TRIE
extern const mg2p_dict_entry_t DICT_DE_DE[];
extern const size_t DICT_DE_DE_SIZE;
#endif
extern mg2p_err_t mg2p_de_DE_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_de_DE_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- en-US declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_EN_US
extern const mg2p_phoneme_t MG2P_PHONEMES_EN_US[];
extern const size_t MG2P_NUM_PHONEMES_EN_US;
extern const char* mg2p_en_US_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_EN_US;
extern const mg2p_dict_entry_t DICT_EN_US[];
extern const size_t DICT_EN_US_SIZE;
extern mg2p_err_t mg2p_en_US_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_en_US_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- es-ES declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_ES_ES
extern const mg2p_phoneme_t MG2P_PHONEMES_ES_ES[];
extern const size_t MG2P_NUM_PHONEMES_ES_ES;
extern const char* mg2p_es_ES_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_ES_ES;
extern const mg2p_dict_entry_t DICT_ES_ES[];
extern const size_t DICT_ES_ES_SIZE;
extern mg2p_err_t mg2p_es_ES_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_es_ES_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- fr-FR declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_FR_FR
extern const mg2p_phoneme_t MG2P_PHONEMES_FR_FR[];
extern const size_t MG2P_NUM_PHONEMES_FR_FR;
extern const char* mg2p_fr_FR_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_FR_FR;
extern const mg2p_dict_entry_t DICT_FR_FR[];
extern const size_t DICT_FR_FR_SIZE;
extern mg2p_err_t mg2p_fr_FR_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_fr_FR_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- it-IT declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_IT_IT
extern const mg2p_phoneme_t MG2P_PHONEMES_IT_IT[];
extern const size_t MG2P_NUM_PHONEMES_IT_IT;
extern const char* mg2p_it_IT_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_IT_IT;
extern const mg2p_dict_entry_t DICT_IT_IT[];
extern const size_t DICT_IT_IT_SIZE;
extern mg2p_err_t mg2p_it_IT_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_it_IT_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- pt-BR declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_PT_BR
extern const mg2p_phoneme_t MG2P_PHONEMES_PT_BR[];
extern const size_t MG2P_NUM_PHONEMES_PT_BR;
extern const char* mg2p_pt_BR_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_PT_BR;
extern const mg2p_dict_entry_t DICT_PT_BR[];
extern const size_t DICT_PT_BR_SIZE;
extern mg2p_err_t mg2p_pt_BR_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_pt_BR_apply_phonology(char* phonemes, size_t buf_size);
#endif

/* ---- tr-TR declarations ---- */
#ifdef CONFIG_MG2P_LOCALE_TR_TR
extern const mg2p_phoneme_t MG2P_PHONEMES_TR_TR[];
extern const size_t MG2P_NUM_PHONEMES_TR_TR;
extern const char* mg2p_tr_TR_ipa_lookup(const char* mnemonic);
extern const mg2p_normalize_ops_t MG2P_NORMALIZE_TR_TR;
extern const mg2p_dict_entry_t DICT_TR_TR[];
extern const size_t DICT_TR_TR_SIZE;
extern mg2p_err_t mg2p_tr_TR_text_to_phonemes(const char* text, char* out, size_t out_size);
extern mg2p_err_t mg2p_tr_TR_apply_phonology(char* phonemes, size_t buf_size);
#endif

static const mg2p_locale_desc_t* get_locale_table(size_t* out_len) {
    static mg2p_locale_desc_t table[8];
    static bool initialized = false;
    static size_t count = 0;

    if (!initialized) {
        count = 0;
#ifdef CONFIG_MG2P_LOCALE_DE_DE
        table[count].locale = "de-DE";
        table[count].name = "German (Standard)";
        table[count].phonemes = MG2P_PHONEMES_DE_DE;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_DE_DE;
        table[count].ipa_lookup = mg2p_german_ipa_lookup;
#ifdef CONFIG_MG2P_DICT_HUFFMAN_TRIE
        table[count].dict_entries = NULL;
        table[count].dict_count = 0;
        table[count].dict_use_compressed = true;
#else
        table[count].dict_entries = DICT_DE_DE;
        table[count].dict_count = DICT_DE_DE_SIZE;
        table[count].dict_use_compressed = false;
#endif
        table[count].normalize_ops = &MG2P_NORMALIZE_DE_DE;
        table[count].preserve_diacritics = false;
        table[count].text_to_phonemes = mg2p_de_DE_text_to_phonemes;
        table[count].apply_phonology = mg2p_de_DE_apply_phonology;
        table[count].custom_stress_engine = false;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_EN_US
        table[count].locale = "en-US";
        table[count].name = "English (General American)";
        table[count].phonemes = MG2P_PHONEMES_EN_US;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_EN_US;
        table[count].ipa_lookup = mg2p_en_US_ipa_lookup;
        table[count].dict_entries = DICT_EN_US;
        table[count].dict_count = DICT_EN_US_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_EN_US;
        table[count].preserve_diacritics = false;
        table[count].text_to_phonemes = mg2p_en_US_text_to_phonemes;
        table[count].apply_phonology = mg2p_en_US_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_ES_ES
        table[count].locale = "es-ES";
        table[count].name = "Spanish (Castilian)";
        table[count].phonemes = MG2P_PHONEMES_ES_ES;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_ES_ES;
        table[count].ipa_lookup = mg2p_es_ES_ipa_lookup;
        table[count].dict_entries = DICT_ES_ES;
        table[count].dict_count = DICT_ES_ES_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_ES_ES;
        table[count].preserve_diacritics = true;
        table[count].text_to_phonemes = mg2p_es_ES_text_to_phonemes;
        table[count].apply_phonology = mg2p_es_ES_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_FR_FR
        table[count].locale = "fr-FR";
        table[count].name = "French (Metropolitan)";
        table[count].phonemes = MG2P_PHONEMES_FR_FR;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_FR_FR;
        table[count].ipa_lookup = mg2p_fr_FR_ipa_lookup;
        table[count].dict_entries = DICT_FR_FR;
        table[count].dict_count = DICT_FR_FR_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_FR_FR;
        table[count].preserve_diacritics = true;
        table[count].text_to_phonemes = mg2p_fr_FR_text_to_phonemes;
        table[count].apply_phonology = mg2p_fr_FR_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_IT_IT
        table[count].locale = "it-IT";
        table[count].name = "Italian (Standard)";
        table[count].phonemes = MG2P_PHONEMES_IT_IT;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_IT_IT;
        table[count].ipa_lookup = mg2p_it_IT_ipa_lookup;
        table[count].dict_entries = DICT_IT_IT;
        table[count].dict_count = DICT_IT_IT_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_IT_IT;
        table[count].preserve_diacritics = true;
        table[count].text_to_phonemes = mg2p_it_IT_text_to_phonemes;
        table[count].apply_phonology = mg2p_it_IT_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_PT_BR
        table[count].locale = "pt-BR";
        table[count].name = "Portuguese (Brazilian)";
        table[count].phonemes = MG2P_PHONEMES_PT_BR;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_PT_BR;
        table[count].ipa_lookup = mg2p_pt_BR_ipa_lookup;
        table[count].dict_entries = DICT_PT_BR;
        table[count].dict_count = DICT_PT_BR_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_PT_BR;
        table[count].preserve_diacritics = true;
        table[count].text_to_phonemes = mg2p_pt_BR_text_to_phonemes;
        table[count].apply_phonology = mg2p_pt_BR_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif

#ifdef CONFIG_MG2P_LOCALE_TR_TR
        table[count].locale = "tr-TR";
        table[count].name = "Turkish (Standard)";
        table[count].phonemes = MG2P_PHONEMES_TR_TR;
        table[count].num_phonemes = MG2P_NUM_PHONEMES_TR_TR;
        table[count].ipa_lookup = mg2p_tr_TR_ipa_lookup;
        table[count].dict_entries = DICT_TR_TR;
        table[count].dict_count = DICT_TR_TR_SIZE;
        table[count].dict_use_compressed = false;
        table[count].normalize_ops = &MG2P_NORMALIZE_TR_TR;
        table[count].preserve_diacritics = true;
        table[count].text_to_phonemes = mg2p_tr_TR_text_to_phonemes;
        table[count].apply_phonology = mg2p_tr_TR_apply_phonology;
        table[count].custom_stress_engine = true;
        count++;
#endif
        initialized = true;
    }

    if (out_len) *out_len = count;
    return table;
}

const mg2p_locale_desc_t* mg2p_locale_find(const char* locale) {
    if (!locale) return NULL;
    size_t count = 0;
    const mg2p_locale_desc_t* table = get_locale_table(&count);
    for (size_t i = 0; i < count; i++) {
        if (strcmp(table[i].locale, locale) == 0) {
            return &table[i];
        }
    }
    return NULL;
}

const char** mg2p_locale_list(size_t* out_count) {
    static const char* names[9];
    size_t count = 0;
    const mg2p_locale_desc_t* table = get_locale_table(&count);
    for (size_t i = 0; i < count; i++) {
        names[i] = table[i].locale;
    }
    names[count] = NULL;
    if (out_count) *out_count = count;
    return names;
}
