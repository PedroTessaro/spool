#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

/* Parses s (final = 1) and checks the key, mods and bytes consumed. */
#define CHECK_KEY(s, want_code, want_mods, want_len)                       \
    do {                                                                   \
        spool_msg m_;                                                      \
        size_t n_ = spool__parse_input((s), strlen(s), 1, &m_);            \
        CHECK_EQ_INT(m_.type, SPOOL_MSG_KEY);                              \
        CHECK_EQ_INT(m_.key.code, (want_code));                            \
        CHECK_EQ_INT(m_.key.mods, (want_mods));                            \
        CHECK_EQ_INT(n_, (want_len));                                      \
    } while (0)

TEST(test_plain_keys) {
    CHECK_KEY("a", 'a', 0, 1);
    CHECK_KEY("ab", 'a', 0, 1); /* one key per call */
    CHECK_KEY("\xC3\xA9", 0xE9, 0, 2);
    CHECK_KEY(" ", ' ', 0, 1);
}

TEST(test_control_keys) {
    CHECK_KEY("\x03", 'c', SPOOL_MOD_CTRL, 1);
    CHECK_KEY("\x01", 'a', SPOOL_MOD_CTRL, 1);
    CHECK_KEY("\r", SPOOL_KEY_ENTER, 0, 1);
    CHECK_KEY("\n", SPOOL_KEY_ENTER, 0, 1);
    CHECK_KEY("\t", SPOOL_KEY_TAB, 0, 1);
    CHECK_KEY("\x7f", SPOOL_KEY_BACKSPACE, 0, 1);
    CHECK_KEY("\x08", SPOOL_KEY_BACKSPACE, 0, 1);
}

TEST(test_escape_sequences) {
    CHECK_KEY("\x1b[A", SPOOL_KEY_UP, 0, 3);
    CHECK_KEY("\x1b[B", SPOOL_KEY_DOWN, 0, 3);
    CHECK_KEY("\x1b[C", SPOOL_KEY_RIGHT, 0, 3);
    CHECK_KEY("\x1b[D", SPOOL_KEY_LEFT, 0, 3);
    CHECK_KEY("\x1bOB", SPOOL_KEY_DOWN, 0, 3);
    CHECK_KEY("\x1b[H", SPOOL_KEY_HOME, 0, 3);
    CHECK_KEY("\x1b[F", SPOOL_KEY_END, 0, 3);
    CHECK_KEY("\x1b[1;5C", SPOOL_KEY_RIGHT, SPOOL_MOD_CTRL, 6);
    CHECK_KEY("\x1b[1;2A", SPOOL_KEY_UP, SPOOL_MOD_SHIFT, 6);
    CHECK_KEY("\x1b[3~", SPOOL_KEY_DELETE, 0, 4);
    CHECK_KEY("\x1b[5~", SPOOL_KEY_PAGE_UP, 0, 4);
    CHECK_KEY("\x1b[6~", SPOOL_KEY_PAGE_DOWN, 0, 4);
    CHECK_KEY("\x1b[2~", SPOOL_KEY_INSERT, 0, 4);
    CHECK_KEY("\x1b[15~", SPOOL_KEY_F5, 0, 5);
    CHECK_KEY("\x1b[24~", SPOOL_KEY_F12, 0, 5);
    CHECK_KEY("\x1bOP", SPOOL_KEY_F1, 0, 3);
    CHECK_KEY("\x1b[Z", SPOOL_KEY_TAB, SPOOL_MOD_SHIFT, 3);
}

TEST(test_alt_keys) {
    CHECK_KEY("\x1bx", 'x', SPOOL_MOD_ALT, 2);
    CHECK_KEY("\x1b\x03", 'c', SPOOL_MOD_ALT | SPOOL_MOD_CTRL, 2);
}

TEST(test_partial_sequence) {
    spool_msg m;
    CHECK_EQ_INT(spool__parse_input("\x1b[", 2, 0, &m), 0);
    CHECK_EQ_INT(spool__parse_input("\x1b[1;5", 5, 0, &m), 0);
    CHECK_EQ_INT(spool__parse_input("\x1b", 1, 0, &m), 0);
    CHECK_EQ_INT(spool__parse_input("\xE4\xB8", 2, 0, &m), 0); /* half a 中 */
}

TEST(test_lone_esc_final) {
    CHECK_KEY("\x1b", SPOOL_KEY_ESC, 0, 1);
    CHECK_KEY("\x1b\x1b[A", SPOOL_KEY_ESC, 0, 1);
}

TEST(test_unknown_csi) {
    spool_msg m;
    size_t n = spool__parse_input("\x1b[99zq", 6, 1, &m);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    CHECK_EQ_INT(n, 5);
    n = spool__parse_input("\x1b[1;2;3;4;5;6;7;8;9;10;11~", 26, 1, &m);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE); /* too many params: ignored */
    CHECK_EQ_INT(n, 26);
}

TEST(test_invalid_utf8_input) {
    CHECK_KEY("\xFF", 0xFFFD, 0, 1);
    CHECK_KEY("\xE4\xB8", 0xFFFD, 0, 1); /* truncated, but final */
}

TEST(test_key_msg_constructor) {
    spool_msg m = spool_key_msg(SPOOL_KEY_UP, SPOOL_MOD_SHIFT);
    CHECK_EQ_INT(m.type, SPOOL_MSG_KEY);
    CHECK_EQ_INT(m.key.code, SPOOL_KEY_UP);
    CHECK_EQ_INT(m.key.mods, SPOOL_MOD_SHIFT);
}

int main(void) {
    RUN(test_plain_keys);
    RUN(test_control_keys);
    RUN(test_escape_sequences);
    RUN(test_alt_keys);
    RUN(test_partial_sequence);
    RUN(test_lone_esc_final);
    RUN(test_unknown_csi);
    RUN(test_invalid_utf8_input);
    RUN(test_key_msg_constructor);
    return TEST_EXIT();
}
