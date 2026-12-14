#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"
#include <limits.h>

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

static const char *const items[] = {
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j",
    "k", "l", "m", "n", "o", "p", "q", "r", "s", "t",
};

static int key(spool_list *l, uint32_t code) {
    return spool_list_update(l, spool_key_msg(code, 0));
}

TEST(test_make) {
    spool_list l = spool_list_make(items, 5);
    CHECK_EQ_INT(l.selected, 0);
    CHECK_EQ_INT(l.offset, 0);
    l = spool_list_make(NULL, 0);
    CHECK_EQ_INT(l.selected, -1);
}

TEST(test_up_down) {
    spool_list l = spool_list_make(items, 3);
    CHECK_EQ_INT(key(&l, SPOOL_KEY_DOWN), 1);
    CHECK_EQ_INT(l.selected, 1);
    key(&l, SPOOL_KEY_UP);
    CHECK_EQ_INT(l.selected, 0);
    CHECK_EQ_INT(key(&l, SPOOL_KEY_UP), 0);
    key(&l, SPOOL_KEY_DOWN);
    key(&l, SPOOL_KEY_DOWN);
    CHECK_EQ_INT(key(&l, SPOOL_KEY_DOWN), 0);
    CHECK_EQ_INT(l.selected, 2);
}

TEST(test_pages) {
    spool_list l = spool_list_make(items, 5);
    spool_list_set_height(&l, 3);
    key(&l, SPOOL_KEY_PAGE_DOWN);
    CHECK_EQ_INT(l.selected, 3);
    key(&l, SPOOL_KEY_PAGE_DOWN);
    CHECK_EQ_INT(l.selected, 4);
    key(&l, SPOOL_KEY_PAGE_UP);
    CHECK_EQ_INT(l.selected, 1);
    key(&l, SPOOL_KEY_END);
    CHECK_EQ_INT(l.selected, 4);
    key(&l, SPOOL_KEY_HOME);
    CHECK_EQ_INT(l.selected, 0);
}

TEST(test_default_height) {
    spool_list l = spool_list_make(items, 20);
    key(&l, SPOOL_KEY_PAGE_DOWN);
    CHECK_EQ_INT(l.selected, 10);
}

TEST(test_offset_sticky) {
    spool_list l = spool_list_make(items, 10);
    spool_list_set_height(&l, 3);
    key(&l, SPOOL_KEY_DOWN);
    key(&l, SPOOL_KEY_DOWN);
    key(&l, SPOOL_KEY_DOWN);
    CHECK_EQ_INT(l.selected, 3);
    CHECK_EQ_INT(l.offset, 1);
    key(&l, SPOOL_KEY_UP);
    CHECK_EQ_INT(l.selected, 2);
    CHECK_EQ_INT(l.offset, 1);
    key(&l, SPOOL_KEY_UP);
    key(&l, SPOOL_KEY_UP);
    CHECK_EQ_INT(l.selected, 0);
    CHECK_EQ_INT(l.offset, 0);
}

TEST(test_set_items_shrinks) {
    spool_list l = spool_list_make(items, 10);
    spool_list_set_height(&l, 3);
    key(&l, SPOOL_KEY_END);
    key(&l, SPOOL_KEY_UP);
    key(&l, SPOOL_KEY_UP);
    CHECK_EQ_INT(l.selected, 7);
    spool_list_set_items(&l, items, 3);
    CHECK_EQ_INT(l.selected, 2);
    CHECK(l.offset <= 2);
    spool_list_set_items(&l, NULL, 0);
    CHECK_EQ_INT(l.selected, -1);
}

TEST(test_view) {
    spool_frame *f = screen(6, 3);
    spool_list l = spool_list_make(items, 5);
    spool_style sel = SPOOL_STYLE_DEFAULT;
    sel.attrs = SPOOL_REVERSE;
    key(&l, SPOOL_KEY_DOWN);
    spool_list_view(&l, f, rect(0, 0, 6, 3), SPOOL_STYLE_DEFAULT, sel);
    CHECK_EQ_STR(line(f, 0), "a");
    CHECK_EQ_STR(line(f, 1), "b");
    CHECK_EQ_STR(line(f, 2), "c");
    CHECK_EQ_INT(spool_frame_cell(f, 5, 1)->style.attrs, SPOOL_REVERSE);
    CHECK_EQ_INT(spool_frame_cell(f, 5, 0)->style.attrs, 0);
}

TEST(test_view_stale_height) {
    spool_frame *f = screen(6, 2);
    spool_list l = spool_list_make(items, 5);
    spool_list_set_height(&l, 10);
    key(&l, SPOOL_KEY_END);
    spool_list_view(&l, f, rect(0, 0, 6, 2), SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "d");
    CHECK_EQ_STR(line(f, 1), "e");
}

TEST(test_view_garbage_state) {
    /* A list with fields poked from outside must still draw safely. */
    spool_frame *f = screen(6, 2);
    spool_list l = spool_list_make(items, 5);
    l.selected = 99;
    l.offset = -7;
    spool_list_view(&l, f, rect(0, 0, 6, 2), SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 1), "e");
}

TEST(test_view_empty) {
    spool_frame *f = screen(6, 2);
    spool_list l = spool_list_make(NULL, 0);
    spool_list_view(&l, f, rect(0, 0, 6, 2), SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "");
}

TEST(test_keys_ignored_when_empty) {
    spool_list l = spool_list_make(NULL, 0);
    CHECK_EQ_INT(key(&l, SPOOL_KEY_DOWN), 0);
    CHECK_EQ_INT(key(&l, SPOOL_KEY_END), 0);
    CHECK_EQ_INT(l.selected, -1);
}

TEST(test_huge_heights) {
    spool_frame *f = screen(6, 2);
    spool_list l = spool_list_make(items, 10);
    l.selected = 7;
    l.offset = 5;
    spool_list_set_height(&l, INT_MAX);
    CHECK_EQ_INT(l.offset, 0);
    l.offset = 3;
    spool_list_view(&l, f, rect(0, 0, 6, INT_MAX), SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "a");
}

static spool_msg click(int x, int y) {
    return spool_mouse_msg(x, y, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0);
}
static spool_msg wheel(int x, int y, int down) {
    return spool_mouse_msg(x, y, down ? SPOOL_MOUSE_WHEEL_DOWN : SPOOL_MOUSE_WHEEL_UP,
                           SPOOL_MOUSE_PRESS, 0);
}

TEST(test_mouse_click_selects) {
    spool_list l = spool_list_make(items, 10);
    spool_rect r = rect(2, 1, 6, 4);
    spool_list_set_height(&l, 4);
    CHECK_EQ_INT(spool_list_mouse(&l, r, click(3, 3)), 1);
    CHECK_EQ_INT(l.selected, 2);
    CHECK_EQ_INT(spool_list_mouse(&l, r, click(3, 3)), 1); /* same item: still handled */
    CHECK_EQ_INT(l.selected, 2);
}

TEST(test_mouse_click_scrolled_does_not_jump) {
    spool_list l = spool_list_make(items, 10);
    spool_rect r = rect(0, 0, 6, 4);
    spool_frame *f = screen(6, 4);
    spool_list_set_height(&l, 4);
    key(&l, SPOOL_KEY_END); /* rows show g..j */
    spool_list_view(&l, f, r, SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "g");
    CHECK_EQ_INT(spool_list_mouse(&l, r, click(0, 0)), 1);
    CHECK_EQ_INT(l.selected, 6);
    f = screen(6, 4);
    spool_list_view(&l, f, r, SPOOL_STYLE_DEFAULT, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "g"); /* the clicked row stays where it was */
}

TEST(test_mouse_ignored) {
    spool_list l = spool_list_make(items, 2);
    spool_list empty = spool_list_make(NULL, 0);
    spool_rect r = rect(0, 0, 6, 4);
    CHECK_EQ_INT(spool_list_mouse(&l, r, click(0, 3)), 0);  /* below the last item */
    CHECK_EQ_INT(spool_list_mouse(&l, r, click(6, 0)), 0);  /* outside */
    CHECK_EQ_INT(spool_list_mouse(&l, r, spool_mouse_msg(0, 1, SPOOL_MOUSE_RIGHT, SPOOL_MOUSE_PRESS, 0)), 0);
    CHECK_EQ_INT(spool_list_mouse(&l, r, spool_mouse_msg(0, 1, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_RELEASE, 0)), 0);
    CHECK_EQ_INT(spool_list_mouse(&l, r, spool_key_msg('x', 0)), 0);
    CHECK_EQ_INT(spool_list_mouse(&empty, r, click(0, 0)), 0);
    CHECK_EQ_INT(l.selected, 0);
}

TEST(test_mouse_wheel_moves_selection) {
    spool_list l = spool_list_make(items, 3);
    spool_rect r = rect(0, 0, 6, 4);
    CHECK_EQ_INT(spool_list_mouse(&l, r, wheel(1, 1, 1)), 1);
    CHECK_EQ_INT(l.selected, 1);
    CHECK_EQ_INT(spool_list_mouse(&l, r, wheel(1, 1, 0)), 1);
    CHECK_EQ_INT(spool_list_mouse(&l, r, wheel(1, 1, 0)), 1); /* at the top: stays */
    CHECK_EQ_INT(l.selected, 0);
    CHECK_EQ_INT(spool_list_mouse(&l, r, wheel(9, 9, 1)), 0); /* outside */
}

int main(void) {
    RUN(test_make);
    RUN(test_up_down);
    RUN(test_pages);
    RUN(test_default_height);
    RUN(test_offset_sticky);
    RUN(test_set_items_shrinks);
    RUN(test_view);
    RUN(test_view_stale_height);
    RUN(test_view_garbage_state);
    RUN(test_view_empty);
    RUN(test_keys_ignored_when_empty);
    RUN(test_huge_heights);
    spool__grid_free(&grid);
    RUN(test_mouse_click_selects);
    RUN(test_mouse_click_scrolled_does_not_jump);
    RUN(test_mouse_ignored);
    RUN(test_mouse_wheel_moves_selection);
    return TEST_EXIT();
}
