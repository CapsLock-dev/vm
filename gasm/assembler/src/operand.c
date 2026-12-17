#include <errno.h>
#include "operand.h"
#include "abi.h"
#include "opcodes.h"

ParseStatus sv_is_register(String_View sv, uint8_t *num) {
    if (sv.count < 2 || (sv.data[0] != 'r' && sv.data[0] != 'R')) {
        return PARSE_NOT_REG;
    }
    
    if (sv.count == 3) {
        unsigned char second = (unsigned char)tolower((unsigned char)sv.data[1]);
        unsigned char third  = (unsigned char)tolower((unsigned char)sv.data[2]);
        if (third == 'p' && second == 's') {
            *num = RSP;
            return PARSE_OK;
        }
        if (third == 'p' && second == 'b') {
            *num = RBP;
            return PARSE_OK;
        }
    }
    
    long value = 0;
    for (size_t i = 1; i < sv.count; i++) {
        unsigned char c = (unsigned char)sv.data[i];
        if (!isdigit(c)) return PARSE_NOT_REG;
        value = value * 10 + (c - '0');
        if (value >= REG_COUNT) return PARSE_BIG_REG;
    }
    *num = (uint8_t)value;
    return PARSE_OK;
}

ParseStatus sv_to_double(String_View sv, double *out) {
    char *endptr;
    char *str = strndup(sv.data, sv.count);
    assert(str != NULL && "Out of RAM");

    errno = 0;
    double value = strtod(str, &endptr);
    bool ok = errno != ERANGE && endptr != str && *endptr == '\0';
    if (ok) *out = value;

    free(str);
    return ok ? PARSE_OK : PARSE_NAN;
}

ParseStatus sv_to_int(String_View sv, int64_t *out) {
    char *endptr;
    char *str = strndup(sv.data, sv.count);
    assert(str != NULL && "Out of RAM");

    errno = 0;
    long long value = strtoll(str, &endptr, 10);
    bool ok = errno != ERANGE && endptr != str && *endptr == '\0';
    if (ok) *out = value;

    free(str);
    return ok ? PARSE_OK : PARSE_NAN;
}
