#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

/* Decodes s (as a C string) and checks the code point and byte count. */
#define CHECK_DECODE(s, want_cp, want_len)                          \
    do {                                                            \
        uint32_t cp_ = 0;                                           \
        size_t n_ = spool_utf8_decode((s), strlen(s), &cp_);        \
        CHECK_EQ_INT(cp_, (want_cp));                               \
        CHECK_EQ_INT(n_, (want_len));                               \
    } while (0)

TEST(test_decode_valid) {
    CHECK_DECODE("A", 0x41, 1);
    CHECK_DECODE("\xC3\xA9", 0xE9, 2);
    CHECK_DECODE("\xE2\x82\xAC", 0x20AC, 3);
    CHECK_DECODE("\xF0\x9F\x98\x80", 0x1F600, 4);
}

TEST(test_decode_invalid) {
    CHECK_DECODE("\xFF", 0xFFFD, 1);           /* never valid in UTF-8 */
    CHECK_DECODE("\xE2\x82", 0xFFFD, 1);       /* truncated */
    CHECK_DECODE("\xC0\x80", 0xFFFD, 1);       /* overlong NUL */
    CHECK_DECODE("\xED\xA0\x80", 0xFFFD, 1);   /* UTF-16 surrogate */
    CHECK_DECODE("\x80", 0xFFFD, 1);           /* stray continuation */
}

TEST(test_decode_empty) {
    uint32_t cp = 123;
    CHECK_EQ_INT(spool_utf8_decode("", 0, &cp), 0);
}

TEST(test_encode) {
    char out[5] = {0};
    CHECK_EQ_INT(spool_utf8_encode(0x20AC, out), 3);
    CHECK_EQ_STR(out, "\xE2\x82\xAC");

    {
        char buf[4];
        uint32_t cp = 0;
        size_t n = spool_utf8_encode(0x1F600, buf);
        CHECK_EQ_INT(n, 4);
        CHECK_EQ_INT(spool_utf8_decode(buf, n, &cp), 4);
        CHECK_EQ_INT(cp, 0x1F600);
    }
    memset(out, 0, sizeof out);
    CHECK_EQ_INT(spool_utf8_encode(0xD800, out), 3); /* invalid -> U+FFFD */
    CHECK_EQ_STR(out, "\xEF\xBF\xBD");
}

TEST(test_char_width) {
    CHECK_EQ_INT(spool_char_width('A'), 1);
    CHECK_EQ_INT(spool_char_width(0x4E2D), 2);  /* 中 */
    CHECK_EQ_INT(spool_char_width(0x1F600), 2); /* 😀 */
    CHECK_EQ_INT(spool_char_width(0x0301), 0);  /* combining acute */
    CHECK_EQ_INT(spool_char_width(0xFF21), 2);  /* fullwidth A */
    CHECK_EQ_INT(spool_char_width(0x07), 0);    /* BEL */
    CHECK_EQ_INT(spool_char_width(0xE9), 1);    /* é */
}

int main(void) {
    RUN(test_decode_valid);
    RUN(test_decode_invalid);
    RUN(test_decode_empty);
    RUN(test_encode);
    RUN(test_char_width);
    return TEST_EXIT();
}
