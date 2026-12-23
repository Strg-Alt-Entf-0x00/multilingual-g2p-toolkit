/**
 * @file mg2p_eval.c
 * @brief High-Speed Multithreaded C99 Scientific G2P Evaluator (2,000,000+ Words)
 *
 * Evaluates 100% of arbitrary SHA-256 deduplicated open lexicons natively in C99
 * with zero Python Levenshtein overhead. Computes Strict PER, Allophone PER,
 * 95% Wilson Confidence Intervals, Rules-Only PER, Multi-Primary Stress Accuracy,
 * Exact & Allophone Word Accuracy, Top Phoneme Confusions, and Top Error Suffixes.
 */

#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <ctype.h>
#include <math.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define strtok_r(str, delim, saveptr) strtok_s((str), (delim), (saveptr))
#endif

#define MAX_TOKENS 96
#define MAX_VARIANTS 32
#define MAX_STRESS_INDICES 8
#define HT_SIZE 16384 /* power of 2 */
#define HT_MASK (HT_SIZE - 1)
#define MAX_MISMATCHES 40

typedef struct {
    char* word;
    char* variants_raw;
    char* category;
} corpus_row_t;

typedef struct {
    char word[64];
    char category[32];
    char gold[128];
    char predicted[128];
    char rules_only[128];
    bool from_dict;
    int strict_edits;
    int allo_edits;
    bool stress_match;
} mismatch_t;

typedef struct {
    char key[48];
    uint64_t count;
} counter_entry_t;

typedef struct {
    counter_entry_t* slots;
} str_counter_t;

static uint64_t fnv1a_bytes(const char* s, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h ? h : 1;
}

static void counter_init(str_counter_t* c) {
    c->slots = (counter_entry_t*)calloc(HT_SIZE, sizeof(counter_entry_t));
}

static void counter_free(str_counter_t* c) {
    free(c->slots);
    c->slots = NULL;
}

static void counter_add(str_counter_t* c, const char* key, uint64_t delta) {
    if (!key || !*key || !c->slots) return;
    size_t len = strlen(key);
    if (len >= sizeof(c->slots[0].key)) len = sizeof(c->slots[0].key) - 1;
    uint64_t h = fnv1a_bytes(key, len);
    size_t idx = (size_t)(h & HT_MASK);
    for (size_t step = 0; step < HT_SIZE; step++) {
        counter_entry_t* e = &c->slots[idx];
        if (e->count == 0) {
            memcpy(e->key, key, len);
            e->key[len] = '\0';
            e->count = delta;
            return;
        }
        if (strncmp(e->key, key, len) == 0 && e->key[len] == '\0') {
            e->count += delta;
            return;
        }
        idx = (idx + 1) & HT_MASK;
    }
}

static void counter_merge(str_counter_t* dst, const str_counter_t* src) {
    if (!dst->slots || !src->slots) return;
    for (size_t i = 0; i < HT_SIZE; i++) {
        if (src->slots[i].count > 0) {
            counter_add(dst, src->slots[i].key, src->slots[i].count);
        }
    }
}

static int cmp_counter_desc(const void* a, const void* b) {
    const counter_entry_t* ea = (const counter_entry_t*)a;
    const counter_entry_t* eb = (const counter_entry_t*)b;
    if (eb->count > ea->count) return 1;
    if (eb->count < ea->count) return -1;
    return strcmp(ea->key, eb->key);
}

static size_t counter_top(const str_counter_t* c, counter_entry_t* out, size_t max_out) {
    counter_entry_t* all = (counter_entry_t*)malloc(HT_SIZE * sizeof(counter_entry_t));
    if (!all) return 0;
    size_t n = 0;
    for (size_t i = 0; i < HT_SIZE; i++) {
        if (c->slots[i].count > 0) {
            all[n++] = c->slots[i];
        }
    }
    qsort(all, n, sizeof(counter_entry_t), cmp_counter_desc);
    size_t take = n < max_out ? n : max_out;
    for (size_t i = 0; i < take; i++) out[i] = all[i];
    free(all);
    return take;
}

/* UTF-8 decoding helper */
static size_t utf8_decode(const unsigned char* s, uint32_t* cp) {
    unsigned char c = s[0];
    if (c < 0x80) {
        *cp = c;
        return 1;
    } else if ((c & 0xE0) == 0xC0 && s[1]) {
        *cp = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
        return 2;
    } else if ((c & 0xF0) == 0xE0 && s[1] && s[2]) {
        *cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (uint32_t)(s[2] & 0x3F);
        return 3;
    } else if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) {
        *cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) |
              ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
        return 4;
    }
    *cp = c;
    return 1;
}

static size_t utf8_encode(uint32_t cp, char* out) {
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    } else if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* Multi-char IPA tokens sorted longest-first (matching evaluate_g2p.py) */
static const char* const MULTI_CHAR_IPA[] = {
    "ɐ̃w̃", "õj̃", "ẽj̃", "ũj̃", "tːs", "dːz",
    "tʃ", "dʒ", "ts", "dz", "pf", "dʑ", "tɕ",
    "kː", "tː", "pː", "bː", "dː", "ɡː", "fː", "sː", "vː", "lː", "mː", "nː", "rː", "ɲː", "ʎː", "ʃː", "cː",
    "aɪ", "aʊ", "ɔʏ", "ɔɪ", "eɪ", "oʊ", "əʊ", "ɪə", "ɛə", "ʊə",
    "ɐ̃", "ɑ̃", "ɛ̃", "ɔ̃", "œ̃", "ẽ", "ĩ", "õ", "ũ", "j̃", "w̃",
    "aː", "eː", "iː", "oː", "uː", "yː", "øː", "ɛː", "ɔː", "ɜː", "ɑː", "əː",
    "lʲ", NULL
};

static bool is_combining_mark(uint32_t cp) {
    return cp == 0x0303 || cp == 0x032F || cp == 0x0329 || cp == 0x0361 ||
           cp == 0x035C || cp == 0x032A || cp == 0x031E || cp == 0x031D ||
           cp == 0x02D0 /* ː */ || cp == 0x02B2 /* ʲ */ || cp == 0x02B0 /* ʰ */;
}

typedef struct {
    uint64_t hashes[MAX_TOKENS];
    char raw[MAX_TOKENS][16];
    int count;
} tok_seq_t;

static void preprocess_ipa(const char* src, char* dst, size_t dst_size, bool strip_stress) {
    size_t j = 0;
    const unsigned char* p = (const unsigned char*)src;
    while (*p && j + 5 < dst_size) {
        uint32_t cp = 0;
        size_t adv = utf8_decode(p, &cp);
        p += adv;
        if (cp == ' ' || cp == '.' || cp == '\t' || cp == '\r' || cp == '\n') continue;
        if (strip_stress && (cp == 0x02C8 /* ˈ */ || cp == 0x02CC /* ˌ */)) continue;
        if (cp == 'g') cp = 0x0261; /* ɡ */
        j += utf8_encode(cp, dst + j);
    }
    dst[j] = '\0';
}

static void tokenize_ipa(const char* ipa, tok_seq_t* out, bool strip_stress, bool store_raw) {
    char clean[256];
    preprocess_ipa(ipa, clean, sizeof(clean), strip_stress);
    out->count = 0;
    size_t i = 0;
    size_t n = strlen(clean);
    while (i < n && out->count < MAX_TOKENS) {
        const char* matched = NULL;
        size_t mlen = 0;
        for (size_t k = 0; MULTI_CHAR_IPA[k] != NULL; k++) {
            size_t len = strlen(MULTI_CHAR_IPA[k]);
            if (i + len <= n && memcmp(clean + i, MULTI_CHAR_IPA[k], len) == 0) {
                matched = MULTI_CHAR_IPA[k];
                mlen = len;
                break;
            }
        }
        size_t start = i;
        if (matched) {
            i += mlen;
        } else {
            uint32_t cp = 0;
            i += utf8_decode((const unsigned char*)(clean + i), &cp);
            while (i < n) {
                uint32_t ncp = 0;
                size_t nadv = utf8_decode((const unsigned char*)(clean + i), &ncp);
                if (is_combining_mark(ncp)) {
                    i += nadv;
                } else {
                    break;
                }
            }
        }
        size_t tlen = i - start;
        out->hashes[out->count] = fnv1a_bytes(clean + start, tlen);
        if (store_raw) {
            size_t copy = tlen < 15 ? tlen : 15;
            memcpy(out->raw[out->count], clean + start, copy);
            out->raw[out->count][copy] = '\0';
        }
        out->count++;
    }
}

static bool is_collapsible_cons(uint32_t cp) {
    switch (cp) {
        case 'p': case 'b': case 't': case 'd': case 'k': case 0x0261 /* ɡ */:
        case 'f': case 'v': case 's': case 'z': case 0x0283 /* ʃ */: case 0x0292 /* ʒ */:
        case 'm': case 'n': case 0x0272 /* ɲ */: case 'l': case 'r': case 'j': case 'w':
        case 'C': case 'J':
            return true;
        default:
            return false;
    }
}

static void normalize_allophones(const char* src, char* dst, size_t dst_size) {
    uint32_t cps[256];
    int n = 0;
    const unsigned char* p = (const unsigned char*)src;
    while (*p && n < 250) {
        uint32_t cp = 0;
        size_t adv = utf8_decode(p, &cp);
        p += adv;
        if (cp == ' ' || cp == '.' || cp == 0x02C8 || cp == 0x02CC ||
            cp == 0x02D0 || cp == 0x02B2 || cp == 0x02B0 ||
            cp == 0x032F || cp == 0x0329 || cp == 0x032A || cp == 0x0361 || cp == 0x035C) {
            continue;
        }
        if (cp == 'g') cp = 0x0261;
        /* Rhotics, dark-L & vocalic r equivalence */
        if (cp == 0x0279 || cp == 0x027E || cp == 0x0281 || cp == 0x0280) cp = 'r';
        else if (cp == 0x025A) cp = 0x0259; /* ɚ -> ə */
        else if (cp == 0x025D) cp = 0x0259; /* ɝ -> ɜ -> ə */
        else if (cp == 0x0250) cp = 'a';    /* ɐ -> a */
        else if (cp == 0x026B) cp = 'l';    /* ɫ -> l */
        /* Romance allophones */
        else if (cp == 0x03B2) cp = 'b';    /* β -> b */
        else if (cp == 0x00F0) cp = 'd';    /* ð -> d */
        else if (cp == 0x0263) cp = 0x0261; /* ɣ -> ɡ */
        else if (cp == 0x0271) cp = 'm';    /* ɱ -> m */
        else if (cp == 0x014B) cp = 'n';    /* ŋ -> n */
        else if (cp == 0x028E || cp == 0x029D) cp = 'j'; /* ʎ/ʝ -> j */
        else if (cp == 0x03C7) cp = 'x';    /* χ -> x */
        /* Broad vowel folding */
        else if (cp == 0x025B) cp = 'e';    /* ɛ -> e */
        else if (cp == 0x0254) cp = 'o';    /* ɔ -> o */
        else if (cp == 0x026A) cp = 'i';    /* ɪ -> i */
        else if (cp == 0x028A) cp = 'u';    /* ʊ -> u */
        else if (cp == 0x0251) cp = 'a';    /* ɑ -> a */
        else if (cp == 0x028C || cp == 0x025C) cp = 0x0259; /* ʌ/ɜ -> ə */
        else if (cp == 0x0153) cp = 0x00F8; /* œ -> ø */
        else if (cp == 0x028F) cp = 'y';    /* ʏ -> y */
        /* Turkish palatalized stops */
        else if (cp == 'c') cp = 'k';
        else if (cp == 0x025F) cp = 0x0261; /* ɟ -> ɡ */

        /* Affricate folding tʃ -> C, dʒ -> J */
        if (n > 0 && cps[n - 1] == 't' && cp == 0x0283) {
            cps[n - 1] = 'C';
            continue;
        }
        if (n > 0 && cps[n - 1] == 'd' && cp == 0x0292) {
            cps[n - 1] = 'J';
            continue;
        }
        cps[n++] = cp;
    }

    size_t j = 0;
    for (int i = 0; i < n && j + 5 < dst_size; i++) {
        if (i > 0 && cps[i] == cps[i - 1] && is_collapsible_cons(cps[i])) {
            continue;
        }
        j += utf8_encode(cps[i], dst + j);
    }
    dst[j] = '\0';
}

static int levenshtein_u64(const uint64_t* a, int la, const uint64_t* b, int lb) {
    if (la == lb && memcmp(a, b, (size_t)la * sizeof(uint64_t)) == 0) return 0;
    if (la == 0) return lb;
    if (lb == 0) return la;
    int prev[MAX_TOKENS + 1];
    int curr[MAX_TOKENS + 1];
    for (int j = 0; j <= lb; j++) prev[j] = j;
    for (int i = 1; i <= la; i++) {
        curr[0] = i;
        uint64_t ai = a[i - 1];
        for (int j = 1; j <= lb; j++) {
            int cost = (ai == b[j - 1]) ? 0 : 1;
            int del = prev[j] + 1;
            int ins = curr[j - 1] + 1;
            int sub = prev[j - 1] + cost;
            int m = del < ins ? del : ins;
            curr[j] = m < sub ? m : sub;
        }
        memcpy(prev, curr, (size_t)(lb + 1) * sizeof(int));
    }
    return prev[lb];
}

static bool is_ipa_vowel(uint32_t cp) {
    switch (cp) {
        case 'a': case 'e': case 'i': case 'o': case 'u': case 'y':
        case 0x00E6 /* æ */: case 0x00F8 /* ø */: case 0x0153 /* œ */:
        case 0x0251 /* ɑ */: case 0x0254 /* ɔ */: case 0x025B /* ɛ */:
        case 0x026A /* ɪ */: case 0x028A /* ʊ */: case 0x0259 /* ə */:
        case 0x0250 /* ɐ */: case 0x025C /* ɜ */: case 0x026F /* ɯ */:
        case 0x028C /* ʌ */: case 0x028F /* ʏ */: case 0x025A /* ɚ */: case 0x025D /* ɝ */:
            return true;
        default:
            return false;
    }
}

/* Collect ALL primary stress vowel indices (handles multi-stressed compound references like ˈaːlˈɡlatəm) */
static int extract_primary_stresses(const char* ipa, int* out, int max_out) {
    const unsigned char* p = (const unsigned char*)ipa;
    int v_idx = 0;
    int count = 0;
    bool pending = false;
    while (*p) {
        uint32_t cp = 0;
        p += utf8_decode(p, &cp);
        if (cp == 0x02C8 /* ˈ */) {
            pending = true;
            continue;
        }
        if (is_ipa_vowel(cp)) {
            if (pending && count < max_out) {
                out[count++] = v_idx;
                pending = false;
            }
            v_idx++;
        }
    }
    return count;
}

static bool word_hits_dict(mg2p_handle_t h, const char* word) {
    const mg2p_dict_entry_t* entries = NULL;
    size_t count = 0;
    if (mg2p_get_dictionary(h, &entries, &count) != MG2P_OK || !entries || count == 0) return false;
    /* Lowercase ASCII fast path for lookup */
    char low[128];
    size_t i = 0;
    while (word[i] && i + 1 < sizeof(low)) {
        unsigned char c = (unsigned char)word[i];
        low[i] = (c < 0x80) ? (char)tolower(c) : (char)c;
        i++;
    }
    low[i] = '\0';
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int cmp = strcmp(entries[mid].word, low);
        if (cmp == 0) return true;
        if (cmp < 0) lo = mid + 1;
        else hi = mid;
    }
    return false;
}

typedef struct {
    const char* locale;
    const corpus_row_t* rows;
    size_t start;
    size_t end;

    uint64_t strict_edits;
    uint64_t strict_ref_len;
    uint64_t allo_edits;
    uint64_t allo_ref_len;
    uint64_t rules_edits;
    uint64_t rules_ref_len;
    uint64_t word_exact;
    uint64_t allo_word_exact;
    uint64_t stress_checked;
    uint64_t stress_correct;
    uint64_t dict_hits;
    uint64_t engine_errors;

    str_counter_t confusions;
    str_counter_t suffix_errors;
    mismatch_t mismatches[MAX_MISMATCHES];
    size_t mismatch_count;
} worker_ctx_t;

static void* eval_worker(void* arg) {
    worker_ctx_t* ctx = (worker_ctx_t*)arg;
    counter_init(&ctx->confusions);
    counter_init(&ctx->suffix_errors);

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 256;
    mg2p_handle_t h = NULL;
    if (mg2p_init(ctx->locale, &cfg, &h) != MG2P_OK) {
        return NULL;
    }

    mg2p_options_t opt_full = MG2P_OPTIONS_DEFAULT();
    opt_full.format = MG2P_FORMAT_IPA;
    opt_full.rules_only = false;

    mg2p_options_t opt_rules = MG2P_OPTIONS_DEFAULT();
    opt_rules.format = MG2P_FORMAT_IPA;
    opt_rules.rules_only = true;

    char pred[256];
    char pred_r[256];
    char pred_allo[256];
    char var_buf[4096];
    char v_allo[256];

    tok_seq_t p_tok, pa_tok, r_tok, gt, ga, best_g_tok;

    for (size_t idx = ctx->start; idx < ctx->end; idx++) {
        const corpus_row_t* row = &ctx->rows[idx];
        bool in_dict = word_hits_dict(h, row->word);
        if (in_dict) ctx->dict_hits++;

        mg2p_err_t err = mg2p_phonemize_ex(h, row->word, pred, sizeof(pred), &opt_full);
        if (err != MG2P_OK) {
            ctx->engine_errors++;
            strcpy(pred, "ERR");
            strcpy(pred_r, "ERR");
        } else if (in_dict) {
            mg2p_err_t rerr = mg2p_phonemize_ex(h, row->word, pred_r, sizeof(pred_r), &opt_rules);
            if (rerr != MG2P_OK) strcpy(pred_r, "ERR");
        } else {
            strcpy(pred_r, pred);
        }

        bool same_rules = (strcmp(pred, pred_r) == 0);
        tokenize_ipa(pred, &p_tok, true, true);
        normalize_allophones(pred, pred_allo, sizeof(pred_allo));
        tokenize_ipa(pred_allo, &pa_tok, true, false);
        if (!same_rules) {
            tokenize_ipa(pred_r, &r_tok, true, false);
        }

        /* Split multi-variant gold IPA by '|' */
        snprintf(var_buf, sizeof(var_buf), "%s", row->variants_raw);

        int best_strict = 999999;
        int best_allo = 999999;
        int best_allo_len = 1;
        int best_rules = 999999;
        const char* best_gold = var_buf;
        best_g_tok.count = 0;

        int valid_stresses[MAX_VARIANTS * MAX_STRESS_INDICES];
        int valid_stress_cnt = 0;

        char* saveptr = NULL;
        char* v = strtok_r(var_buf, "|", &saveptr);
        while (v != NULL) {
            tokenize_ipa(v, &gt, true, true);
            int ds = levenshtein_u64(gt.hashes, gt.count, p_tok.hashes, p_tok.count);
            if (ds < best_strict) {
                best_strict = ds;
                best_gold = v;
                best_g_tok = gt;
            }
            if (!same_rules) {
                int dr = levenshtein_u64(gt.hashes, gt.count, r_tok.hashes, r_tok.count);
                if (dr < best_rules) best_rules = dr;
            }
            normalize_allophones(v, v_allo, sizeof(v_allo));
            tokenize_ipa(v_allo, &ga, true, false);
            int da = levenshtein_u64(ga.hashes, ga.count, pa_tok.hashes, pa_tok.count);
            if (da < best_allo) {
                best_allo = da;
                best_allo_len = ga.count > 0 ? ga.count : 1;
            }
            int vst[MAX_STRESS_INDICES];
            int vc = extract_primary_stresses(v, vst, MAX_STRESS_INDICES);
            for (int k = 0; k < vc && valid_stress_cnt < MAX_VARIANTS * MAX_STRESS_INDICES; k++) {
                valid_stresses[valid_stress_cnt++] = vst[k];
            }
            v = strtok_r(NULL, "|", &saveptr);
        }
        if (same_rules) best_rules = best_strict;
        if (best_strict == 999999) best_strict = 0;
        if (best_allo == 999999) best_allo = 0;
        if (best_rules == 999999) best_rules = 0;

        int ref_len = best_g_tok.count > 0 ? best_g_tok.count : 1;
        ctx->strict_edits += (uint64_t)best_strict;
        ctx->strict_ref_len += (uint64_t)ref_len;
        ctx->rules_edits += (uint64_t)best_rules;
        ctx->rules_ref_len += (uint64_t)ref_len;
        ctx->allo_edits += (uint64_t)best_allo;
        ctx->allo_ref_len += (uint64_t)best_allo_len;

        if (best_allo == 0) ctx->allo_word_exact++;

        bool stress_ok = true;
        if (valid_stress_cnt > 0) {
            ctx->stress_checked++;
            int pst[MAX_STRESS_INDICES];
            int pc = extract_primary_stresses(pred, pst, MAX_STRESS_INDICES);
            stress_ok = false;
            for (int a = 0; a < pc && !stress_ok; a++) {
                for (int b = 0; b < valid_stress_cnt; b++) {
                    if (pst[a] == valid_stresses[b]) {
                        stress_ok = true;
                        break;
                    }
                }
            }
            if (stress_ok) ctx->stress_correct++;
        }

        if (best_strict == 0 && stress_ok) {
            ctx->word_exact++;
        } else {
            if (ctx->mismatch_count < MAX_MISMATCHES) {
                mismatch_t* m = &ctx->mismatches[ctx->mismatch_count++];
                snprintf(m->word, sizeof(m->word), "%s", row->word);
                snprintf(m->category, sizeof(m->category), "%s", row->category);
                snprintf(m->gold, sizeof(m->gold), "%.127s", best_gold);
                snprintf(m->predicted, sizeof(m->predicted), "%s", pred);
                snprintf(m->rules_only, sizeof(m->rules_only), "%s", pred_r);
                m->from_dict = in_dict;
                m->strict_edits = best_strict;
                m->allo_edits = best_allo;
                m->stress_match = stress_ok;
            }
            if (best_allo > 0) {
                /* Extract last 4 UTF-8 codepoints of word for suffix clustering */
                const unsigned char* wp = (const unsigned char*)row->word;
                size_t offsets[64];
                int ncp = 0;
                size_t off = 0;
                while (wp[off] && ncp < 64) {
                    offsets[ncp++] = off;
                    uint32_t tmp = 0;
                    off += utf8_decode(wp + off, &tmp);
                }
                if (ncp >= 4) {
                    counter_add(&ctx->suffix_errors, row->word + offsets[ncp - 4], 1);
                }
            }
            if (best_g_tok.count == p_tok.count) {
                for (int k = 0; k < best_g_tok.count; k++) {
                    if (best_g_tok.hashes[k] != p_tok.hashes[k]) {
                        char pair[40];
                        snprintf(pair, sizeof(pair), "%s->%s", best_g_tok.raw[k], p_tok.raw[k]);
                        counter_add(&ctx->confusions, pair, 1);
                    }
                }
            }
        }
    }

    mg2p_deinit(h);
    return NULL;
}

#ifdef _WIN32
static DWORD WINAPI eval_worker_win(LPVOID arg) {
    eval_worker(arg);
    return 0;
}
#endif

static void json_escape(FILE* f, const char* s) {
    fputc('"', f);
    if (s) {
        for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
            unsigned char c = *p;
            if (c == '"') fputs("\\\"", f);
            else if (c == '\\') fputs("\\\\", f);
            else if (c == '\n') fputs("\\n", f);
            else if (c == '\r') fputs("\\r", f);
            else if (c == '\t') fputs("\\t", f);
            else if (c < 0x20) fprintf(f, "\\u%04x", (unsigned int)c);
            else fputc((int)c, f);
        }
    }
    fputc('"', f);
}

static corpus_row_t* load_corpus(const char* path, size_t max_words, size_t* out_count) {
    FILE* f = fopen(path, "r");
    if (!f) return NULL;
    size_t cap = 65536;
    size_t n = 0;
    corpus_row_t* rows = (corpus_row_t*)malloc(cap * sizeof(corpus_row_t));
    char line[8192];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (len == 0 || line[0] == '#') continue;
        char* tab1 = strchr(line, '\t');
        if (!tab1) continue;
        *tab1 = '\0';
        char* ipa = tab1 + 1;
        char* tab2 = strchr(ipa, '\t');
        const char* cat = "open_lexicon";
        if (tab2) {
            *tab2 = '\0';
            cat = tab2 + 1;
        }
        if (line[0] == '\0' || ipa[0] == '\0') continue;
        if (n == cap) {
            cap *= 2;
            rows = (corpus_row_t*)realloc(rows, cap * sizeof(corpus_row_t));
        }
        rows[n].word = strdup(line);
        rows[n].variants_raw = strdup(ipa);
        rows[n].category = strdup(cat);
        n++;
    }
    fclose(f);

    if (max_words > 0 && n > max_words) {
        corpus_row_t* sampled = (corpus_row_t*)malloc(max_words * sizeof(corpus_row_t));
        double step = (double)n / (double)max_words;
        bool* keep = (bool*)calloc(n, sizeof(bool));
        for (size_t i = 0; i < max_words; i++) {
            size_t idx = (size_t)(i * step);
            if (idx >= n) idx = n - 1;
            sampled[i] = rows[idx];
            keep[idx] = true;
        }
        for (size_t i = 0; i < n; i++) {
            if (!keep[i]) {
                free(rows[i].word);
                free(rows[i].variants_raw);
                free(rows[i].category);
            }
        }
        free(keep);
        free(rows);
        rows = sampled;
        n = max_words;
    }
    *out_count = n;
    return rows;
}

static void free_corpus(corpus_row_t* rows, size_t n) {
    for (size_t i = 0; i < n; i++) {
        free(rows[i].word);
        free(rows[i].variants_raw);
        free(rows[i].category);
    }
    free(rows);
}

static double now_sec(void) {
#ifdef _WIN32
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

typedef struct {
    char locale[16];
    char name[64];
    size_t corpus_size;
    uint64_t engine_errors;
    double strict_per;
    double allo_per;
    double allo_per_ci95;
    double rules_per;
    double wer;
    double word_acc;
    double allo_word_acc;
    double stress_acc;
    double rules_cov;
    size_t dict_entries;
    size_t phonemes;
    size_t heap_bytes;
    double throughput_wps;
    counter_entry_t top_conf[12];
    size_t top_conf_n;
    counter_entry_t top_suf[12];
    size_t top_suf_n;
    mismatch_t mismatches[MAX_MISMATCHES];
    size_t mismatch_n;
} locale_result_t;

static bool eval_locale_full(const char* locale, const char* path, size_t max_words, int threads, locale_result_t* res) {
    memset(res, 0, sizeof(*res));
    snprintf(res->locale, sizeof(res->locale), "%s", locale);
    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    snprintf(res->name, sizeof(res->name), "%s", desc ? desc->name : locale);

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 256;
    mg2p_handle_t meta_h = NULL;
    if (mg2p_init(locale, &cfg, &meta_h) == MG2P_OK) {
        const mg2p_dict_entry_t* entries = NULL;
        if (mg2p_get_dictionary(meta_h, &entries, &res->dict_entries) != MG2P_OK && desc) {
            res->dict_entries = desc->dict_count;
        }
        res->heap_bytes = mg2p_get_heap_usage(meta_h);
        res->phonemes = desc ? desc->num_phonemes : 0;
        mg2p_deinit(meta_h);
    }

    size_t n = 0;
    corpus_row_t* rows = load_corpus(path, max_words, &n);
    if (!rows || n == 0) {
        fprintf(stderr, "ERROR: Failed to load corpus %s\n", path);
        return false;
    }
    res->corpus_size = n;

    int nthreads = threads;
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 16) nthreads = 16;
    if ((size_t)nthreads > n) nthreads = (int)n;

    worker_ctx_t ctxs[16];
#ifdef _WIN32
    HANDLE tids[16];
#else
    pthread_t tids[16];
#endif
    memset(ctxs, 0, sizeof(ctxs));

    double t0 = now_sec();
    size_t chunk = (n + (size_t)nthreads - 1) / (size_t)nthreads;
    for (int t = 0; t < nthreads; t++) {
        ctxs[t].locale = locale;
        ctxs[t].rows = rows;
        ctxs[t].start = (size_t)t * chunk;
        ctxs[t].end = ctxs[t].start + chunk;
        if (ctxs[t].end > n) ctxs[t].end = n;
        if (ctxs[t].start > n) ctxs[t].start = n;
#ifdef _WIN32
        tids[t] = CreateThread(NULL, 0, eval_worker_win, &ctxs[t], 0, NULL);
#else
        pthread_create(&tids[t], NULL, eval_worker, &ctxs[t]);
#endif
    }
#ifdef _WIN32
    for (int t = 0; t < nthreads; t++) {
        if (tids[t]) {
            WaitForSingleObject(tids[t], INFINITE);
            CloseHandle(tids[t]);
        }
    }
#else
    for (int t = 0; t < nthreads; t++) {
        pthread_join(tids[t], NULL);
    }
#endif
    double dt = now_sec() - t0;
    if (dt < 1e-6) dt = 1e-6;

    uint64_t strict_edits = 0, strict_ref = 0;
    uint64_t allo_edits = 0, allo_ref = 0;
    uint64_t rules_edits = 0, rules_ref = 0;
    uint64_t word_exact = 0, allo_word_exact = 0;
    uint64_t stress_checked = 0, stress_correct = 0;
    uint64_t dict_hits = 0, engine_errors = 0;

    str_counter_t merged_conf, merged_suf;
    counter_init(&merged_conf);
    counter_init(&merged_suf);

    for (int t = 0; t < nthreads; t++) {
        strict_edits += ctxs[t].strict_edits;
        strict_ref += ctxs[t].strict_ref_len;
        allo_edits += ctxs[t].allo_edits;
        allo_ref += ctxs[t].allo_ref_len;
        rules_edits += ctxs[t].rules_edits;
        rules_ref += ctxs[t].rules_ref_len;
        word_exact += ctxs[t].word_exact;
        allo_word_exact += ctxs[t].allo_word_exact;
        stress_checked += ctxs[t].stress_checked;
        stress_correct += ctxs[t].stress_correct;
        dict_hits += ctxs[t].dict_hits;
        engine_errors += ctxs[t].engine_errors;

        counter_merge(&merged_conf, &ctxs[t].confusions);
        counter_merge(&merged_suf, &ctxs[t].suffix_errors);
        for (size_t m = 0; m < ctxs[t].mismatch_count && res->mismatch_n < MAX_MISMATCHES; m++) {
            res->mismatches[res->mismatch_n++] = ctxs[t].mismatches[m];
        }
        counter_free(&ctxs[t].confusions);
        counter_free(&ctxs[t].suffix_errors);
    }

    res->engine_errors = engine_errors;
    res->strict_per = round(10000.0 * (double)strict_edits / (double)(strict_ref ? strict_ref : 1)) / 100.0;
    res->allo_per = round(10000.0 * (double)allo_edits / (double)(allo_ref ? allo_ref : 1)) / 100.0;
    double p = (double)allo_edits / (double)(allo_ref ? allo_ref : 1);
    double z = 1.96;
    double nref = (double)(allo_ref ? allo_ref : 1);
    double ci = z * sqrt((p * (1.0 - p)) / nref + (z * z) / (4.0 * nref * nref)) / (1.0 + (z * z) / nref);
    res->allo_per_ci95 = round(10000.0 * ci) / 100.0;

    res->rules_per = round(10000.0 * (double)rules_edits / (double)(rules_ref ? rules_ref : 1)) / 100.0;
    res->word_acc = round(10000.0 * (double)word_exact / (double)n) / 100.0;
    res->allo_word_acc = round(10000.0 * (double)allo_word_exact / (double)n) / 100.0;
    res->wer = round(100.0 * (100.0 - res->word_acc)) / 100.0;
    res->stress_acc = stress_checked > 0
        ? round(10000.0 * (double)stress_correct / (double)stress_checked) / 100.0
        : 100.0;
    res->rules_cov = round(10000.0 * (double)(n - dict_hits) / (double)n) / 100.0;
    res->throughput_wps = round(10.0 * ((double)n / dt)) / 10.0;

    res->top_conf_n = counter_top(&merged_conf, res->top_conf, 10);
    res->top_suf_n = counter_top(&merged_suf, res->top_suf, 10);

    counter_free(&merged_conf);
    counter_free(&merged_suf);
    free_corpus(rows, n);
    return true;
}

static void write_json_report(FILE* out, const char* tier, const locale_result_t* results, size_t count) {
    time_t now = time(NULL);
    struct tm gmt;
#ifdef _WIN32
    gmtime_s(&gmt, &now);
#else
    gmtime_r(&now, &gmt);
#endif
    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%SZ", &gmt);

    size_t total_words = 0;
    size_t total_dict = 0;
    double sum_strict = 0, sum_allo = 0, sum_stress = 0, sum_rcov = 0;
    for (size_t i = 0; i < count; i++) {
        total_words += results[i].corpus_size;
        total_dict += results[i].dict_entries;
        sum_strict += results[i].strict_per;
        sum_allo += results[i].allo_per;
        sum_stress += results[i].stress_acc;
        sum_rcov += results[i].rules_cov;
    }
    double denom = count > 0 ? (double)count : 1.0;

    fputs("{\n", out);
    fprintf(out, "  \"generated_at\": \"%s\",\n", ts);
    fprintf(out, "  \"corpus_tier\": \"%s\",\n", tier);
    fputs("  \"engine_version\": \"2.0.0-c99\",\n", out);
    fputs("  \"summary\": {\n", out);
    fprintf(out, "    \"locales_evaluated\": %zu,\n", count);
    fprintf(out, "    \"total_words\": %zu,\n", total_words);
    fprintf(out, "    \"avg_strict_per_pct\": %.2f,\n", sum_strict / denom);
    fprintf(out, "    \"avg_allophone_per_pct\": %.2f,\n", sum_allo / denom);
    fprintf(out, "    \"avg_stress_acc_pct\": %.2f,\n", sum_stress / denom);
    fprintf(out, "    \"avg_rules_coverage_pct\": %.2f,\n", sum_rcov / denom);
    fprintf(out, "    \"total_dict_entries\": %zu\n", total_dict);
    fputs("  },\n", out);
    fputs("  \"locales\": [\n", out);

    for (size_t i = 0; i < count; i++) {
        const locale_result_t* r = &results[i];
        fputs("    {\n", out);
        fputs("      \"locale\": ", out); json_escape(out, r->locale); fputs(",\n", out);
        fputs("      \"language_name\": ", out); json_escape(out, r->name); fputs(",\n", out);
        fprintf(out, "      \"corpus_size\": %zu,\n", r->corpus_size);
        fputs("      \"duplicates_removed\": 0,\n", out);
        fprintf(out, "      \"engine_errors\": %llu,\n", (unsigned long long)r->engine_errors);
        fprintf(out, "      \"strict_per_pct\": %.2f,\n", r->strict_per);
        fprintf(out, "      \"allophone_per_pct\": %.2f,\n", r->allo_per);
        fprintf(out, "      \"allophone_per_ci95_pct\": %.2f,\n", r->allo_per_ci95);
        fprintf(out, "      \"rules_only_per_pct\": %.2f,\n", r->rules_per);
        fprintf(out, "      \"wer_pct\": %.2f,\n", r->wer);
        fprintf(out, "      \"word_acc_pct\": %.2f,\n", r->word_acc);
        fprintf(out, "      \"allophone_word_acc_pct\": %.2f,\n", r->allo_word_acc);
        fprintf(out, "      \"stress_acc_pct\": %.2f,\n", r->stress_acc);
        fprintf(out, "      \"rules_coverage_pct\": %.2f,\n", r->rules_cov);
        fprintf(out, "      \"dict_entries\": %zu,\n", r->dict_entries);
        fprintf(out, "      \"phoneme_count\": %zu,\n", r->phonemes);
        fprintf(out, "      \"heap_bytes\": %zu,\n", r->heap_bytes);
        fprintf(out, "      \"throughput_wps\": %.1f,\n", r->throughput_wps);

        fputs("      \"top_confusions\": [", out);
        for (size_t k = 0; k < r->top_conf_n; k++) {
            if (k > 0) fputs(", ", out);
            fputs("{\"pair\": ", out); json_escape(out, r->top_conf[k].key);
            fprintf(out, ", \"count\": %llu}", (unsigned long long)r->top_conf[k].count);
        }
        fputs("],\n", out);

        fputs("      \"top_error_suffixes\": [", out);
        for (size_t k = 0; k < r->top_suf_n; k++) {
            if (k > 0) fputs(", ", out);
            fputs("{\"suffix\": ", out); json_escape(out, r->top_suf[k].key);
            fprintf(out, ", \"count\": %llu}", (unsigned long long)r->top_suf[k].count);
        }
        fputs("],\n", out);

        fputs("      \"mismatches\": [\n", out);
        for (size_t m = 0; m < r->mismatch_n; m++) {
            const mismatch_t* mm = &r->mismatches[m];
            fputs("        {\"word\": ", out); json_escape(out, mm->word);
            fputs(", \"category\": ", out); json_escape(out, mm->category);
            fputs(", \"gold\": ", out); json_escape(out, mm->gold);
            fputs(", \"predicted\": ", out); json_escape(out, mm->predicted);
            fputs(", \"rules_only\": ", out); json_escape(out, mm->rules_only);
            fprintf(out, ", \"source\": \"%s\", \"strict_edits\": %d, \"allophone_edits\": %d, \"stress_match\": %s}%s\n",
                    mm->from_dict ? "dictionary" : "rules",
                    mm->strict_edits, mm->allo_edits,
                    mm->stress_match ? "true" : "false",
                    (m + 1 < r->mismatch_n) ? "," : "");
        }
        fputs("      ]\n", out);
        fprintf(out, "    }%s\n", (i + 1 < count) ? "," : "");
    }

    fputs("  ]\n}\n", out);
}

int main(int argc, char** argv) {
    bool open_tier = false;
    bool all_locales = false;
    const char* single_lang = NULL;
    const char* json_path = NULL;
    size_t max_words = 0;
    int threads = 4;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--open") == 0) open_tier = true;
        else if (strcmp(argv[i], "--all") == 0) all_locales = true;
        else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) single_lang = argv[++i];
        else if (strcmp(argv[i], "--max-words") == 0 && i + 1 < argc) max_words = (size_t)strtoull(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) threads = atoi(argv[++i]);
        else if (strcmp(argv[i], "--json") == 0 && i + 1 < argc) json_path = argv[++i];
    }

    static const char* const ALL_LOCS[] = {"de-DE", "en-US", "es-ES", "fr-FR", "it-IT", "pt-BR", "tr-TR"};
    const char* targets[7];
    size_t n_targets = 0;
    if (single_lang && !all_locales) {
        targets[n_targets++] = single_lang;
    } else {
        for (size_t i = 0; i < 7; i++) targets[n_targets++] = ALL_LOCS[i];
    }

    const char* dir = open_tier ? "benchmarks/open_corpora" : "benchmarks/gold_corpora";
    locale_result_t results[7];
    size_t done = 0;

    for (size_t i = 0; i < n_targets; i++) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s.tsv", dir, targets[i]);
        if (eval_locale_full(targets[i], path, max_words, threads, &results[done])) {
            done++;
        }
    }

    if (done == 0) return 2;

    if (json_path && strcmp(json_path, "-") == 0) {
        write_json_report(stdout, open_tier ? "open_lexicon" : "curated_gold", results, done);
    } else {
        if (json_path) {
            FILE* jf = fopen(json_path, "w");
            if (!jf) {
                fprintf(stderr, "ERROR: Cannot open %s for writing\n", json_path);
                return 2;
            }
            write_json_report(jf, open_tier ? "open_lexicon" : "curated_gold", results, done);
            fclose(jf);
        }
        printf("%-8s %9s %10s %10s %10s %8s %9s %6s %5s %10s\n",
               "Locale", "Words", "Strict PER", "Allo PER", "Rules PER", "Stress", "Rules Cov", "Dict", "Errs", "Words/s");
        printf("-----------------------------------------------------------------------------------------------\n");
        size_t tot_w = 0, tot_d = 0;
        uint64_t tot_e = 0;
        double s_st = 0, s_al = 0, s_sr = 0, s_rc = 0;
        for (size_t i = 0; i < done; i++) {
            const locale_result_t* r = &results[i];
            printf("%-8s %9zu %9.2f%% %9.2f%% %9.2f%% %7.2f%% %8.1f%% %6zu %5llu %10.0f\n",
                   r->locale, r->corpus_size, r->strict_per, r->allo_per, r->rules_per,
                   r->stress_acc, r->rules_cov, r->dict_entries,
                   (unsigned long long)r->engine_errors, r->throughput_wps);
            tot_w += r->corpus_size;
            tot_d += r->dict_entries;
            tot_e += r->engine_errors;
            s_st += r->strict_per;
            s_al += r->allo_per;
            s_sr += r->stress_acc;
            s_rc += r->rules_cov;
        }
        printf("-----------------------------------------------------------------------------------------------\n");
        printf("%-8s %9zu %9.2f%% %9.2f%% %10s %7.2f%% %8.1f%% %6zu %5llu\n",
               "MEAN", tot_w, s_st / (double)done, s_al / (double)done, "",
               s_sr / (double)done, s_rc / (double)done, tot_d, (unsigned long long)tot_e);
    }
    return 0;
}
