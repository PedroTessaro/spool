#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"
#include <limits.h>
#include <math.h>

static spool__grid grid;
static spool_frame frame;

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

static const char *cell(const spool_frame *f, int x) { return spool_frame_cell(f, x, 0)->text; }

static spool_style filled, empty;

static spool_frame *bar(double fraction, int flags) {
    spool_frame *f = screen(10, 1);
    spool_progress(f, rect(0, 0, 10, 1), fraction, filled, empty, flags);
    return f;
}

static int count_full(const spool_frame *f) {
    int x, n = 0;
    for (x = 0; x < 10; x++) n += strcmp(cell(f, x), "\xE2\x96\x88") == 0;
    return n;
}

TEST(test_half) {
    spool_frame *f = bar(0.5, 0);
    CHECK_EQ_INT(count_full(f), 5);
    CHECK_EQ_STR(cell(f, 4), "\xE2\x96\x88");
    CHECK_EQ_STR(cell(f, 5), " ");
    CHECK_EQ_INT(spool_frame_cell(f, 9, 0)->style.bg.index, 8);
}

TEST(test_partial) {
    spool_frame *f = bar(0.55, 0);
    const spool_cell *c = spool_frame_cell(f, 5, 0);
    CHECK_EQ_INT(count_full(f), 5);
    CHECK_EQ_STR(c->text, "\xE2\x96\x8C"); /* ▌ */
    CHECK_EQ_INT(c->style.fg.index, 2);
    CHECK_EQ_INT(c->style.bg.index, 8);
}

TEST(test_clamps) {
    CHECK_EQ_INT(count_full(bar(0, 0)), 0);
    CHECK_EQ_INT(count_full(bar(-1, 0)), 0);
    CHECK_EQ_INT(count_full(bar(2, 0)), 10);
    CHECK_EQ_INT(count_full(bar(NAN, 0)), 0);
}

TEST(test_ascii) {
    CHECK_EQ_STR(line(bar(0.5, SPOOL_PROGRESS_ASCII), 0), "#####-----");
}

TEST(test_percent) {
    CHECK_EQ_STR(line(bar(0.42, SPOOL_PROGRESS_PERCENT), 0), "\xE2\x96\x88\xE2\x96\x88     42%");
    CHECK_EQ_STR(line(bar(1.0, SPOOL_PROGRESS_PERCENT), 0),
                 "\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88 100%");
}

TEST(test_huge_rect) {
    spool_frame *f = screen(10, 1);
    spool_progress(f, rect(0, 0, INT_MAX, 1), 0.5, filled, empty, 0);
    CHECK_EQ_STR(cell(f, 9), "\xE2\x96\x88");
    spool_progress(f, rect(INT_MIN, 0, INT_MAX, 1), 1.0, filled, empty, SPOOL_PROGRESS_PERCENT);
    spool_progress(f, rect(0, 0, 0, 1), 0.5, filled, empty, SPOOL_PROGRESS_PERCENT);
}

int main(void) {
    filled = SPOOL_STYLE_DEFAULT;
    filled.fg = SPOOL_INDEX(2);
    empty = SPOOL_STYLE_DEFAULT;
    empty.bg = SPOOL_INDEX(8);
    RUN(test_half);
    RUN(test_partial);
    RUN(test_clamps);
    RUN(test_ascii);
    RUN(test_percent);
    RUN(test_huge_rect);
    spool__grid_free(&grid);
    return TEST_EXIT();
}
