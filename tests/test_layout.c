#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"
#include <limits.h>

static spool_rect rect(int x, int y, int w, int h) {
    spool_rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

static int eq(spool_rect r, int x, int y, int w, int h) {
    if (r.x == x && r.y == y && r.w == w && r.h == h) return 1;
    printf("    got {%d, %d, %d, %d}, want {%d, %d, %d, %d}\n", r.x, r.y, r.w, r.h, x, y, w, h);
    return 0;
}

TEST(test_cut_top) {
    spool_rect r = rect(0, 0, 10, 5);
    CHECK(eq(spool_cut_top(&r, 2), 0, 0, 10, 2));
    CHECK(eq(r, 0, 2, 10, 3));
}

TEST(test_cut_bottom) {
    spool_rect r = rect(0, 0, 10, 5);
    CHECK(eq(spool_cut_bottom(&r, 1), 0, 4, 10, 1));
    CHECK(eq(r, 0, 0, 10, 4));
}

TEST(test_cut_left_right) {
    spool_rect r = rect(1, 1, 10, 3);
    CHECK(eq(spool_cut_left(&r, 3), 1, 1, 3, 3));
    CHECK(eq(r, 4, 1, 7, 3));
    CHECK(eq(spool_cut_right(&r, 2), 9, 1, 2, 3));
    CHECK(eq(r, 4, 1, 5, 3));
}

TEST(test_cut_clamps) {
    spool_rect r = rect(0, 0, 4, 4), r2 = rect(0, 0, 4, 4);
    CHECK(eq(spool_cut_top(&r, 10), 0, 0, 4, 4));
    CHECK(eq(r, 0, 4, 4, 0));
    CHECK(eq(spool_cut_left(&r2, -3), 0, 0, 0, 4));
    CHECK(eq(r2, 0, 0, 4, 4));
}

TEST(test_pct) {
    CHECK_EQ_INT(spool_pct(80, 25), 20);
    CHECK_EQ_INT(spool_pct(10, 33), 3);
    CHECK_EQ_INT(spool_pct(10, 150), 10);
    CHECK_EQ_INT(spool_pct(10, -5), 0);
    CHECK_EQ_INT(spool_pct(-4, 50), 0);
    CHECK_EQ_INT(spool_pct(INT_MAX, 100), INT_MAX);
}

TEST(test_split_cols) {
    spool_rect out[3];
    spool_split_cols(rect(0, 0, 10, 2), 3, out);
    CHECK(eq(out[0], 0, 0, 4, 2));
    CHECK(eq(out[1], 4, 0, 3, 2));
    CHECK(eq(out[2], 7, 0, 3, 2));
}

TEST(test_split_rows) {
    spool_rect out[2];
    spool_split_rows(rect(2, 1, 5, 7), 2, out);
    CHECK(eq(out[0], 2, 1, 5, 4));
    CHECK(eq(out[1], 2, 5, 5, 3));
}

TEST(test_split_more_parts_than_space) {
    spool_rect out[4];
    spool_split_cols(rect(0, 0, 2, 1), 4, out);
    CHECK_EQ_INT(out[0].w, 1);
    CHECK_EQ_INT(out[1].w, 1);
    CHECK_EQ_INT(out[2].w, 0);
    CHECK_EQ_INT(out[3].w, 0);
    CHECK_EQ_INT(out[2].x, 2);
}

TEST(test_split_zero) {
    spool_rect out = rect(9, 9, 9, 9);
    spool_split_rows(rect(0, 0, 5, 5), 0, &out);
    spool_split_cols(rect(0, 0, 5, 5), -1, &out);
    CHECK(eq(out, 9, 9, 9, 9));
}

TEST(test_pad) {
    CHECK(eq(spool_rect_pad(rect(0, 0, 10, 6), 1, 2, 3, 4), 4, 1, 4, 2));
    CHECK(eq(spool_rect_pad(rect(0, 0, 10, 6), -1, -2, -3, -4), 0, 0, 10, 6));
    spool_rect p = spool_rect_pad(rect(0, 0, 3, 3), 5, 5, 5, 5);
    CHECK_EQ_INT(p.w, 0);
    CHECK_EQ_INT(p.h, 0);
}

TEST(test_center) {
    CHECK(eq(spool_rect_center(rect(0, 0, 10, 5), 4, 2), 3, 1, 4, 2));
    CHECK(eq(spool_rect_center(rect(0, 0, 10, 5), 5, 2), 2, 1, 5, 2));
    CHECK(eq(spool_rect_center(rect(0, 0, 4, 4), 9, 9), 0, 0, 4, 4));
    CHECK(eq(spool_rect_center(rect(2, 2, 4, 4), -1, -1), 4, 4, 0, 0));
}

TEST(test_huge_values) {
    spool_rect r = rect(INT_MAX - 1, 0, 5, 5);
    spool_rect cut = spool_cut_left(&r, INT_MAX);
    CHECK_EQ_INT(cut.w, 5);
    CHECK_EQ_INT(r.w, 0);
    spool_rect p = spool_rect_pad(rect(0, 0, 5, 5), INT_MAX, INT_MAX, INT_MAX, INT_MAX);
    CHECK_EQ_INT(p.w, 0);
    CHECK_EQ_INT(p.h, 0);
    spool_rect c = spool_rect_center(rect(INT_MAX - 2, INT_MAX - 2, INT_MAX, INT_MAX), 1, 1);
    CHECK(c.w == 1 && c.h == 1);
}

int main(void) {
    RUN(test_cut_top);
    RUN(test_cut_bottom);
    RUN(test_cut_left_right);
    RUN(test_cut_clamps);
    RUN(test_pct);
    RUN(test_split_cols);
    RUN(test_split_rows);
    RUN(test_split_more_parts_than_space);
    RUN(test_split_zero);
    RUN(test_pad);
    RUN(test_center);
    RUN(test_huge_values);
    return TEST_EXIT();
}
