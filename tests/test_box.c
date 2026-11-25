#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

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

static spool_rect rect(int x, int y, int w, int h) {
    spool_rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

static spool_rect box(spool_frame *f, spool_rect r, spool_border b, const char *title) {
    return spool_box(f, r, b, SPOOL_STYLE_DEFAULT, title);
}

TEST(test_box_single) {
    spool_frame *f = screen(5, 3);
    spool_rect in = box(f, rect(0, 0, 5, 3), SPOOL_BORDER_SINGLE, NULL);
    CHECK(in.x == 1 && in.y == 1 && in.w == 3 && in.h == 1);
    CHECK_EQ_STR(line(f, 0), "┌───┐");
    CHECK_EQ_STR(line(f, 1), "│   │");
    CHECK_EQ_STR(line(f, 2), "└───┘");
}

TEST(test_box_styles) {
    spool_frame *f = screen(3, 2);
    box(f, rect(0, 0, 3, 2), SPOOL_BORDER_ROUNDED, NULL);
    CHECK_EQ_STR(line(f, 0), "╭─╮");
    CHECK_EQ_STR(line(f, 1), "╰─╯");
    box(f, rect(0, 0, 3, 2), SPOOL_BORDER_DOUBLE, NULL);
    CHECK_EQ_STR(line(f, 0), "╔═╗");
    box(f, rect(0, 0, 3, 2), SPOOL_BORDER_THICK, NULL);
    CHECK_EQ_STR(line(f, 0), "┏━┓");
    box(f, rect(0, 0, 3, 2), SPOOL_BORDER_ASCII, NULL);
    CHECK_EQ_STR(line(f, 0), "+-+");
    CHECK_EQ_STR(line(f, 1), "+-+");
}

TEST(test_box_title) {
    spool_frame *f = screen(12, 3);
    box(f, rect(0, 0, 12, 3), SPOOL_BORDER_SINGLE, "Hi");
    CHECK_EQ_STR(line(f, 0), "┌─ Hi ─────┐");
}

TEST(test_box_title_truncated) {
    spool_frame *f = screen(8, 3);
    box(f, rect(0, 0, 8, 3), SPOOL_BORDER_SINGLE, "Hello world");
    CHECK_EQ_STR(line(f, 0), "┌─ He ─┐");
}

TEST(test_box_no_title_when_narrow) {
    spool_frame *f = screen(6, 3);
    box(f, rect(0, 0, 6, 3), SPOOL_BORDER_SINGLE, "x");
    CHECK_EQ_STR(line(f, 0), "┌────┐");
}

TEST(test_box_title_wide_char_cut) {
    spool_frame *f = screen(8, 3);
    box(f, rect(0, 0, 8, 3), SPOOL_BORDER_SINGLE, "日本語");
    CHECK_EQ_STR(line(f, 0), "┌─ 日 ─┐");
}

TEST(test_box_too_small) {
    spool_frame *f = screen(4, 4);
    spool_rect a = box(f, rect(0, 0, 1, 3), SPOOL_BORDER_SINGLE, NULL);
    spool_rect b = box(f, rect(0, 0, 3, 1), SPOOL_BORDER_SINGLE, NULL);
    CHECK_EQ_STR(line(f, 0), "");
    CHECK_EQ_STR(line(f, 1), "");
    CHECK_EQ_INT(a.w, 0);
    CHECK_EQ_INT(b.h, 0);
}

TEST(test_box_partly_outside) {
    spool_frame *f = screen(5, 3);
    box(f, rect(-2, 0, 5, 3), SPOOL_BORDER_SINGLE, NULL);
    CHECK_EQ_STR(line(f, 0), "──┐");
    CHECK_EQ_STR(line(f, 1), "  │");
}

TEST(test_box_title_sanitized) {
    spool_frame *f = screen(16, 3);
    int x;
    box(f, rect(0, 0, 16, 3), SPOOL_BORDER_SINGLE, "a\x1b[31mb");
    for (x = 0; x < 16; x++) CHECK(strchr(spool_frame_cell(f, x, 0)->text, 0x1b) == NULL);
}

TEST(test_box_style_applied) {
    spool_frame *f = screen(4, 3);
    spool_style s = SPOOL_STYLE_DEFAULT;
    s.fg = SPOOL_INDEX(4);
    spool_box(f, rect(0, 0, 4, 3), SPOOL_BORDER_SINGLE, s, NULL);
    CHECK_EQ_INT(spool_frame_cell(f, 0, 0)->style.fg.index, 4);
    CHECK_EQ_INT(spool_frame_cell(f, 3, 2)->style.fg.index, 4);
}

TEST(test_box_keeps_inside) {
    spool_frame *f = screen(5, 3);
    spool_print(f, 1, 1, "abc");
    box(f, rect(0, 0, 5, 3), SPOOL_BORDER_SINGLE, NULL);
    CHECK_EQ_STR(line(f, 1), "│abc│");
}

int main(void) {
    RUN(test_box_single);
    RUN(test_box_styles);
    RUN(test_box_title);
    RUN(test_box_title_truncated);
    RUN(test_box_no_title_when_narrow);
    RUN(test_box_title_wide_char_cut);
    RUN(test_box_too_small);
    RUN(test_box_partly_outside);
    RUN(test_box_title_sanitized);
    RUN(test_box_style_applied);
    RUN(test_box_keeps_inside);
    spool__grid_free(&grid);
    return TEST_EXIT();
}
