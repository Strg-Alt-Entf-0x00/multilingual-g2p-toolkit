/**
 * @file de_DE_normalize.c
 * @brief Standard German (de-DE) Text Normalization Pack
 *
 * Contains German abbreviation expansion rules, cardinal number-to-words
 * converters (0..999,999), and German currency/symbol mappings.
 */

#include "mg2p_normalize.h"
#include "mg2p_internal.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdbool.h>

/* ========================================================================
 * German Abbreviation Tables
 * ======================================================================== */

static const mg2p_abbrev_entry_t GERMAN_ABBREVS[] = {
    {"i. d. R.", "in der Regel", false},
    {"i.d.R.", "in der Regel", false},
    {"z. B.", "zum Beispiel", false},
    {"z.B.", "zum Beispiel", false},
    {"z. T.", "zum Teil", false},
    {"z.T.", "zum Teil", false},
    {"d. h.", "das heißt", false},
    {"d.h.", "das heißt", false},
    {"u. a.", "unter anderem", false},
    {"u.a.", "unter anderem", false},
    {"u. U.", "unter Umständen", false},
    {"u.U.", "unter Umständen", false},
    {"v. a.", "vor allem", false},
    {"v.a.", "vor allem", false},
    {"o. Ä.", "oder Ähnliches", false},
    {"o.Ä.", "oder Ähnliches", false},
    {"u.s.w.", "und so weiter", false},
    {"usw.", "und so weiter", false},
    {"etc.", "et cetera", false},
    {"bzw.", "beziehungsweise", false},
    {"ggf.", "gegebenenfalls", false},
    {"sog.", "sogenannte", false},
    {"bspw.", "beispielsweise", false},
    {"Dr.", "Doktor", false},
    {"Prof.", "Professor", false},
    {"Nr.", "Nummer", false},
    {"ca.", "circa", false},
    {"inkl.", "inklusive", false},
    {"exkl.", "exklusive", false},
    {"evtl.", "eventuell", false},
    {"vgl.", "vergleiche", false},
    {"Hr.", "Herr", false},
    {"Fr.", "Frau", false},
    {"Mio.", "Millionen", false},
    {"Mrd.", "Milliarden", false},
    {"Std.", "Stunden", false},
    {"Min.", "Minuten", false},
    {"Sek.", "Sekunden", false},
    {"MBit/s", "Megabit pro Sekunde", false},
    {"GBit/s", "Gigabit pro Sekunde", false},
    {"kBit/s", "Kilobit pro Sekunde", false},
    {"MB/s", "Megabyte pro Sekunde", true},
    {"GB/s", "Gigabyte pro Sekunde", true},
    {"KB/s", "Kilobyte pro Sekunde", true},
    {"kB/s", "Kilobyte pro Sekunde", true},
    {"km/h", "Kilometer pro Stunde", false},
    {"dBFS", "Dezibel", true},
    {"GiB", "Gibibyte", true},
    {"MiB", "Mebibyte", true},
    {"KiB", "Kibibyte", true},
    {"TB", "Terabyte", true},
    {"GB", "Gigabyte", true},
    {"MB", "Megabyte", true},
    {"KB", "Kilobyte", true},
    {"kB", "Kilobyte", true},
    {"GHz", "Gigahertz", true},
    {"MHz", "Megahertz", true},
    {"kHz", "Kilohertz", true},
    {"Hz", "Hertz", true},
    {"kWh", "Kilowattstunden", true},
    {"kW", "Kilowatt", true},
    {"mV", "Millivolt", true},
    {"mA", "Milliampere", true},
    {"µs", "Mikrosekunden", true},
    {"ms", "Millisekunden", true},
    {"ns", "Nanosekunden", true},
    {"dB", "Dezibel", true},
    {"km", "Kilometer", true},
    {"cm", "Zentimeter", true},
    {"mm", "Millimeter", true},
    {"kg", "Kilogramm", true},
    {"mg", "Milligramm", true},
    {"ml", "Milliliter", true},
    {"08/15", "nullachtfünfzehn", false},
    {"100pro", "hundertprozentig", false},
    {"2G", "zwei g", false},
    {"3G", "drei g", false},
    {"4G", "vier g", false},
    {"5G", "fünf g", false},
};

/* ========================================================================
 * German Cardinal Number Converter (0 to 999,999)
 * ======================================================================== */

static const char* const UNITS[] = {
    "", "ein", "zwei", "drei", "vier", "fünf", "sechs", "sieben", "acht", "neun"
};

static const char* const TEENS[] = {
    "zehn", "elf", "zwölf", "dreizehn", "vierzehn", "fünfzehn",
    "sechzehn", "siebzehn", "achtzehn", "neunzehn"
};

static const char* const TENS[] = {
    "", "", "zwanzig", "dreißig", "vierzig", "fünfzig",
    "sechzig", "siebzig", "achtzig", "neunzig"
};

static mg2p_err_t sub_100_to_german(int n, char *out, size_t out_size, bool is_terminal) {
    if (n < 0 || n >= 100) return MG2P_ERR_INVALID_ARG;
    if (n == 0) return MG2P_OK;

    if (n == 1) {
        return (strlcat(out, is_terminal ? "eins" : "ein", out_size) < out_size) ?
               MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (n < 10) {
        return (strlcat(out, UNITS[n], out_size) < out_size) ?
               MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (n < 20) {
        return (strlcat(out, TEENS[n - 10], out_size) < out_size) ?
               MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }

    int unit = n % 10;
    int ten = n / 10;

    if (unit == 0) {
        return (strlcat(out, TENS[ten], out_size) < out_size) ?
               MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }

    char buf[64];
    snprintf(buf, sizeof(buf), "%sund%s", UNITS[unit], TENS[ten]);
    return (strlcat(out, buf, out_size) < out_size) ?
           MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
}

static mg2p_err_t sub_1000_to_german(int n, char *out, size_t out_size, bool is_terminal) {
    if (n < 0 || n >= 1000) return MG2P_ERR_INVALID_ARG;
    if (n == 0) return MG2P_OK;

    int hundred = n / 100;
    int rem = n % 100;

    if (hundred > 0) {
        const char *h_unit = (hundred == 1) ? "ein" : UNITS[hundred];
        if (strlcat(out, h_unit, out_size) >= out_size ||
            strlcat(out, "hundert", out_size) >= out_size) {
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }
    }

    if (rem > 0) {
        return sub_100_to_german(rem, out, out_size, is_terminal);
    }
    return MG2P_OK;
}

mg2p_err_t mg2p_number_to_german_words(int64_t number, char *output, size_t out_size) {
    if (!output || out_size == 0) return MG2P_ERR_INVALID_ARG;
    output[0] = '\0';

    if (number == 0) {
        strlcpy(output, "null", out_size);
        return MG2P_OK;
    }

    if (number < 0) {
        if (strlcat(output, "minus ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        number = -number;
    }

    if (number > 999999) {
        return MG2P_ERR_NOT_SUPPORTED;
    }

    int thousand = (int)(number / 1000);
    int rem = (int)(number % 1000);

    if (thousand > 0) {
        const char *th_prefix = (thousand == 1) ? "ein" : "";
        if (thousand == 1) {
            if (strlcat(output, th_prefix, out_size) >= out_size ||
                strlcat(output, "tausend", out_size) >= out_size) {
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
        } else {
            mg2p_err_t err = sub_1000_to_german(thousand, output, out_size, false);
            if (err != MG2P_OK) return err;
            if (strlcat(output, "tausend", out_size) >= out_size) {
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
        }
    }

    if (rem > 0) {
        return sub_1000_to_german(rem, output, out_size, true);
    }

    return MG2P_OK;
}

/* ========================================================================
 * German Symbol Expansion (€, §, %)
 * ======================================================================== */

static mg2p_err_t de_DE_expand_symbol(const char *sym, char *output, size_t out_size, size_t *bytes_consumed) {
    if (!sym || !output || !bytes_consumed || out_size == 0) return MG2P_ERR_INVALID_ARG;

    /* Euro: € (0xE2 0x82 0xAC) */
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *bytes_consumed = 3;
        return (strlcpy(output, "Euro", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }

    /* Paragraph: § (0xC2 0xA7) */
    if ((unsigned char)sym[0] == 0xC2 && (unsigned char)sym[1] == 0xA7) {
        *bytes_consumed = 2;
        return (strlcpy(output, "Paragraph", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }

    /* Percent: % (0x25) */
    if (sym[0] == '%') {
        *bytes_consumed = 1;
        return (strlcpy(output, "Prozent", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }

    return MG2P_ERR_NOT_FOUND;
}

/* ========================================================================
 * Exported Locale Operations
 * ======================================================================== */

const mg2p_normalize_ops_t MG2P_NORMALIZE_DE_DE = {
    .locale = "de-DE",
    .abbrevs = GERMAN_ABBREVS,
    .num_abbrevs = sizeof(GERMAN_ABBREVS) / sizeof(GERMAN_ABBREVS[0]),
    .number_to_words = mg2p_number_to_german_words,
    .expand_symbol = de_DE_expand_symbol,
};
