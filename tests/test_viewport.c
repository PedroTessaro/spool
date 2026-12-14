#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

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

static const char *five = "l1\nl2\nl3\nl4\nl5";

static int key(spool_viewport *v, uint32_t code) {
    return spool_viewport_update(v, spool_key_msg(code, 0));
}

static spool_viewport make(const char *text, int w, int h) {
    spool_viewport v = spool_viewport_make(text);
    spool_viewport_set_size(&v, w, h);
    return v;
}

TEST(test_scroll) {
    spool_viewport v = make(five, 10, 2);
    CHECK_EQ_INT(key(&v, SPOOL_KEY_UP), 0);
    CHECK_EQ_INT(key(&v, SPOOL_KEY_DOWN), 1);
    CHECK_EQ_INT(v.offset, 1);
    key(&v, SPOOL_KEY_END);
    CHECK_EQ_INT(v.offset, 3);
    CHECK_EQ_INT(key(&v, SPOOL_KEY_DOWN), 0);
    key(&v, SPOOL_KEY_HOME);
    CHECK_EQ_INT(v.offset, 0);
    key(&v, SPOOL_KEY_PAGE_DOWN);
    CHECK_EQ_INT(v.offset, 2);
    key(&v, SPOOL_KEY_PAGE_UP);
    CHECK_EQ_INT(v.offset, 0);
}

TEST(test_percent) {
    spool_viewport v = make(five, 10, 2), s = make("x", 10, 2);
    CHECK(spool_viewport_percent(&v) == 0.0);
    key(&v, SPOOL_KEY_DOWN);
    CHECK(spool_viewport_percent(&v) > 1.0 / 3 - 1e-9 && spool_viewport_percent(&v) < 1.0 / 3 + 1e-9);
    key(&v, SPOOL_KEY_END);
    CHECK(spool_viewport_percent(&v) == 1.0);
    CHECK(spool_viewport_percent(&s) == 1.0);
}

TEST(test_view) {
    spool_frame *f = screen(10, 2);
    spool_viewport v = make(five, 10, 2);
    key(&v, SPOOL_KEY_DOWN);
    spool_viewport_view(&v, f, rect(0, 0, 10, 2), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "l2");
    CHECK_EQ_STR(line(f, 1), "l3");
}

TEST(test_wrapping) {
    spool_frame *f = screen(3, 1);
    spool_viewport v = make("aaa bbb ccc", 3, 1);
    key(&v, SPOOL_KEY_END);
    CHECK_EQ_INT(v.offset, 2);
    spool_viewport_view(&v, f, rect(0, 0, 3, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "ccc");
}

TEST(test_view_stale_offset) {
    spool_frame *f = screen(10, 2);
    spool_viewport v = make(five, 10, 2);
    v.offset = 99;
    spool_viewport_view(&v, f, rect(0, 0, 10, 2), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "l4");
    CHECK_EQ_STR(line(f, 1), "l5");
    v.offset = -5;
    f = screen(10, 2);
    spool_viewport_view(&v, f, rect(0, 0, 10, 2), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "l1");
}

TEST(test_set_text_resets) {
    spool_viewport v = make(five, 10, 2);
    key(&v, SPOOL_KEY_END);
    spool_viewport_set_text(&v, "other");
    CHECK_EQ_INT(v.offset, 0);
}

TEST(test_resize_clamps) {
    spool_viewport v = make(five, 10, 2);
    key(&v, SPOOL_KEY_END);
    spool_viewport_set_size(&v, 10, 4);
    CHECK_EQ_INT(v.offset, 1);
}

TEST(test_zero_size) {
    spool_frame *f = screen(4, 2);
    spool_viewport v = make(five, 0, 0);
    CHECK_EQ_INT(key(&v, SPOOL_KEY_DOWN), 0);
    spool_viewport_view(&v, f, rect(0, 0, 0, 2), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "");
    v = spool_viewport_make(NULL);
    CHECK_EQ_INT(key(&v, SPOOL_KEY_DOWN), 0);
    spool_viewport_view(&v, f, rect(0, 0, 4, 2), SPOOL_STYLE_DEFAULT);
    CHECK(spool_viewport_percent(&v) == 1.0);
}

static spool_msg wheel(int x, int y, int down) {
    return spool_mouse_msg(x, y, down ? SPOOL_MOUSE_WHEEL_DOWN : SPOOL_MOUSE_WHEEL_UP,
                           SPOOL_MOUSE_PRESS, 0);
}

TEST(test_mouse_wheel_scrolls) {
    spool_viewport v = spool_viewport_make("1\n2\n3\n4\n5\n6\n7\n8\n9\n10");
    spool_rect r = rect(0, 0, 5, 3);
    spool_viewport_set_size(&v, 5, 3);
    CHECK_EQ_INT(spool_viewport_mouse(&v, r, wheel(0, 0, 1)), 1);
    CHECK_EQ_INT(v.offset, 3);
    spool_viewport_mouse(&v, r, wheel(0, 0, 1));
    CHECK_EQ_INT(spool_viewport_mouse(&v, r, wheel(4, 2, 1)), 1);
    CHECK_EQ_INT(v.offset, 7); /* clamped to the end */
    spool_viewport_mouse(&v, r, wheel(0, 0, 0));
    CHECK_EQ_INT(v.offset, 4);
}

TEST(test_mouse_viewport_ignored) {
    spool_viewport v = spool_viewport_make(five);
    spool_rect r = rect(0, 0, 5, 2);
    spool_viewport_set_size(&v, 5, 2);
    CHECK_EQ_INT(spool_viewport_mouse(&v, r, wheel(5, 0, 1)), 0); /* outside */
    CHECK_EQ_INT(spool_viewport_mouse(&v, r, spool_mouse_msg(0, 0, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0)), 0);
    CHECK_EQ_INT(spool_viewport_mouse(&v, r, spool_key_msg(SPOOL_KEY_DOWN, 0)), 0);
    CHECK_EQ_INT(v.offset, 0);
}

int main(void) {
    RUN(test_scroll);
    RUN(test_percent);
    RUN(test_view);
    RUN(test_wrapping);
    RUN(test_view_stale_offset);
    RUN(test_set_text_resets);
    RUN(test_resize_clamps);
    RUN(test_zero_size);
    spool__grid_free(&grid);
    RUN(test_mouse_wheel_scrolls);
    RUN(test_mouse_viewport_ignored);
    return TEST_EXIT();
}
