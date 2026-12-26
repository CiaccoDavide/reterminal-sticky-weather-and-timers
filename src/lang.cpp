#include "lang.h"
#include <cstring>
#include "gfx.h"

uint8_t language_index(const char *code)
{
    for (int i = 0; i < kLanguageCount; ++i) if (!strcmp(kLanguages[i].code, code)) return static_cast<uint8_t>(i);
    return 0;
}

void lang_expand(char *out, size_t size, const char *p, const Marks &k)
{
    size_t n = 0;
    const auto put = [&](const char *s) { while (*s && n + 1 < size) out[n++] = *s++; };
    while (*p) {
        if (p[0] == '{' && p[1] && p[2] == '}') {
            const char *v = p[1] == 't' ? k.t : p[1] == 'n' ? k.n : p[1] == 'h' ? k.h : p[1] == 'm' ? k.m
                          : p[1] == 'w' ? k.w : p[1] == 'd' ? k.d : p[1] == 'o' ? k.o : nullptr;
            if (v) put(v);
            p += 3;
        } else {
            const char one[2] = {*p++, 0};
            put(one);
        }
    }
    out[n] = 0;
}

void lang_upper(char *out, size_t size, const char *in)
{
    size_t n = 0;
    while (*in && n + 4 < size) {
        uint32_t c = utf8_next(in);
        if (c == 0xDF) { out[n++] = 'S'; c = 'S'; }                                    // sharp s
        else if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 0x430 && c <= 0x44F)) c -= 0x20;
        else if (c >= 0x450 && c <= 0x45F) c -= 0x50;
        else if (c == 0xFF) c = 0x178;
        else if (c == 0x153 || c == 0x491) c -= 1;
        n += utf8_put(out + n, c);
    }
    out[n] = 0;
}
