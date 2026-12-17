#ifndef STRING_LIT_H
#define STRING_LIT_H

#include <stddef.h>
#include <stdint.h>

#include "sv.h"

static inline int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static inline size_t string_lit_decode(String_View src, uint8_t *out) {
    size_t n = 0;
    for (size_t i = 0; i < src.count; i++) {
        uint8_t b = (uint8_t)src.data[i];
        if (src.data[i] == '\\') {
            if (i + 1 >= src.count) return SIZE_MAX;
            char e = src.data[++i];
            switch (e) {
                case 'n':  b = '\n'; break;
                case 't':  b = '\t'; break;
                case 'r':  b = '\r'; break;
                case '0':  b = '\0'; break;
                case '\\': b = '\\'; break;
                case '"':  b = '"';  break;
                case 'x': {
                    if (i + 2 >= src.count) return SIZE_MAX;
                    int hi = hex_val(src.data[i + 1]);
                    int lo = hex_val(src.data[i + 2]);
                    if (hi < 0 || lo < 0) return SIZE_MAX;
                    b = (uint8_t)((hi << 4) | lo);
                    i += 2;
                    break;
                }
                default: return SIZE_MAX;
            }
        }
        if (out) out[n] = b;
        n++;
    }
    return n;
}

#endif // STRING_LIT_H
