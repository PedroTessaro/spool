#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

TEST(test_detect_color_mode) {
    CHECK_EQ_INT(spool__detect_color_mode("1", NULL, "xterm-256color"), SPOOL_COLORS_NONE);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, "truecolor", "xterm"), SPOOL_COLORS_TRUE);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, "24bit", "xterm"), SPOOL_COLORS_TRUE);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, NULL, "xterm-256color"), SPOOL_COLORS_256);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, NULL, "xterm"), SPOOL_COLORS_16);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, NULL, "dumb"), SPOOL_COLORS_NONE);
    CHECK_EQ_INT(spool__detect_color_mode("", NULL, "xterm"), SPOOL_COLORS_16);
    CHECK_EQ_INT(spool__detect_color_mode(NULL, NULL, NULL), SPOOL_COLORS_16);
}

TEST(test_downgrade) {
    spool_color c;
    c = spool__color_downgrade(SPOOL_RGB(255, 0, 0), SPOOL_COLORS_256);
    CHECK_EQ_INT(c.kind, SPOOL__COLOR_INDEX);
    CHECK_EQ_INT(c.index, 196);
    c = spool__color_downgrade(SPOOL_RGB(255, 0, 0), SPOOL_COLORS_16);
    CHECK_EQ_INT(c.index, 9);
    c = spool__color_downgrade(SPOOL_RGB(128, 128, 128), SPOOL_COLORS_256);
    CHECK_EQ_INT(c.index, 244);
    c = spool__color_downgrade(SPOOL_INDEX(196), SPOOL_COLORS_16);
    CHECK_EQ_INT(c.index, 9);
    c = spool__color_downgrade(SPOOL_INDEX(200), SPOOL_COLORS_256);
    CHECK_EQ_INT(c.index, 200); /* already fits */
    c = spool__color_downgrade(SPOOL_RGB(1, 2, 3), SPOOL_COLORS_TRUE);
    CHECK_EQ_INT(c.kind, SPOOL__COLOR_RGB);
}

/* Renders the SGR for s in mode m and compares to want. */
static void check_sgr(spool_style s, spool_color_mode m, const char *want) {
    spool__buf b = {0};
    spool__sgr(&b, s, m);
    spool__buf_append(&b, "", 1); /* NUL-terminate for comparison */
    CHECK_EQ_STR(b.data, want);
    spool__buf_free(&b);
}

TEST(test_sgr) {
    spool_style s = SPOOL_STYLE_DEFAULT;
    check_sgr(s, SPOOL_COLORS_TRUE, "\x1b[0m");

    s.attrs = SPOOL_BOLD;
    s.fg = SPOOL_RGB(255, 0, 0);
    check_sgr(s, SPOOL_COLORS_TRUE, "\x1b[0;1;38;2;255;0;0m");
    check_sgr(s, SPOOL_COLORS_256, "\x1b[0;1;38;5;196m");

    s = SPOOL_STYLE_DEFAULT;
    s.fg = SPOOL_INDEX(2);
    s.bg = SPOOL_INDEX(12);
    check_sgr(s, SPOOL_COLORS_16, "\x1b[0;32;104m");

    s = SPOOL_STYLE_DEFAULT;
    s.fg = SPOOL_RED;
    s.attrs = SPOOL_UNDERLINE;
    check_sgr(s, SPOOL_COLORS_NONE, "\x1b[0;4m");

    s = SPOOL_STYLE_DEFAULT;
    s.attrs = SPOOL_BOLD | SPOOL_DIM | SPOOL_ITALIC | SPOOL_UNDERLINE | SPOOL_REVERSE;
    s.bg = SPOOL_INDEX(100);
    check_sgr(s, SPOOL_COLORS_256, "\x1b[0;1;2;3;4;7;48;5;100m");
}

TEST(test_buf_printf_grows) {
    spool__buf b = {0};
    int i;
    for (i = 0; i < 1000; i++) spool__buf_printf(&b, "%d,", i % 10);
    CHECK_EQ_INT(b.len, 2000);
    CHECK(b.data[0] == '0' && b.data[1998] == '9');
    spool__buf_free(&b);
    CHECK(b.data == NULL && b.len == 0);
}

int main(void) {
    RUN(test_detect_color_mode);
    RUN(test_downgrade);
    RUN(test_sgr);
    RUN(test_buf_printf_grows);
    return TEST_EXIT();
}
