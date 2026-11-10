#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"
#include <limits.h>

static spool__grid grid;
static spool_frame frame;

/* Fresh w x h screen for each test. */
static spool_frame *screen(int w, int h) {
    spool__grid_free(&grid);
    spool__grid_init(&grid, w, h);
    frame = spool__frame_of(&grid);
    return &frame;
}

static const char *line(const spool_frame *f, int y) {
    static char buf[256];
    spool_frame_line(f, y, buf, sizeof buf);
    return buf;
}

TEST(test_print_basic) {
    spool_frame *f = screen(10, 2);
    CHECK_EQ_INT(spool_print(f, 1, 0, "hi"), 2);
    CHECK_EQ_STR(line(f, 0), " hi");
    CHECK_EQ_STR(line(f, 1), "");
}

TEST(test_print_clipped_sub) {
    spool_frame *f = screen(10, 3);
    spool_rect r = {2, 1, 3, 1};
    spool_frame sub = spool_frame_sub(f, r);
    spool_rect sr = spool_frame_rect(&sub);
    CHECK_EQ_INT(sr.x, 0);
    CHECK_EQ_INT(sr.w, 3);
    CHECK_EQ_INT(sr.h, 1);
    CHECK_EQ_INT(spool_print(&sub, 0, 0, "abcdef"), 3);
    CHECK_EQ_STR(line(f, 1), "  abc");
    CHECK_EQ_STR(line(&sub, 0), "abc");
    spool_print(&sub, 0, 1, "zzz"); /* below the clip: nothing */
    CHECK_EQ_STR(line(f, 2), "");
    spool_print(&sub, -1, 0, "XY"); /* starts left of the clip */
    CHECK_EQ_STR(line(f, 1), "  Ybc");
}

TEST(test_sub_of_sub_intersects) {
    spool_frame *f = screen(10, 10);
    spool_rect a = {2, 2, 5, 5}, b = {3, 3, 10, 10};
    spool_frame s1 = spool_frame_sub(f, a);
    spool_frame s2 = spool_frame_sub(&s1, b);
    spool_rect r = spool_frame_rect(&s2);
    CHECK_EQ_INT(r.w, 2);
    CHECK_EQ_INT(r.h, 2);
    spool_print(&s2, 0, 0, "abc");
    CHECK_EQ_STR(line(f, 5), "     ab");
}

TEST(test_wide_char) {
    spool_frame *f = screen(10, 1);
    CHECK_EQ_INT(spool_print(f, 0, 0, "\xE4\xB8\xAD" "a"), 3); /* 中a */
    CHECK_EQ_INT(spool_frame_cell(f, 0, 0)->width, 2);
    CHECK_EQ_INT(spool_frame_cell(f, 1, 0)->width, 0);
    CHECK_EQ_STR(spool_frame_cell(f, 2, 0)->text, "a");
    CHECK_EQ_STR(line(f, 0), "\xE4\xB8\xAD" "a");
}

TEST(test_wide_char_does_not_fit) {
    spool_frame *f = screen(3, 1);
    CHECK_EQ_INT(spool_print(f, 0, 0, "ab\xE4\xB8\xAD"), 2);
    CHECK_EQ_STR(line(f, 0), "ab");
}

TEST(test_combining) {
    spool_frame *f = screen(4, 1);
    CHECK_EQ_INT(spool_print(f, 0, 0, "e\xCC\x81"), 1);
    CHECK_EQ_STR(spool_frame_cell(f, 0, 0)->text, "e\xCC\x81");
    CHECK_EQ_STR(spool_frame_cell(f, 1, 0)->text, " ");
}

TEST(test_overwrite_wide_half) {
    spool_frame *f = screen(4, 1);
    spool_print(f, 0, 0, "\xE4\xB8\xAD");
    spool_print(f, 1, 0, "x"); /* hits the right half */
    CHECK_EQ_STR(line(f, 0), " x");
    CHECK_EQ_INT(spool_frame_cell(f, 0, 0)->width, 1);

    f = screen(4, 1);
    spool_print(f, 0, 0, "\xE4\xB8\xAD");
    spool_print(f, 0, 0, "y"); /* hits the left half */
    CHECK_EQ_STR(line(f, 0), "y");
    CHECK_EQ_INT(spool_frame_cell(f, 1, 0)->width, 1);

    f = screen(4, 1);
    spool_print(f, 1, 0, "\xE4\xB8\xAD");
    spool_print(f, 0, 0, "\xE4\xB8\xAD"); /* wide over the left half of a wide */
    CHECK_EQ_STR(line(f, 0), "\xE4\xB8\xAD");
    CHECK_EQ_INT(spool_frame_cell(f, 2, 0)->width, 1);
}

TEST(test_print_drops_control_chars) {
    spool_frame *f = screen(20, 1);
    spool_print(f, 0, 0, "a\x1b[31mb\x07" "c\x7f" "d\xC2\x9B" "e");
    CHECK_EQ_STR(line(f, 0), "a[31mbcde");
}

TEST(test_newline) {
    spool_frame *f = screen(10, 3);
    CHECK_EQ_INT(spool_print(f, 1, 0, "ab\ncd"), 2);
    CHECK_EQ_STR(line(f, 0), " ab");
    CHECK_EQ_STR(line(f, 1), " cd");
}

TEST(test_printf) {
    spool_frame *f = screen(20, 1);
    spool_printf(f, 0, 0, "Count: %d", 42);
    CHECK_EQ_STR(line(f, 0), "Count: 42");
}

TEST(test_styled_and_fill) {
    spool_frame *f = screen(5, 2);
    spool_style s = SPOOL_STYLE_DEFAULT;
    spool_rect all;
    s.attrs = SPOOL_BOLD;
    spool_print_styled(f, 0, 0, s, "B");
    CHECK_EQ_INT(spool_frame_cell(f, 0, 0)->style.attrs, SPOOL_BOLD);
    CHECK_EQ_INT(spool_frame_cell(f, 1, 0)->style.attrs, 0);

    s = SPOOL_STYLE_DEFAULT;
    s.bg = SPOOL_BLUE;
    all = spool_frame_rect(f);
    all.y = 1;
    spool_fill(f, all, s);
    CHECK_EQ_INT(spool_frame_cell(f, 4, 1)->style.bg.index, 4);
    CHECK_EQ_STR(spool_frame_cell(f, 4, 1)->text, " ");
    CHECK_EQ_INT(spool_frame_cell(f, 4, 0)->style.bg.kind, SPOOL__COLOR_DEFAULT);
}

TEST(test_cell_out_of_range) {
    spool_frame *f = screen(2, 2);
    CHECK(spool_frame_cell(f, 2, 0) == NULL);
    CHECK(spool_frame_cell(f, -1, 0) == NULL);
    CHECK(spool_frame_cell(f, 0, 2) == NULL);
}

TEST(test_rect_inset) {
    spool_rect r = {0, 0, 3, 3};
    r = spool_rect_inset(r, 2);
    CHECK_EQ_INT(r.w, 0);
    CHECK_EQ_INT(r.h, 0);
    r.x = 0; r.y = 0; r.w = 10; r.h = 5;
    r = spool_rect_inset(r, 1);
    CHECK(r.x == 1 && r.y == 1 && r.w == 8 && r.h == 3);
}

TEST(test_zero_size_frame) {
    spool_frame *f = screen(0, 0);
    CHECK_EQ_INT(spool_print(f, 0, 0, "abc"), 0);
    CHECK_EQ_STR(line(f, 0), "");
}

TEST(test_invalid_utf8_replaced) {
    /* A raw 0x9B byte is "CSI" for 8-bit terminals: it must never be
     * copied into a cell. Invalid bytes become U+FFFD. */
    spool_frame *f = screen(5, 1);
    spool_print(f, 0, 0, "a\x9B" "b\xFF");
    CHECK_EQ_STR(spool_frame_cell(f, 1, 0)->text, "\xEF\xBF\xBD");
    CHECK_EQ_STR(spool_frame_cell(f, 3, 0)->text, "\xEF\xBF\xBD");
}

TEST(test_huge_coordinates) {
    spool_frame *f = screen(5, 2);
    spool_rect big = {INT_MAX, INT_MAX, INT_MAX, INT_MAX};
    spool_rect neg = {INT_MIN, INT_MIN, INT_MAX, INT_MAX};
    spool_frame s;
    CHECK_EQ_INT(spool_print(f, INT_MAX, 0, "abc"), 0);
    CHECK_EQ_INT(spool_print(f, INT_MAX - 1, INT_MAX, "abc"), 0);
    CHECK_EQ_INT(spool_print(f, INT_MIN, INT_MIN, "abc"), 0);
    s = spool_frame_sub(f, big);
    CHECK_EQ_INT(spool_frame_rect(&s).w, 0);
    s = spool_frame_sub(f, neg);
    CHECK_EQ_INT(spool_frame_rect(&s).w, 0);
    spool_fill(f, big, SPOOL_STYLE_DEFAULT);
    big = spool_rect_inset(big, INT_MAX);
    CHECK(big.w >= 0 && big.h >= 0);
    CHECK_EQ_STR(line(f, 0), "");
}

int main(void) {
    RUN(test_invalid_utf8_replaced);
    RUN(test_huge_coordinates);
    RUN(test_print_basic);
    RUN(test_print_clipped_sub);
    RUN(test_sub_of_sub_intersects);
    RUN(test_wide_char);
    RUN(test_wide_char_does_not_fit);
    RUN(test_combining);
    RUN(test_overwrite_wide_half);
    RUN(test_print_drops_control_chars);
    RUN(test_newline);
    RUN(test_printf);
    RUN(test_styled_and_fill);
    RUN(test_cell_out_of_range);
    RUN(test_rect_inset);
    RUN(test_zero_size_frame);
    spool__grid_free(&grid);
    return TEST_EXIT();
}
