/* Private arithmetic boundary fixture, not the Pillow extension or image ABI.
 * The two operator definitions below are exact from Pillow's upstream fix
 * f1d7ae17507a9131ee5f7599dd045a6ef4d40e08, applied to 13.0.0.
 * Preserve the accompanying publisher LICENSE; test harness otherwise original.
 */
#include <stdint.h>
#include <stdio.h>

#define DIV_I(type, v1, v2) \
    ((v2) == 0) ? 0 : ((v2) == -1 && (v1) == INT32_MIN) ? INT32_MIN : (v1) / (v2)
#define MOD_I(type, v1, v2) ((v2) == 0 || (v2) == -1) ? 0 : (v1) % (v2)


static int32_t signed_bits(uint32_t bits) {
    int64_t wide = (int64_t)bits;
    if (bits > (uint32_t)INT32_MAX) {
        wide -= INT64_C(4294967296);
    }
    return (int32_t)wide;
}

static uint32_t next_bits(uint32_t *state) {
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static int check_pair(int32_t numerator, int32_t denominator) {
    /* Independent wider arithmetic, never perform overflowing INT32 operation. */
    int32_t want_divide = 0;
    int32_t want_modulo = 0;
    if (denominator != 0) {
        const int64_t q = (int64_t)numerator / (int64_t)denominator;
        const int64_t r = (int64_t)numerator % (int64_t)denominator;
        want_divide = q > INT32_MAX ? INT32_MIN : (int32_t)q;
        want_modulo = (int32_t)r;
    }
    const int32_t actual_divide = DIV_I(int32_t, numerator, denominator);
    const int32_t actual_modulo = MOD_I(int32_t, numerator, denominator);
    return actual_divide == want_divide && actual_modulo == want_modulo;
}

int main(void) {
    const int32_t values[] = {INT32_MIN, INT32_MIN + 1, -7, -1, 0, 1, 7, INT32_MAX - 1, INT32_MAX};
    const size_t count = sizeof(values) / sizeof(values[0]);
    unsigned directed = 0U;
    for (size_t i = 0; i < count; ++i) {
        for (size_t j = 0; j < count; ++j) {
            if (!check_pair(values[i], values[j])) {
                return 1;
            }
            ++directed;
        }
    }
    uint32_t state = UINT32_C(0x13579bdf);
    unsigned generated = 0U;
    for (unsigned i = 0U; i < 65536U; ++i) {
        const int32_t numerator = signed_bits(next_bits(&state));
        const int32_t denominator = signed_bits(next_bits(&state));
        if (!check_pair(numerator, denominator)) {
            return 2;
        }
        ++generated;
    }
    if (directed != 81U || generated != 65536U) {
        return 3;
    }
    if (!check_pair(INT32_MIN, -1)) {
        return 4;
    }
    puts("PILLOW_1300_LOCAL_BACKPORT_ARITHMETIC_R1 directed=81 generated=65536 pairs=65617 "
         "matrix_operations=131234 overflow_pair=PASS extension=NO old_unsafe=NO");
    return 0;
}
