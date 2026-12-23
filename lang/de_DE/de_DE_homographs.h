/**
 * @file de_DE_homographs.h
 * @brief Pre-compiled German heterophonic homograph default lookup table for de-DE locale
 */
#ifndef MG2P_DE_DE_HOMOGRAPHS_H
#define MG2P_DE_DE_HOMOGRAPHS_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* word;
    const char* default_ipa;
    const char* alt_ipa;
    uint8_t default_variant; // 1 or 2
    uint8_t default_pos_id;  // 1: SEP, 2: INSEP, 3: ADJ, 4: NOUN
} mg2p_homograph_entry_t;

static const mg2p_homograph_entry_t MG2P_HOMOGRAPH_TABLE[33] = {
    {"August", "aʊˈɡʊst", "ˈaʊɡʊst", 1, 4},
    {"august", "aʊˈɡʊst", "ˈaʊɡʊst", 1, 4},
    {"durchbrechen", "dʊʁçˈbʁɛçən", "ˈdʊʁçˌbʁɛçən", 2, 1},
    {"durchfahren", "ˈdʊʁçˌfaːʁən", "dʊʁçˈfaːʁən", 1, 1},
    {"durchlaufen", "dʊʁçˈlaʊfən", "ˈdʊʁçˌlaʊfən", 2, 1},
    {"durchschauen", "dʊʁçˈʃaʊən", "ˈdʊʁçˌʃaʊən", 2, 1},
    {"durchsetzen", "ˈdʊʁçˌzɛtsən", "dʊʁçˈzɛtsən", 1, 1},
    {"hintergehen", "hɪntɐˈɡeːən", "ˈhɪntɐˌɡeːən", 1, 2},
    {"hinterlegen", "hɪntɐˈleːɡən", "ˈhɪntɐˌleːɡən", 1, 2},
    {"modern", "moˈdɛʁn", "ˈmoːdɐn", 1, 3},
    {"Montage", "ˈmoːntaːɡə", "mɔnˈtaːʒə", 1, 4},
    {"montage", "ˈmoːntaːɡə", "mɔnˈtaːʒə", 1, 4},
    {"umfahren", "ˈʊmˌfaːʁən", "ʊmˈfaːʁən", 1, 1},
    {"umgehen", "ˈʊmˌɡeːən", "ʊmˈɡeːən", 1, 1},
    {"umschreiben", "ʊmˈʃʁaɪbən", "ˈʊmˌʃʁaɪbən", 2, 1},
    {"umstellen", "ˈʊmˌʃtɛlən", "ʊmˈʃtɛlən", 1, 1},
    {"umwerfen", "ˈʊmˌvɛʁfən", "ʊmˈvɛʁfən", 1, 1},
    {"umziehen", "ˈʊmˌtsiːən", "ʊmˈtsiːən", 1, 1},
    {"unterbrechen", "ʊntɐˈbʁɛçən", "ˈʊntɐˌbʁɛçən", 1, 2},
    {"untergraben", "ʊntɐˈɡʁaːbən", "ˈʊntɐˌɡʁaːbən", 1, 2},
    {"unterhalten", "ʊntɐˈhaltən", "ˈʊntɐˌhaltən", 1, 2},
    {"unterlaufen", "ʊntɐˈlaʊfən", "ˈʊntɐˌlaʊfən", 1, 2},
    {"unterlegen", "ʊntɐˈleːɡən", "ˈʊntɐˌleːɡən", 1, 2},
    {"unterschlagen", "ʊntɐˈʃlaːɡən", "ˈʊntɐˌʃlaːɡən", 1, 2},
    {"unterstellen", "ʊntɐˈʃtɛlən", "ˈʊntɐˌʃtɛlən", 2, 1},
    {"wiederholen", "viːdɐˈhoːlən", "ˈviːdɐˌhoːlən", 1, 2},
    {"überfahren", "yːbɐˈfaːʁən", "ˈyːbɐˌfaːʁən", 2, 1},
    {"überholen", "yːbɐˈhoːlən", "ˈyːbɐˌhoːlən", 1, 2},
    {"überlegen", "yːbɐˈleːɡən", "ˈyːbɐˌleːɡən", 1, 2},
    {"übernehmen", "yːbɐˈneːmən", "ˈyːbɐˌneːmən", 1, 2},
    {"übersetzen", "yːbɐˈzɛtsən", "ˈyːbɐˌzɛtsən", 2, 1},
    {"übertreten", "yːbɐˈtʁeːtən", "ˈyːbɐˌtʁeːtən", 1, 2},
    {"überziehen", "ˈyːbɐˌtsiːən", "yːbɐˈtsiːən", 1, 1},
};

#define MG2P_HOMOGRAPH_COUNT 33

#include <string.h>

/**
 * @brief Lookup default IPA for a heterophonic homograph (binary search in Flash)
 */
static inline const char* mg2p_get_homograph_default(const char* word) {
    if (!word) return NULL;
    int low = 0;
    int high = MG2P_HOMOGRAPH_COUNT - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        int cmp = strcmp(word, MG2P_HOMOGRAPH_TABLE[mid].word);
        if (cmp == 0) {
            return MG2P_HOMOGRAPH_TABLE[mid].default_ipa;
        } else if (cmp < 0) {
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }
    return NULL;
}

#ifdef __cplusplus
}
#endif

#endif // MG2P_DE_DE_HOMOGRAPHS_H
