#include <stdio.h>
#include <string.h>

#include "mg2p.h"
#include "mg2p_internal.h"

static int test_binary_dictionary_case_lookup(void) {
#ifndef CONFIG_MG2P_DICT_HUFFMAN_TRIE
    mg2p_dict_entry_t entries[] = {
        {"ELSTER", "AllCaps", 0},
        {"Elster", "TitleCase", 0},
        {"Foo", "UpperASCII", 0},
        {"foo", "lowerASCII", 0},
        {"Stra\xC3\x9F" "e", "UpperSharpS", 0},
        {"stra\xC3\x9F" "e", "lowerSharpS", 0},
        {"\xC3\x84rger", "UpperUmlaut", 0},
        {"\xC3\xA4rger", "lowerUmlaut", 0},
    };
    mg2p_dictionary_t dictionary = {
        .entries = entries,
        .count = sizeof(entries) / sizeof(entries[0]),
    };
    char output[32];

    if (mg2p_dictionary_lookup(&dictionary, "Foo", output,
                                 sizeof(output), NULL) != MG2P_OK ||
        strcmp(output, "UpperASCII") != 0) {
        fprintf(stderr, "Exact capitalization was not preferred\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "elster", output,
                                 sizeof(output), NULL) != MG2P_ERR_NOT_FOUND) {
        fprintf(stderr, "Ambiguous casing was silently selected as lowercase\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "FOO", output,
                                 sizeof(output), NULL) != MG2P_OK ||
        strcmp(output, "lowerASCII") != 0) {
        fprintf(stderr, "ASCII lowercase fallback failed\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary,
                                 "\x53\x54\x52\x41\xE1\xBA\x9E" "E",
                                 output, sizeof(output), NULL) != MG2P_OK ||
        strcmp(output, "lowerSharpS") != 0) {
        fprintf(stderr, "Capital sharp S lowercase fallback failed\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "\xC3\x84rger", output,
                                 sizeof(output), NULL) != MG2P_OK ||
        strcmp(output, "UpperUmlaut") != 0) {
        fprintf(stderr, "Exact umlaut capitalization was not preferred\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "\xC3\x84RGER", output,
                                 sizeof(output), NULL) != MG2P_OK ||
        strcmp(output, "lowerUmlaut") != 0) {
        fprintf(stderr, "UTF-8 lowercase fallback failed\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "Foo", output, 2, NULL) !=
        MG2P_ERR_BUFFER_TOO_SMALL) {
        fprintf(stderr, "Dictionary lookup did not report a short output buffer\n");
        return 1;
    }
#else
    mg2p_dictionary_t dictionary = {
        .use_compressed = true,
    };
    char output[2];
    if (mg2p_dictionary_lookup(&dictionary, "stricken", output,
                                 sizeof(output), NULL) !=
        MG2P_ERR_BUFFER_TOO_SMALL) {
        fprintf(stderr, "Compressed lookup did not report a short output buffer\n");
        return 1;
    }
    if (mg2p_dictionary_lookup(&dictionary, "stricken", output, 0, NULL) !=
        MG2P_ERR_INVALID_ARG) {
        fprintf(stderr, "Compressed lookup accepted a zero-sized output buffer\n");
        return 1;
    }
#endif
    return 0;
}

int main(void) {
    if (strcmp(mg2p_err_str(MG2P_ERR_INVALID_SIZE), "Invalid size") != 0 ||
        strcmp(mg2p_err_str(MG2P_ERR_NOT_SUPPORTED),
               "Operation not supported") != 0) {
        fprintf(stderr, "Public error descriptions are incomplete\n");
        return 1;
    }

    if (test_binary_dictionary_case_lookup() != 0) {
        return 1;
    }

    mg2p_handle_t handle = NULL;
    mg2p_config_t config = MG2P_CONFIG_DEFAULT();
    config.use_psram = false;

    mg2p_err_t err = mg2p_init("de-DE", &config, &handle);
    if (err != MG2P_OK) {
        fprintf(stderr, "mg2p_init failed: %s\n", mg2p_err_str(err));
        return 1;
    }

    char lowercase[128];
    char capitalized[128];
    char uppercase[128];
    const struct {
        const char* input;
        char* output;
    } cases[] = {
        {"stricken", lowercase},
        {"Stricken", capitalized},
        {"STRICKEN", uppercase},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        err = mg2p_phonemize(handle, cases[i].input, cases[i].output,
                               128, false);
        if (err != MG2P_OK) {
            fprintf(stderr, "mg2p_phonemize failed for '%s': %s\n",
                    cases[i].input, mg2p_err_str(err));
            mg2p_deinit(handle);
            return 1;
        }
    }

    mg2p_deinit(handle);

    if (strcmp(lowercase, capitalized) == 0) {
        fprintf(stderr, "Case-sensitive dictionary entries were conflated: %s\n",
                lowercase);
        return 1;
    }
    if (strcmp(lowercase, uppercase) != 0) {
        fprintf(stderr, "Uppercase fallback did not use lowercase entry: "
                "'%s' vs '%s'\n", lowercase, uppercase);
        return 1;
    }

    return 0;
}
