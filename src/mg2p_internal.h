/**
 * @file mg2p_internal.h
 * @brief Internal types and function declarations
 *
 * Private API for mg2p components. Not exposed to users.
 */

#ifndef MG2P_INTERNAL_H
#define MG2P_INTERNAL_H

#include "mg2p.h"
#include "mg2p_platform.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* ========================================================================
 * Memory Management (mg2p_memory.c)
 * ======================================================================== */

/**
 * @brief Allocate memory with PSRAM preference if configured
 */
void* mg2p_malloc(size_t size, const mg2p_config_t* config);

/**
 * @brief Allocate and zero memory
 */
void* mg2p_calloc(size_t nmemb, size_t size, const mg2p_config_t* config);

/**
 * @brief Reallocate memory
 */
void* mg2p_realloc(void* ptr, size_t size, const mg2p_config_t* config);

/**
 * @brief Free memory
 */
void mg2p_free(void* ptr);

/**
 * @brief Duplicate string with PSRAM preference
 */
char* mg2p_strdup(const char* s, const mg2p_config_t* config);

/**
 * @brief Allocate memory with a requested power-of-two alignment
 */
void* mg2p_malloc_aligned(size_t size, size_t alignment,
                            const mg2p_config_t* config);

/**
 * @brief Log current heap statistics when debug logging is enabled
 */
void mg2p_print_heap_info(void);

/* ========================================================================
 * Phoneme Table (mg2p_phoneme.c)
 * ======================================================================== */

/* Phoneme classification types */
#define MG2P_PHONEME_INVALID    0
#define MG2P_PHONEME_PAUSE      1
#define MG2P_PHONEME_STRESS     2
#define MG2P_PHONEME_VOWEL      3
#define MG2P_PHONEME_LIQUID     4
#define MG2P_PHONEME_STOP       5
#define MG2P_PHONEME_VSTOP      6
#define MG2P_PHONEME_FRICATIVE  7
#define MG2P_PHONEME_VFRICATIVE 8
#define MG2P_PHONEME_NASAL      9
#define MG2P_PHONEME_VIRTUAL    10
#define MG2P_PHONEME_AFFRICATE  11

/* Phoneme flags */
#define MG2P_PHONEME_FLAG_UNSTRESSED   0x0001
#define MG2P_PHONEME_FLAG_NOLINK       0x0002
#define MG2P_PHONEME_FLAG_RHOTIC       0x0004

/**
 * Phoneme structure (internal representation)
 */

typedef struct {
    char mnemonic[8];      // Phoneme mnemonic ("@", "h", "l", etc.)
    uint8_t code;          // Numeric code (1-255)
    uint8_t type;          // PH_VOWEL, PH_STOP, etc.
    char* ipa;             // IPA string (optional, in PSRAM)
    uint8_t stress_type;   // For stress phonemes
    uint16_t flags;        // Feature flags
    char* program;         // Phoneme program text (raw, unparsed)
} mg2p_phoneme_t;

typedef struct mg2p_phoneme_table_s mg2p_phoneme_table_t;
typedef struct mg2p_translator_s mg2p_translator_t;
mg2p_err_t mg2p_phoneme_table_init(const char* lang,
                                       const mg2p_config_t* config,
                                       mg2p_phoneme_table_t** out);

void mg2p_phoneme_table_deinit(mg2p_phoneme_table_t* table);

size_t mg2p_phoneme_table_size(const mg2p_phoneme_table_t* table);
size_t mg2p_phoneme_table_count(const mg2p_phoneme_table_t* table);
const char* mg2p_phoneme_table_locale(const mg2p_phoneme_table_t* table);

const char* mg2p_german_ipa_lookup(const char* mnemonic);
const char* mg2p_en_US_ipa_lookup(const char* mnemonic);

/**
 * @brief Look up phoneme by mnemonic
 *
 * @param table Phoneme table
 * @param mnemonic Phoneme mnemonic (e.g. "r", "r/", "@")
 * @return Phoneme pointer or NULL if not found
 */
const mg2p_phoneme_t* mg2p_phoneme_lookup(
    const mg2p_phoneme_table_t* table,
    const char* mnemonic
);

/**
 * @brief Parse concatenated phoneme string (greedy longest-match)
 *
 * @param phoneme_table  Phoneme table for lookups
 * @param input          Input string (e.g., "h@loU")
 * @param output         Output array of phoneme pointers
 * @param max_output     Size of output array
 * @param out_count      Number of phonemes parsed (output)
 * @return MG2P_OK on success
 */
mg2p_err_t mg2p_parse_phoneme_string(
    const mg2p_phoneme_table_t* phoneme_table,
    const char* input,
    const mg2p_phoneme_t** output,
    size_t max_output,
    size_t* out_count
);

/**
 * @brief Execute phoneme programs on a phoneme string (high-level integration)
 *
 * Converts string â†’ list â†’ executes programs â†’ compacts â†’ converts back to string
 *
 * @param phoneme_table Phoneme table for lookups
 * @param phoneme_str Input/output phoneme string (modified in place)
 * @param buf_size Size of phoneme_str buffer
 * @return MG2P_OK on success
 */
mg2p_err_t mg2p_stress_apply(
    const mg2p_phoneme_table_t* phoneme_table,
    char* phoneme_str,
    size_t buf_size
);

/* ========================================================================
 * Rule Matching (mg2p_rules.c)
 * ======================================================================== */

/**
 * Match rules at given position in text
 *
 * @param text Input text (lowercase)
 * @param pos Current position
 * @param out_phoneme Output phoneme buffer
 * @param out_len Output buffer size
 * @return Number of characters consumed (0 if no match)
 */
size_t mg2p_match_rule(const char* lang, const char* text, size_t pos,
                         char* out_phoneme, size_t out_len);

/**
 * Convert text to phonemes using rule matching
 *
 * @param text Input text
 * @param output Output phoneme buffer
 * @param out_size Output buffer size
 * @return MG2P_OK on success
 */
mg2p_err_t mg2p_text_to_phonemes(const char* lang, const char* text,
                                      char* output,
                                      size_t out_size);

/**
 * Get number of rules loaded
 */
size_t mg2p_rules_count(void);

/* ========================================================================
 * Dictionary (mg2p_dictionary.c)
 * ======================================================================== */

/**
 * @brief Embedded dictionary entry structure (used in static dictionary data)
 *
 * This is the compact format for embedded dictionaries (en_dict_full.c).
 * It gets converted to runtime mg2p_dict_entry_t when loaded.
 */
typedef struct {
    const char* word;       // Dictionary word (UTF-8)
    const char* phonemes;   // Phoneme string (Kirshenbaum)
    uint32_t flags;         // Dictionary flags
} mg2p_dict_entry_embedded_t;

/* mg2p_dict_entry_t is declared in mg2p.h */

/**
 * @brief Dictionary structure (case-normalized sorted array)
 *
 * MEMORY OPTIMIZATION: Binary array instead of hash-table
 * - Hash-table: 736 KB for 6,641 entries (DOESN'T FIT in 576 KB DRAM!)
 * - Binary array: 184 KB for 6,641 entries (FITS with 392 KB free!)
 */
typedef struct mg2p_dictionary_s {
    mg2p_dict_entry_t* entries;   // Sorted array (by word)
    size_t count;                    // Number of entries
    const uint8_t* binary_data;     // Binary data (if loaded from file)
    const mg2p_config_t* config;  // Configuration reference
    bool use_compressed;             // Use the compressed German dictionary
} mg2p_dictionary_t;

mg2p_err_t mg2p_dictionary_init(const char* lang,
                                    const mg2p_config_t* config,
                                    mg2p_dictionary_t** out);

void mg2p_dictionary_deinit(mg2p_dictionary_t* dict);

size_t mg2p_dictionary_size(const mg2p_dictionary_t* dict);

/**
 * @brief Load embedded dictionary data for a locale
 *
 * @param dict Dictionary instance
 * @param lang BCP 47 locale identifier ("de-DE", "en-US", etc.)
 * @return MG2P_OK on success
 */
mg2p_err_t mg2p_dictionary_load_embedded(mg2p_dictionary_t* dict,
                                            const char* lang);

mg2p_err_t mg2p_dictionary_lookup(mg2p_dictionary_t* dict,
                                      const char* word,
                                      char* phonemes_out,
                                      size_t out_size,
                                      uint32_t* flags_out);

/* ========================================================================
 * Binary Dictionary Loader (mg2p_dict_binary.c)
 * ======================================================================== */

/**
 * @brief Load binary dictionary from memory
 *
 * @param data Binary dictionary data (must remain valid!)
 * @param size Size of binary data
 * @param out_dict Output dictionary structure
 * @return ESP_OK on success
 */
esp_err_t mg2p_dict_load_binary(const uint8_t *data, size_t size,
                                   mg2p_dictionary_t *out_dict);

/**
 * @brief Load binary dictionary from file (SPIFFS/LittleFS)
 *
 * @param path File path (e.g., "/spiffs/en.dictbin")
 * @param out_dict Output dictionary structure
 * @return ESP_OK on success
 */
esp_err_t mg2p_dict_load_file(const char *path, mg2p_dictionary_t *out_dict);

/**
 * @brief Free binary dictionary
 *
 * @param dict Dictionary to free
 */
void mg2p_dict_free_binary(mg2p_dictionary_t *dict);

/* ========================================================================
 * Translator (mg2p_dictionary.c)
 * ======================================================================== */



mg2p_err_t mg2p_translator_init(const char* lang,
                                    const mg2p_config_t* config,
                                    mg2p_phoneme_table_t* phoneme_table,
                                    mg2p_dictionary_t* dictionary,
                                    mg2p_translator_t** out);

void mg2p_translator_deinit(mg2p_translator_t* translator);

size_t mg2p_translator_size(const mg2p_translator_t* translator);

mg2p_err_t mg2p_translator_phonemize(mg2p_translator_t* translator,
                                         const char* text,
                                         char* output,
                                         size_t out_size,
                                         const mg2p_options_t* options);

/* ========================================================================
 * Rendering (mg2p_render.c)
 * ======================================================================== */

mg2p_err_t mg2p_render_phoneme_string(const mg2p_phoneme_table_t* table,
                                          const char* phonemes,
                                          char* output,
                                          size_t out_size,
                                          mg2p_format_t format,
                                          const char* separator,
                                          const char* tie);

/* ========================================================================
 * Hardware Acceleration (mg2p_hwaccel.c)
 * ======================================================================== */

#ifdef CONFIG_MG2P_ENABLE_HWACCEL

/**
 * @brief Initialize PIE (Programmable IO Engine) for rule matching
 */
mg2p_err_t mg2p_hwaccel_init(void);

/**
 * @brief Cleanup hardware acceleration
 */
void mg2p_hwaccel_deinit(void);

/**
 * @brief Hardware-accelerated string pattern matching
 *
 * Uses ESP32-P4 PIE for parallel pattern matching
 */
int mg2p_hwaccel_match(const char* text, const char* pattern, size_t text_len);

#endif /* CONFIG_MG2P_ENABLE_HWACCEL */

/* ========================================================================
 * Utilities
 * ======================================================================== */

/**
 * @brief UTF-8 string length (character count, not bytes)
 */
size_t mg2p_utf8_strlen(const char* s);

/**
 * @brief UTF-8 character at position
 */
uint32_t mg2p_utf8_at(const char* s, size_t pos, size_t* bytes_read);

/**
 * @brief Normalize Unicode (NFD for combining marks)
 */
void mg2p_utf8_normalize(const char* input, char* output, size_t out_size);

/**
 * @brief Case conversion (language-aware)
 */
void mg2p_utf8_tolower(const char* input, char* output, size_t out_size);

/* ========================================================================
 * Debug Helpers
 * ======================================================================== */

#ifdef CONFIG_MG2P_DEBUG_LOGGING
#define MG2P_DEBUG(fmt, ...) ESP_LOGD("mg2p", fmt, ##__VA_ARGS__)
#else
#define MG2P_DEBUG(fmt, ...) do {} while(0)
#endif

/* ESP32-P4 specific: Cache alignment for DMA buffers */
#ifdef CONFIG_MG2P_CACHE_LINE_SIZE
#define MG2P_CACHE_LINE_SIZE CONFIG_MG2P_CACHE_LINE_SIZE
#else
#define MG2P_CACHE_LINE_SIZE 64
#endif

#define MG2P_ALIGN_CACHE __attribute__((aligned(MG2P_CACHE_LINE_SIZE)))

/* Prefetch hint for cache optimization */
#define mg2p_prefetch(addr) __builtin_prefetch((addr), 0, 3)

/* IRAM placement for hot paths (if enabled) */
#ifdef CONFIG_MG2P_IRAM_HOTPATHS
#define MG2P_IRAM_ATTR IRAM_ATTR
#else
#define MG2P_IRAM_ATTR
#endif

#endif /* MG2P_INTERNAL_H */
