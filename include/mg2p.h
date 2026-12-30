/**
 * @file mg2p.h
 * @brief Multilingual G2P - Native Embedded G2P Engine for ESP32-P4 / RISC-V
 *
 * High-performance, clean-room G2P (grapheme-to-phoneme) engine for embedded systems,
 * optimized for ESP32-P4 Rev 1.3 with hardware acceleration support.
 *
 * @license Unlicensed / Permissive Open Source (100% Native Architecture)
 * @version 1.0.0
 */

#ifndef MG2P_H
#define MG2P_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Version information */
#define MG2P_VERSION_MAJOR 2
#define MG2P_VERSION_MINOR 1
#define MG2P_VERSION_PATCH 0
#define MG2P_VERSION "2.1.0"

/* Error codes */
typedef enum {
    MG2P_OK = 0,              /**< Success */
    MG2P_ERR_INVALID_ARG,     /**< Invalid argument */
    MG2P_ERR_NO_MEM,          /**< Out of memory */
    MG2P_ERR_NOT_FOUND,       /**< Language/resource not found */
    MG2P_ERR_BUFFER_TOO_SMALL,/**< Output buffer too small */
    MG2P_ERR_INVALID_LANG,    /**< Invalid locale identifier */
    MG2P_ERR_INIT_FAILED,     /**< Initialization failed */
    MG2P_ERR_NOT_INITIALIZED, /**< Handle not initialized */
    MG2P_ERR_INVALID_SIZE,    /**< Invalid size or length */
    MG2P_ERR_NOT_SUPPORTED,   /**< Operation not supported */
} mg2p_err_t;

/* Forward declarations */
typedef struct mg2p_handle_s* mg2p_handle_t;

/**
 * @brief Configuration structure for mg2p initialization
 */
typedef struct {
    bool use_psram;              /**< Store locale data in PSRAM */
    bool enable_hwaccel;         /**< Enable hardware acceleration (PIE) */
    bool force_compat;           /**< Force strict legacy compatibility mode */
    uint16_t dict_cache_size;    /**< Dictionary cache size (entries) */
    uint16_t max_word_length;    /**< Maximum word length (bytes, UTF-8) */
} mg2p_config_t;

/**
 * @brief Default configuration initializer macro
 */
#define MG2P_CONFIG_DEFAULT() { \
    .use_psram = true, \
    .enable_hwaccel = true, \
    .force_compat = false, \
    .dict_cache_size = 256, \
    .max_word_length = 128, \
}

/**
 * @brief Text rendering format for the current string-output APIs
 *
 * These formats render phonemization results as strings; consumers must not
 * treat either rendering as the final structured machine-readable contract.
 * The project-level pronunciation target and structured API direction are
 * documented in the repository README.
 */
typedef enum {
    MG2P_FORMAT_IPA,          /**< Unicode IPA with stress marks */
    MG2P_FORMAT_KIRSHENBAUM,  /**< ASCII Kirshenbaum representation */
} mg2p_format_t;

/**
 * @brief Phonemization options
 */
typedef struct {
    mg2p_format_t format;      /**< Output format (IPA/Kirshenbaum) */
    const char* separator;       /**< Phoneme separator (NULL = none) */
    const char* tie;             /**< Tie character for multi-char phonemes */
    int8_t tonic_stress;         /**< Force tonic stress level (-1 = auto) */
    bool rules_only;             /**< Bypass dictionary, evaluate morphology + rules + phonology */
} mg2p_options_t;

/**
 * @brief Default phonemization options
 */
#define MG2P_OPTIONS_DEFAULT() { \
    .format = MG2P_FORMAT_IPA, \
    .separator = NULL, \
    .tie = NULL, \
    .tonic_stress = -1, \
    .rules_only = false, \
}

/**
 * @brief Performance statistics (if CONFIG_MG2P_STATS_COLLECTION=y)
 */
typedef struct {
    uint32_t phonemize_calls;    /**< Total phonemize() calls */
    uint32_t dict_hits;          /**< Dictionary cache hits */
    uint32_t dict_misses;        /**< Dictionary cache misses */
    uint32_t total_chars;        /**< Total characters processed */
    uint64_t total_time_us;      /**< Total processing time (microseconds) */
    uint32_t peak_heap_used;     /**< Peak heap usage (bytes) */
} mg2p_stats_t;

/* ========================================================================
 * Stage 6: Structured Phoneme Stream Types
 * ======================================================================== */

/**
 * @brief Stress level of a discrete phonetic segment.
 */
typedef enum {
    MG2P_STRESS_NONE = 0,
    MG2P_STRESS_PRIMARY = 1,
    MG2P_STRESS_SECONDARY = 2,
} mg2p_stress_t;

/**
 * @brief Structural boundary following a discrete segment.
 */
typedef enum {
    MG2P_BOUNDARY_NONE = 0,
    MG2P_BOUNDARY_SYLLABLE = 1,   /**< Syllable boundary (.) */
    MG2P_BOUNDARY_MORPHEME = 2,   /**< Morpheme boundary (-) */
    MG2P_BOUNDARY_WORD = 3,       /**< Word boundary (space) */
    MG2P_BOUNDARY_PAUSE = 4,      /**< Punctuation / pause */
} mg2p_boundary_t;

/**
 * @brief Discrete phonetic segment with linguistic annotations.
 */
typedef struct {
    uint8_t segment_id;             /**< Stable, language-independent segment enum */
    uint8_t stress : 2;             /**< Stress marker (mg2p_stress_t) */
    uint8_t boundary : 3;           /**< Trailing boundary (mg2p_boundary_t) */
    uint8_t length_modifier : 2;    /**< 0=Normal, 1=Half-long, 2=Long (:) */
    uint8_t reserved : 1;
} mg2p_segment_t;

/**
 * @brief Complete structured pronunciation stream.
 */
typedef struct {
    uint16_t version;               /**< API version (0x0100 for v1.0) */
    uint16_t segment_count;         /**< Number of segments in stream */
    const mg2p_segment_t *segments;/**< Pointer to continuous segment array */
} mg2p_stream_t;

/**
 * @brief Discrete dictionary entry (word -> raw phonemes).
 */
typedef struct {
    const char* word;
    const char* phonemes;
    uint32_t flags;
} mg2p_dict_entry_t;

/* ========================================================================
 * Core API
 * ======================================================================== */

/**
 * @brief Initialize a G2P translator for a specific locale
 *
 * @param[in]  locale Exact BCP 47 locale identifier (e.g., "de-DE" or "en-US"); aliases are not accepted
 * @param[in]  config Configuration (NULL = default)
 * @param[out] handle Output handle
 *
 * @return MG2P_OK on success, error code otherwise
 *
 * @note Thread-safe: Multiple handles can coexist
 * @note Locale data loaded from embedded flash/PSRAM
 *
 * Example:
 * @code
 * mg2p_handle_t g2p;
 * mg2p_config_t config = MG2P_CONFIG_DEFAULT();
 * if (mg2p_init("en-US", &config, &g2p) == MG2P_OK) {
 *     // Use g2p...
 *     mg2p_deinit(g2p);
 * }
 * @endcode
 */
mg2p_err_t mg2p_init(const char* locale, const mg2p_config_t* config,
                         mg2p_handle_t* handle);

/**
 * @brief Convert text to phonemes
 *
 * @param[in]  handle   G2P handle from mg2p_init()
 * @param[in]  text     Input text (UTF-8)
 * @param[out] output   Output buffer for phonemes
 * @param[in]  out_size Output buffer size (bytes)
 * @param[in]  ipa      true = IPA format, false = Kirshenbaum
 *
 * @return MG2P_OK on success, error code otherwise
 *
 * @note Output is NUL-terminated UTF-8 string
 * @note Thread-safe with different handles, not with same handle
 *
 * Example:
 * @code
 * char phonemes[256];
 * mg2p_phonemize(g2p, "hello world", phonemes, sizeof(phonemes), true);
 * printf("IPA: %s\n", phonemes);  // həlˈəʊ wˈɜːld
 * @endcode
 */
mg2p_err_t mg2p_phonemize(mg2p_handle_t handle, const char* text,
                              char* output, size_t out_size, bool ipa);

/**
 * @brief Convert text to phonemes with extended options
 *
 * @param[in]  handle  G2P handle
 * @param[in]  text    Input text (UTF-8)
 * @param[out] output  Output buffer
 * @param[in]  out_size Output buffer size
 * @param[in]  options Phonemization options (NULL = default IPA)
 *
 * @return MG2P_OK on success, error code otherwise
 *
 * Example:
 * @code
 * mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
 * opts.separator = "_";
 * opts.format = MG2P_FORMAT_KIRSHENBAUM;
 * mg2p_phonemize_ex(g2p, "cat", output, sizeof(output), &opts);
 * // Output: "k_'a_t"
 * @endcode
 */
mg2p_err_t mg2p_phonemize_ex(mg2p_handle_t handle, const char* text,
                                 char* output, size_t out_size,
                                 const mg2p_options_t* options);

/**
 * @brief Convert text to a structured pronunciation stream (Stage 6)
 *
 * Populates caller-provided segment buffer with numeric phonetic segment IDs
 * and prosodic annotations. Fast path with zero heap allocations, designed
 * for embedded TTS acoustic models and formant synthesizers.
 *
 * @param[in]  handle       G2P handle from mg2p_init()
 * @param[in]  text         Input text (UTF-8)
 * @param[out] seg_buf      Buffer to receive discrete phonetic segments
 * @param[in]  max_segments Capacity of seg_buf
 * @param[out] out_stream   Stream header describing populated segments
 *
 * @return MG2P_OK on success, error code otherwise
 */
mg2p_err_t mg2p_phonemize_stream(mg2p_handle_t handle,
                                     const char* text,
                                     mg2p_segment_t* seg_buf,
                                     size_t max_segments,
                                     mg2p_stream_t* out_stream);

/**
 * @brief Render raw phoneme string (phonetic mnemonics) to IPA/Kirshenbaum
 *
 * @param[in]  handle   G2P handle
 * @param[in]  phonemes Raw phoneme string (e.g., "h@l'oU w'3:ld")
 * @param[out] output   Output buffer
 * @param[in]  out_size Output buffer size
 * @param[in]  ipa      true = IPA, false = Kirshenbaum
 *
 * @return MG2P_OK on success, error code otherwise
 *
 * @note This is the rendering-only path for [[...]] embedded phonemes
 */
mg2p_err_t mg2p_render(mg2p_handle_t handle, const char* phonemes,
                           char* output, size_t out_size, bool ipa);

/**
 * @brief Split a compound word into morphemes using the morphological trie
 *
 * @param[in]  lang        BCP 47 language code (e.g., "de-DE")
 * @param[in]  word        Input word (UTF-8)
 * @param[out] out_buffer  Buffer to receive hyphen-separated morphemes
 * @param[in]  max_len     Capacity of out_buffer
 *
 * @return true if decomposed into multiple morphemes, false if monomorphemic
 */
bool mg2p_morph_split(const char* lang, const char* word,
                        char* out_buffer, size_t max_len);

/**
 * @brief Deinitialize and free resources
 *
 * @param[in] handle G2P handle to destroy
 *
 * @note After this call, handle is invalid and must not be used
 */
void mg2p_deinit(mg2p_handle_t handle);

/**
 * @brief Access raw dictionary entries for analysis and verification
 *
 * @param[in]  handle       G2P handle
 * @param[out] out_entries  Pointer to array of dictionary entries
 * @param[out] out_count    Number of entries
 * @return MG2P_OK on success
 */
mg2p_err_t mg2p_get_dictionary(mg2p_handle_t handle,
                                   const mg2p_dict_entry_t** out_entries,
                                   size_t* out_count);

/* ========================================================================
 * Utility Functions
 * ======================================================================== */

/**
 * @brief Get supported locale list
 *
 * @param[out] count Number of locales returned
 * @return Array of BCP 47 locale identifiers (NULL-terminated strings)
 *
 * @note Returned array is static, do not free()
 */
const char** mg2p_get_locales(size_t* count);

/**
 * @brief Check if a locale is available
 *
 * @param[in] locale Exact BCP 47 locale identifier
 * @return true if the locale is supported and data is embedded
 */
bool mg2p_locale_available(const char* locale);

/**
 * @brief Get error string for error code
 *
 * @param[in] err Error code
 * @return Human-readable error string
 */
const char* mg2p_err_str(mg2p_err_t err);

/**
 * @brief Get version string
 *
 * @return Version string (e.g., "1.0.0")
 */
const char* mg2p_version(void);

/* ========================================================================
 * Performance & Debugging
 * ======================================================================== */

/**
 * @brief Get performance statistics (if CONFIG_MG2P_STATS_COLLECTION=y)
 *
 * @param[in]  handle G2P handle
 * @param[out] stats  Statistics structure
 *
 * @return MG2P_OK on success
 *
 * @note Returns MG2P_ERR_NOT_FOUND if stats collection is disabled
 */
mg2p_err_t mg2p_get_stats(mg2p_handle_t handle, mg2p_stats_t* stats);

/**
 * @brief Reset performance statistics
 *
 * @param[in] handle G2P handle
 */
void mg2p_reset_stats(mg2p_handle_t handle);

/**
 * @brief Get current heap usage for this handle
 *
 * @param[in] handle G2P handle
 * @return Heap usage in bytes
 */
size_t mg2p_get_heap_usage(mg2p_handle_t handle);

/**
 * @brief Normalize text for speech synthesis (Stage 1: numbers, ordinals, units, abbreviations).
 *
 * @param[in]  locale   Target BCP 47 locale (e.g. "de-DE", "en-US", "es-ES", "fr-FR", "it-IT", "pt-BR", "tr-TR")
 * @param[in]  input    Raw UTF-8 input text
 * @param[out] output   Destination buffer for normalized text
 * @param[in]  out_size Size of destination buffer
 * @return MG2P_OK on success, error code otherwise
 */
mg2p_err_t mg2p_normalize_text(const char *locale,
                               const char *input,
                               char *output,
                               size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* MG2P_H */
