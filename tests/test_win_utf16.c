/* The Windows console delivers UTF-16; spool converts it to UTF-8 one code
 * unit at a time. Pure function, so it is tested on every platform. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

static const char *conv(uint16_t unit, uint16_t *pending) {
    static char out[9];
    size_t n = spool__utf16_to_utf8(unit, pending, out);
    out[n] = '\0';
    return out;
}

TEST(test_bmp) {
    uint16_t pending = 0;
    CHECK_EQ_STR(conv('A', &pending), "A");
    CHECK_EQ_STR(conv(0xE9, &pending), "\xC3\xA9");
    CHECK_EQ_STR(conv(0x4E2D, &pending), "\xE4\xB8\xAD");
}

TEST(test_surrogate_pair) {
    uint16_t pending = 0;
    CHECK_EQ_STR(conv(0xD83D, &pending), ""); /* high half: wait */
    CHECK(pending != 0);
    CHECK_EQ_STR(conv(0xDE00, &pending), "\xF0\x9F\x98\x80"); /* 😀 */
    CHECK_EQ_INT(pending, 0);
}

TEST(test_lone_surrogates) {
    uint16_t pending = 0;
    CHECK_EQ_STR(conv(0xDE00, &pending), "\xEF\xBF\xBD"); /* low without high */
    conv(0xD83D, &pending);
    /* high followed by a normal char: the high becomes U+FFFD, then 'a' */
    CHECK_EQ_STR(conv('a', &pending), "\xEF\xBF\xBD" "a");
    CHECK_EQ_INT(pending, 0);
}

int main(void) {
    RUN(test_bmp);
    RUN(test_surrogate_pair);
    RUN(test_lone_surrogates);
    return TEST_EXIT();
}
