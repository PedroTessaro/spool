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

TEST(test_width) {
    CHECK_EQ_INT(spool_text_width("abc"), 3);
    CHECK_EQ_INT(spool_text_width("日本"), 4);
    CHECK_EQ_INT(spool_text_width("ab\ncdef"), 4);
    CHECK_EQ_INT(spool_text_width("e\xcc\x81"), 1);
    CHECK_EQ_INT(spool_text_width(""), 0);
}

TEST(test_lines) {
    CHECK_EQ_INT(spool_text_lines("the quick brown fox", 10), 2);
    CHECK_EQ_INT(spool_text_lines("a\n\nb", 5), 3);
    CHECK_EQ_INT(spool_text_lines("abcdefghij", 4), 3);
    CHECK_EQ_INT(spool_text_lines("x", 0), 0);
    CHECK_EQ_INT(spool_text_lines("", 5), 0);
}

TEST(test_text_left) {
    spool_frame *f = screen(10, 3);
    CHECK_EQ_INT(spool_text(f, rect(0, 0, 10, 3), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT,
                            "the quick brown fox"), 2);
    CHECK_EQ_STR(line(f, 0), "the quick");
    CHECK_EQ_STR(line(f, 1), "brown fox");
    CHECK_EQ_STR(line(f, 2), "");
}

TEST(test_text_center) {
    spool_frame *f = screen(9, 1);
    spool_text(f, rect(0, 0, 9, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_CENTER, "abcd");
    CHECK_EQ_STR(line(f, 0), "  abcd");
}

TEST(test_text_right) {
    spool_frame *f = screen(6, 1);
    spool_text(f, rect(0, 0, 6, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_RIGHT, "abc");
    CHECK_EQ_STR(line(f, 0), "   abc");
}

TEST(test_text_long_word) {
    spool_frame *f = screen(4, 3);
    CHECK_EQ_INT(spool_text(f, rect(0, 0, 4, 3), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT,
                            "abcdefghij"), 3);
    CHECK_EQ_STR(line(f, 0), "abcd");
    CHECK_EQ_STR(line(f, 1), "efgh");
    CHECK_EQ_STR(line(f, 2), "ij");
}

TEST(test_text_wide_at_edge) {
    spool_frame *f = screen(5, 2);
    spool_text(f, rect(0, 0, 5, 2), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "abcd日");
    CHECK_EQ_STR(line(f, 0), "abcd");
    CHECK_EQ_STR(line(f, 1), "日");
}

TEST(test_text_clipped_rows) {
    spool_frame *f = screen(10, 1);
    CHECK_EQ_INT(spool_text(f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT,
                            "one two three four"), 2);
    CHECK_EQ_STR(line(f, 0), "one two");

    f = screen(10, 3);
    CHECK_EQ_INT(spool_text(f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT,
                            "one two three four"), 2);
    CHECK_EQ_STR(line(f, 0), "one two");
    CHECK_EQ_STR(line(f, 1), "");
}

TEST(test_text_in_offset_rect) {
    spool_frame *f = screen(12, 3);
    spool_text(f, rect(2, 1, 5, 2), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "aa bb cc");
    CHECK_EQ_STR(line(f, 0), "");
    CHECK_EQ_STR(line(f, 1), "  aa bb");
    CHECK_EQ_STR(line(f, 2), "  cc");
}

TEST(test_text_sanitized) {
    spool_frame *f = screen(10, 1);
    int x;
    spool_text(f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "a\x1b[2Jb");
    for (x = 0; x < 10; x++) CHECK(strchr(spool_frame_cell(f, x, 0)->text, 0x1b) == NULL);
    CHECK_EQ_STR(line(f, 0), "a[2Jb");
}

TEST(test_text_invalid_utf8) {
    spool_frame *f = screen(10, 1);
    spool_text(f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "a\xff" "b");
    CHECK_EQ_STR(line(f, 0), "a\xef\xbf\xbd" "b");
}

TEST(test_text_multiple_spaces_kept) {
    spool_frame *f = screen(10, 1);
    spool_text(f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "a  b");
    CHECK_EQ_STR(line(f, 0), "a  b");
}

TEST(test_text_style_applied) {
    spool_frame *f = screen(5, 1);
    spool_style s = SPOOL_STYLE_DEFAULT;
    s.attrs = SPOOL_BOLD;
    spool_text(f, rect(0, 0, 5, 1), s, SPOOL_ALIGN_LEFT, "hi");
    CHECK_EQ_INT(spool_frame_cell(f, 1, 0)->style.attrs, SPOOL_BOLD);
}

TEST(test_text_rect_above_frame) {
    spool_frame *f = screen(6, 2);
    /* Row 0 of the text is above the screen: rows must not shift up. */
    spool_text(f, rect(-1, -1, 6, 3), SPOOL_STYLE_DEFAULT, SPOOL_ALIGN_LEFT, "aa\nbb\ncc");
    CHECK_EQ_STR(line(f, 0), "b");
    CHECK_EQ_STR(line(f, 1), "c");
}

int main(void) {
    RUN(test_width);
    RUN(test_lines);
    RUN(test_text_left);
    RUN(test_text_center);
    RUN(test_text_right);
    RUN(test_text_long_word);
    RUN(test_text_wide_at_edge);
    RUN(test_text_clipped_rows);
    RUN(test_text_in_offset_rect);
    RUN(test_text_sanitized);
    RUN(test_text_invalid_utf8);
    RUN(test_text_multiple_spaces_kept);
    RUN(test_text_style_applied);
    RUN(test_text_rect_above_frame);
    spool__grid_free(&grid);
    return TEST_EXIT();
}
