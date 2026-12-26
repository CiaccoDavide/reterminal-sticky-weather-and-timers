#pragma once
#include <cstddef>
#include <cstdint>
#include "lang_keys.h"
#include "weather.h"

// Right-to-left texts are stored as drawn from left to right, letters joined.
struct Language {
    const char *code;
    const char *name;                 // in the language itself
    bool rtl;
    const char *texts[static_cast<int>(Text::Count)];
    const char *days[7];              // from Sunday
    const char *months[12];
    const char *date, *row, *short_date;
    const char *presets[6];
    const char *sky[kSkyCount];
    const char *themes[7];

    const char *operator[](Text key) const { return texts[static_cast<int>(key)]; }
};
extern const Language kLanguages[kLanguageCount];

// Index of a language code, or 0 (English).
uint8_t language_index(const char *code);

// Values for the {x} marks of a template. Null ones are left out.
struct Marks { const char *t = nullptr, *n = nullptr, *h = nullptr, *m = nullptr, *w = nullptr, *d = nullptr, *o = nullptr; };
void lang_expand(char *out, size_t size, const char *pattern, const Marks &marks);
// Capitals for Latin and Cyrillic; other scripts are unchanged.
void lang_upper(char *out, size_t size, const char *in);
