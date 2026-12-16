/* Mouse input: terminal sequences, the Windows console translation and hit
 * testing. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

static spool_msg parse(const char *s, size_t *used) {
    spool_msg m;
    *used = spool__parse_input(s, strlen(s), 1, &m);
    return m;
}

#define CHECK_MOUSE(s, want_x, want_y, want_button, want_action, want_mods)      \
    do {                                                                       \
        size_t n_;                                                             \
        spool_msg m_ = parse((s), &n_);                                        \
        CHECK_EQ_INT(m_.type, SPOOL_MSG_MOUSE);                                \
        CHECK_EQ_INT(m_.mouse.x, (want_x));                                    \
        CHECK_EQ_INT(m_.mouse.y, (want_y));                                    \
        CHECK_EQ_INT(m_.mouse.button, (want_button));                          \
        CHECK_EQ_INT(m_.mouse.action, (want_action));                          \
        CHECK_EQ_INT(m_.mouse.mods, (want_mods));                              \
        CHECK_EQ_INT(n_, strlen(s));                                           \
    } while (0)

TEST(test_sgr_buttons) {
    CHECK_MOUSE("\x1b[<0;1;1M", 0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0);
    CHECK_MOUSE("\x1b[<0;10;5m", 9, 4, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_RELEASE, 0);
    CHECK_MOUSE("\x1b[<1;3;4M", 2, 3, SPOOL_MOUSE_MIDDLE, SPOOL_MOUSE_PRESS, 0);
    CHECK_MOUSE("\x1b[<2;3;4M", 2, 3, SPOOL_MOUSE_RIGHT, SPOOL_MOUSE_PRESS, 0);
    CHECK_MOUSE("\x1b[<64;7;8M", 6, 7, SPOOL_MOUSE_WHEEL_UP, SPOOL_MOUSE_PRESS, 0);
    CHECK_MOUSE("\x1b[<65;7;8M", 6, 7, SPOOL_MOUSE_WHEEL_DOWN, SPOOL_MOUSE_PRESS, 0);
}

TEST(test_sgr_motion_and_mods) {
    CHECK_MOUSE("\x1b[<32;5;5M", 4, 4, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_MOTION, 0);  /* drag */
    CHECK_MOUSE("\x1b[<35;5;5M", 4, 4, SPOOL_MOUSE_NONE, SPOOL_MOUSE_MOTION, 0);  /* hover */
    CHECK_MOUSE("\x1b[<4;1;1M", 0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, SPOOL_MOD_SHIFT);
    CHECK_MOUSE("\x1b[<8;1;1M", 0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, SPOOL_MOD_ALT);
    CHECK_MOUSE("\x1b[<16;1;1M", 0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, SPOOL_MOD_CTRL);
    CHECK_MOUSE("\x1b[<80;1;1M", 0, 0, SPOOL_MOUSE_WHEEL_UP, SPOOL_MOUSE_PRESS, SPOOL_MOD_CTRL);
}

TEST(test_sgr_split_waits) {
    spool_msg m;
    CHECK_EQ_INT(spool__parse_input("\x1b[<0;12", 7, 0, &m), 0);
    CHECK_EQ_INT(spool__parse_input("\x1b[<", 3, 0, &m), 0);
}

TEST(test_sgr_malformed) {
    size_t n;
    spool_msg m = parse("\x1b[<0;0;0M", &n); /* 0 is not a valid coordinate */
    CHECK_EQ_INT(m.type, SPOOL_MSG_MOUSE);
    CHECK_EQ_INT(m.mouse.x, 0);
    CHECK_EQ_INT(m.mouse.y, 0);
    m = parse("\x1b[<0;99999999999;3M", &n); /* absurd: clamped, no overflow */
    CHECK_EQ_INT(m.type, SPOOL_MSG_MOUSE);
    CHECK(m.mouse.x >= 0);
    m = parse("\x1b[<0;5M", &n); /* missing y */
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    CHECK_EQ_INT(n, 7);
    m = parse("\x1b[<66;1;1M", &n); /* horizontal wheel: ignored */
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    m = parse("\x1b[<0;1;1;1;1;1M", &n);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    CHECK_EQ_INT(n, 15);
}

/* Extra buttons (back/forward) arrive as codes 128+: not ours to report,
 * and certainly not a left or middle click. */
TEST(test_extra_buttons_ignored) {
    size_t n;
    spool_msg m = parse("\x1b[<128;10;5M", &n);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    CHECK_EQ_INT(n, 12);
    m = parse("\x1b[<129;10;5M", &n);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    m = parse("\x1b[M\xa0!!", &n);
    CHECK_EQ_INT(m.type, SPOOL_MSG_NONE);
    CHECK_EQ_INT(n, 6);
}

TEST(test_x10) {
    CHECK_MOUSE("\x1b[M !!", 0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0);
    CHECK_MOUSE("\x1b[M#*%", 9, 4, SPOOL_MOUSE_NONE, SPOOL_MOUSE_RELEASE, 0);
    CHECK_MOUSE("\x1b[M`!!", 0, 0, SPOOL_MOUSE_WHEEL_UP, SPOOL_MOUSE_PRESS, 0);
    {
        spool_msg m;
        CHECK_EQ_INT(spool__parse_input("\x1b[M !", 5, 0, &m), 0); /* wait for y */
    }
}

TEST(test_mouse_msg_constructor) {
    spool_msg m = spool_mouse_msg(3, 4, SPOOL_MOUSE_RIGHT, SPOOL_MOUSE_RELEASE, SPOOL_MOD_ALT);
    CHECK_EQ_INT(m.type, SPOOL_MSG_MOUSE);
    CHECK_EQ_INT(m.mouse.x, 3);
    CHECK_EQ_INT(m.mouse.y, 4);
    CHECK_EQ_INT(m.mouse.button, SPOOL_MOUSE_RIGHT);
    CHECK_EQ_INT(m.mouse.action, SPOOL_MOUSE_RELEASE);
    CHECK_EQ_INT(m.mouse.mods, SPOOL_MOD_ALT);
}

TEST(test_rect_contains) {
    spool_rect r = {2, 3, 4, 2};
    spool_rect empty = {2, 3, 0, 5};
    CHECK(spool_rect_contains(r, 2, 3));
    CHECK(spool_rect_contains(r, 5, 4));
    CHECK(!spool_rect_contains(r, 6, 4));
    CHECK(!spool_rect_contains(r, 5, 5));
    CHECK(!spool_rect_contains(r, 1, 3));
    CHECK(!spool_rect_contains(empty, 2, 3));
    {
        spool_rect huge = {2147483640, 0, 100, 1}; /* x + w overflows int */
        CHECK(spool_rect_contains(huge, 2147483645, 0));
    }
}

/* ---- Windows console records -> the same bytes a terminal would send ---- */

#define W_LEFT 1u
#define W_RIGHT 2u
#define W_MOVED 1u
#define W_WHEELED 4u
#define W_SHIFT 0x10u
#define W_LCTRL 0x08u

static const char *win(int x, int y, unsigned long buttons, unsigned long flags,
                       unsigned long ctrl, unsigned *prev, int mode) {
    static char out[32];
    size_t n = spool__win_mouse_sgr(x, y, buttons, flags, ctrl, prev, mode, out);
    out[n] = '\0';
    return out;
}

TEST(test_win_press_release) {
    unsigned prev = 0;
    CHECK_EQ_STR(win(4, 2, W_LEFT, 0, 0, &prev, SPOOL_MOUSE_CLICKS), "\x1b[<0;5;3M");
    CHECK_EQ_STR(win(4, 2, 0, 0, 0, &prev, SPOOL_MOUSE_CLICKS), "\x1b[<0;5;3m");
    CHECK_EQ_STR(win(0, 0, W_RIGHT, 0, W_SHIFT, &prev, SPOOL_MOUSE_CLICKS), "\x1b[<6;1;1M");
    CHECK_EQ_STR(win(0, 0, 0, 0, 0, &prev, SPOOL_MOUSE_CLICKS), "\x1b[<2;1;1m");
    CHECK_EQ_INT(prev, 0);
}

TEST(test_win_motion_per_mode) {
    unsigned prev = 0;
    CHECK_EQ_STR(win(1, 1, 0, W_MOVED, 0, &prev, SPOOL_MOUSE_CLICKS), "");
    CHECK_EQ_STR(win(1, 1, 0, W_MOVED, 0, &prev, SPOOL_MOUSE_DRAG), "");
    CHECK_EQ_STR(win(1, 1, 0, W_MOVED, 0, &prev, SPOOL_MOUSE_ALL), "\x1b[<35;2;2M");
    win(1, 1, W_LEFT, 0, 0, &prev, SPOOL_MOUSE_DRAG);
    CHECK_EQ_STR(win(2, 1, W_LEFT, W_MOVED, 0, &prev, SPOOL_MOUSE_DRAG), "\x1b[<32;3;2M");
    CHECK_EQ_STR(win(2, 1, W_LEFT, W_MOVED, 0, &prev, SPOOL_MOUSE_OFF), "");
}

TEST(test_win_wheel) {
    unsigned prev = 0;
    CHECK_EQ_STR(win(3, 3, 0x00780000ul, W_WHEELED, 0, &prev, SPOOL_MOUSE_CLICKS), "\x1b[<64;4;4M");
    CHECK_EQ_STR(win(3, 3, 0xFF880000ul, W_WHEELED, W_LCTRL, &prev, SPOOL_MOUSE_CLICKS),
                 "\x1b[<81;4;4M");
}

TEST(test_win_round_trip) {
    unsigned prev = 0;
    size_t n;
    spool_msg m = parse(win(7, 9, W_RIGHT, 0, 0, &prev, SPOOL_MOUSE_CLICKS), &n);
    CHECK_EQ_INT(m.type, SPOOL_MSG_MOUSE);
    CHECK_EQ_INT(m.mouse.x, 7);
    CHECK_EQ_INT(m.mouse.y, 9);
    CHECK_EQ_INT(m.mouse.button, SPOOL_MOUSE_RIGHT);
}

int main(void) {
    RUN(test_sgr_buttons);
    RUN(test_sgr_motion_and_mods);
    RUN(test_sgr_split_waits);
    RUN(test_sgr_malformed);
    RUN(test_x10);
    RUN(test_extra_buttons_ignored);
    RUN(test_mouse_msg_constructor);
    RUN(test_rect_contains);
    RUN(test_win_press_release);
    RUN(test_win_motion_per_mode);
    RUN(test_win_wheel);
    RUN(test_win_round_trip);
    return TEST_EXIT();
}
