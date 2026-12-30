/**
 * @file es_ES_normalize.c
 * @brief Castilian Spanish (es-ES) Text Normalization Pack
 */

#include "mg2p_normalize.h"
#include "mg2p_internal.h"
#include <string.h>
#include <stdio.h>

static const mg2p_abbrev_entry_t SPANISH_ABBREVS[] = {
    {"Srta.", "señorita", false},
    {"Sra.", "señora", false},
    {"Sr.", "señor", false},
    {"Dra.", "doctora", false},
    {"Dr.", "doctor", false},
    {"Prof.", "profesor", false},
    {"Uds.", "ustedes", false},
    {"Ud.", "usted", false},
    {"etc.", "etcétera", false},
    {"p. ej.", "por ejemplo", false},
    {"km/h", "kilómetros por hora", false},
    {"n.º", "número", false},
    {"TB", "terabytes", true},
    {"GB", "gigabytes", true},
    {"MB", "megabytes", true},
    {"KB", "kilobytes", true},
    {"kB", "kilobytes", true},
    {"GHz", "gigahercios", true},
    {"MHz", "megahercios", true},
    {"kHz", "kilohercios", true},
    {"Hz", "hercios", true},
    {"ms", "milisegundos", true},
    {"dB", "decibelios", true},
    {"km", "kilómetros", true},
    {"cm", "centímetros", true},
    {"mm", "milímetros", true},
    {"kg", "kilogramos", true},
};

static const char* const ES_UNITS[] = {
    "", "uno", "dos", "tres", "cuatro", "cinco", "seis", "siete", "ocho", "nueve",
    "diez", "once", "doce", "trece", "catorce", "quince",
    "dieciséis", "diecisiete", "dieciocho", "diecinueve",
    "veinte", "veintiuno", "veintidós", "veintitrés", "veinticuatro",
    "veinticinco", "veintiséis", "veintisiete", "veintiocho", "veintinueve"
};

static const char* const ES_TENS[] = {
    "", "", "", "treinta", "cuarenta", "cincuenta",
    "sesenta", "setenta", "ochenta", "noventa"
};

static const char* const ES_HUNDREDS[] = {
    "", "ciento", "doscientos", "trescientos", "cuatrocientos",
    "quinientos", "seiscientos", "setecientos", "ochocientos", "novecientos"
};

static mg2p_err_t sub_1000_to_spanish(int n, char *out, size_t out_size) {
    if (n <= 0 || n >= 1000) return MG2P_OK;
    if (n == 100) {
        return (strlcat(out, "cien", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    int h = n / 100;
    int rem = n % 100;
    if (h > 0) {
        if (strlcat(out, ES_HUNDREDS[h], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) {
        if (rem < 30) {
            if (strlcat(out, ES_UNITS[rem], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else {
            int t = rem / 10;
            int u = rem % 10;
            if (strlcat(out, ES_TENS[t], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            if (u > 0) {
                if (strlcat(out, " y ", out_size) >= out_size ||
                    strlcat(out, ES_UNITS[u], out_size) >= out_size) {
                    return MG2P_ERR_BUFFER_TOO_SMALL;
                }
            }
        }
    }
    return MG2P_OK;
}

static mg2p_err_t mg2p_number_to_spanish_words(int64_t number, char *output, size_t out_size) {
    if (!output || out_size == 0) return MG2P_ERR_INVALID_ARG;
    output[0] = '\0';

    if (number == 0) {
        strlcpy(output, "cero", out_size);
        return MG2P_OK;
    }
    if (number < 0) {
        if (strlcat(output, "menos ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        number = -number;
    }
    if (number > 999999) return MG2P_ERR_NOT_SUPPORTED;

    int thousand = (int)(number / 1000);
    int rem = (int)(number % 1000);
    if (thousand > 0) {
        if (thousand == 1) {
            if (strlcat(output, "mil", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else {
            mg2p_err_t err = sub_1000_to_spanish(thousand, output, out_size);
            if (err != MG2P_OK) return err;
            if (strlcat(output, " mil", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (rem > 0 && strlcat(output, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) {
        return sub_1000_to_spanish(rem, output, out_size);
    }
    return MG2P_OK;
}

static mg2p_err_t es_ES_expand_symbol(const char *sym, char *output, size_t out_size, size_t *bytes_consumed) {
    if (!sym || !output || !bytes_consumed || out_size == 0) return MG2P_ERR_INVALID_ARG;

    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *bytes_consumed = 3;
        return (strlcpy(output, "euros", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '$') {
        *bytes_consumed = 1;
        return (strlcpy(output, "dólares", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '%') {
        *bytes_consumed = 1;
        return (strlcpy(output, "por ciento", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return MG2P_ERR_NOT_FOUND;
}

const mg2p_normalize_ops_t MG2P_NORMALIZE_ES_ES = {
    .locale = "es-ES",
    .abbrevs = SPANISH_ABBREVS,
    .num_abbrevs = sizeof(SPANISH_ABBREVS) / sizeof(SPANISH_ABBREVS[0]),
    .number_to_words = mg2p_number_to_spanish_words,
    .expand_symbol = es_ES_expand_symbol,
};
