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

static spool_msg k(uint32_t code) { return spool_key_msg(code, 0); }
static spool_msg ctrl(uint32_t c) { return spool_key_msg(c, SPOOL_MOD_CTRL); }

static int reversed(const spool_frame *f, int x) {
    return (spool_frame_cell(f, x, 0)->style.attrs & SPOOL_REVERSE) != 0;
}

/* A focused input over buf, with text already in it. */
static spool_input focused(char *buf, size_t cap, const char *text) {
    spool_input in = spool_input_make(buf, cap);
    spool_input_set(&in, text);
    in.focused = 1;
    return in;
}

TEST(test_make_keeps_text) {
    char b[16] = "hi";
    spool_input in = spool_input_make(b, sizeof b);
    CHECK_EQ_INT(in.len, 2);
    CHECK_EQ_INT(in.cursor, 2);
}

TEST(test_make_terminates) {
    char b[4] = {'a', 'b', 'c', 'd'};
    char z = 'z';
    spool_input in = spool_input_make(b, sizeof b);
    CHECK_EQ_INT(b[3], 0);
    CHECK_EQ_INT(in.len, 3);
    in = spool_input_make(&z, 0);
    CHECK_EQ_INT(in.len, 0);
    CHECK_EQ_INT(z, 'z');
}

TEST(test_insert) {
    char b[16];
    spool_input in = focused(b, sizeof b, "");
    CHECK_EQ_INT(spool_input_update(&in, k('a')), 1);
    CHECK_EQ_INT(spool_input_update(&in, k('b')), 1);
    CHECK_EQ_STR(b, "ab");
    CHECK_EQ_INT(in.cursor, 2);
}

TEST(test_insert_utf8) {
    char b[16];
    spool_input in = focused(b, sizeof b, "");
    spool_input_update(&in, k(0xE9));
    CHECK_EQ_STR(b, "\xc3\xa9");
    CHECK_EQ_INT(in.len, 2);
}

TEST(test_unfocused_ignores) {
    char b[16] = "";
    spool_input in = spool_input_make(b, sizeof b);
    CHECK_EQ_INT(spool_input_update(&in, k('a')), 0);
    CHECK_EQ_STR(b, "");
}

TEST(test_full_buffer) {
    char b[3], c[3];
    spool_input in = focused(b, sizeof b, ""), in2 = focused(c, sizeof c, "a");
    CHECK_EQ_INT(spool_input_update(&in, k('a')), 1);
    CHECK_EQ_INT(spool_input_update(&in, k('b')), 1);
    CHECK_EQ_INT(spool_input_update(&in, k('c')), 0);
    CHECK_EQ_STR(b, "ab");
    CHECK_EQ_INT(spool_input_update(&in2, k(0xE9)), 0);
    CHECK_EQ_STR(c, "a");
}

TEST(test_cursor_moves) {
    char b[16];
    spool_input in = focused(b, sizeof b, "abc");
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    spool_input_update(&in, k('X'));
    CHECK_EQ_STR(b, "aXbc");
    spool_input_update(&in, k(SPOOL_KEY_HOME));
    CHECK_EQ_INT(in.cursor, 0);
    CHECK_EQ_INT(spool_input_update(&in, k(SPOOL_KEY_LEFT)), 0);
    spool_input_update(&in, k(SPOOL_KEY_END));
    CHECK_EQ_INT(in.cursor, 4);
    spool_input_update(&in, ctrl('a'));
    CHECK_EQ_INT(in.cursor, 0);
    spool_input_update(&in, ctrl('e'));
    CHECK_EQ_INT(in.cursor, 4);
}

TEST(test_backspace_delete) {
    char b[16];
    spool_input in = focused(b, sizeof b, "abc");
    spool_input_update(&in, k(SPOOL_KEY_BACKSPACE));
    CHECK_EQ_STR(b, "ab");
    spool_input_update(&in, k(SPOOL_KEY_HOME));
    spool_input_update(&in, k(SPOOL_KEY_DELETE));
    CHECK_EQ_STR(b, "b");
    spool_input_update(&in, k(SPOOL_KEY_HOME));
    CHECK_EQ_INT(spool_input_update(&in, k(SPOOL_KEY_BACKSPACE)), 0);
}

TEST(test_combining_moves_together) {
    char b[16];
    spool_input in = focused(b, sizeof b, "e\xcc\x81x");
    spool_input_update(&in, k(SPOOL_KEY_END));
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    CHECK_EQ_INT(in.cursor, 3);
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    CHECK_EQ_INT(in.cursor, 0);
    spool_input_update(&in, k(SPOOL_KEY_DELETE));
    CHECK_EQ_STR(b, "x");
}

TEST(test_kills) {
    char b[32];
    spool_input in = focused(b, sizeof b, "hello world");
    spool_input_update(&in, ctrl('w'));
    CHECK_EQ_STR(b, "hello ");
    spool_input_update(&in, ctrl('w'));
    CHECK_EQ_STR(b, "");
    spool_input_set(&in, "abc");
    spool_input_update(&in, k(SPOOL_KEY_HOME));
    spool_input_update(&in, ctrl('k'));
    CHECK_EQ_STR(b, "");
    spool_input_set(&in, "abc");
    spool_input_update(&in, ctrl('u'));
    CHECK_EQ_STR(b, "");
    CHECK_EQ_INT(in.cursor, 0);
}

TEST(test_mods_not_inserted) {
    char b[16];
    spool_input in = focused(b, sizeof b, "ab");
    CHECK_EQ_INT(spool_input_update(&in, spool_key_msg('x', SPOOL_MOD_ALT)), 0);
    spool_input_update(&in, ctrl('a'));
    CHECK_EQ_STR(b, "ab");
}

TEST(test_set_truncates) {
    char b[4], c[3];
    spool_input in = focused(b, sizeof b, "abcdef");
    spool_input in2 = focused(c, sizeof c, "a\xc3\xa9");
    CHECK_EQ_STR(b, "abc");
    CHECK_EQ_INT(in.cursor, 3);
    CHECK_EQ_STR(c, "a");
    CHECK_EQ_INT(in2.len, 1);
}

TEST(test_view_text_and_cursor) {
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "hi");
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "hi");
    CHECK(reversed(f, 2));
    CHECK(!reversed(f, 1));
}

TEST(test_view_placeholder) {
    char b[16] = "";
    spool_frame *f = screen(10, 1);
    spool_input in = spool_input_make(b, sizeof b);
    in.placeholder = "Name";
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "Name");
    CHECK(spool_frame_cell(f, 1, 0)->style.attrs & SPOOL_DIM);
    in.focused = 1;
    f = screen(10, 1);
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    CHECK(reversed(f, 0));
}

TEST(test_view_mask) {
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "abc");
    in.mask = '*';
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "***");
}

TEST(test_view_scrolls) {
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "abcdefgh");
    spool_input_view(&in, f, rect(0, 0, 5, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "efgh");
    CHECK(reversed(f, 4));
}

TEST(test_view_scroll_wide) {
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "日本語");
    spool_input_view(&in, f, rect(0, 0, 4, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "語");
}

TEST(test_view_unfocused_no_cursor) {
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "hi");
    int x;
    in.focused = 0;
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    for (x = 0; x < 10; x++) CHECK(!reversed(f, x));
}

TEST(test_fields_set_by_hand) {
    /* Resetting a form by hand must not hang or write out of bounds. */
    char b[16];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "abc");
    in.cursor = 10;
    spool_input_view(&in, f, rect(0, 0, 10, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "abc");
    spool_input_update(&in, ctrl('u'));
    CHECK_EQ_STR(b, "");

    spool_input_set(&in, "abc");
    b[0] = '\0';
    in.len = 0;
    spool_input_update(&in, k('x'));
    CHECK_EQ_STR(b, "x");
    CHECK_EQ_INT(in.cursor, 1);

    spool_input_set(&in, "e\xcc\x81");
    in.cursor = 2; /* inside the mark's bytes */
    spool_input_update(&in, k('z'));
    CHECK_EQ_STR(b, "ze\xcc\x81");
}

TEST(test_view_cursor_on_wide_at_edge) {
    char b[32];
    spool_frame *f = screen(10, 1);
    spool_input in = focused(b, sizeof b, "\xe4\xb8\x80\xe4\xba\x8c\xe4\xb8\x89"
                                          "\xe5\x9b\x9b\xe4\xba\x94\xe5\x85\xad"); /* 一二三四五六 */
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    spool_input_view(&in, f, rect(0, 0, 5, 1), SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(line(f, 0), "\xe4\xba\x94\xe5\x85\xad"); /* 五六 */
    CHECK(reversed(f, 2));
}

static spool_msg click(int x, int y) {
    return spool_mouse_msg(x, y, SPOOL_MOUSE_LEFT, SPOOL_MOUSE_PRESS, 0);
}

TEST(test_mouse_click_moves_cursor) {
    char b[32];
    spool_input in = focused(b, sizeof b, "hello");
    spool_rect r = rect(3, 2, 10, 1);
    CHECK_EQ_INT(spool_input_mouse(&in, r, click(5, 2)), 1);
    CHECK_EQ_INT(in.cursor, 2);
    CHECK_EQ_INT(spool_input_mouse(&in, r, click(12, 2)), 1); /* past the end */
    CHECK_EQ_INT(in.cursor, 5);
    CHECK_EQ_INT(in.focused, 1);
}

TEST(test_mouse_click_scrolled) {
    char b[32];
    spool_input in = focused(b, sizeof b, "abcdefghij"); /* cursor at the end */
    spool_rect r = rect(0, 0, 5, 1);                     /* shows "ghij" + cursor */
    CHECK_EQ_INT(spool_input_mouse(&in, r, click(0, 0)), 1);
    CHECK_EQ_INT(in.cursor, 6);
}

TEST(test_mouse_click_wide) {
    char b[32];
    spool_input in = focused(b, sizeof b, "a\xE6\x97\xA5\xE6\x9C\xAC"); /* a + two wide */
    spool_rect r = rect(0, 0, 10, 1);
    spool_input_mouse(&in, r, click(2, 0)); /* right half of the first wide char */
    CHECK_EQ_INT(in.cursor, 1);
    spool_input_mouse(&in, r, click(3, 0));
    CHECK_EQ_INT(in.cursor, 4);
}

TEST(test_mouse_input_ignored) {
    char b[32], b2[8];
    spool_input in = focused(b, sizeof b, "hello");
    spool_input empty = focused(b2, sizeof b2, "");
    spool_rect r = rect(0, 0, 10, 1);
    CHECK_EQ_INT(spool_input_mouse(&in, r, click(2, 1)), 0); /* the row below */
    CHECK_EQ_INT(spool_input_mouse(&in, r, spool_mouse_msg(2, 0, SPOOL_MOUSE_RIGHT, SPOOL_MOUSE_PRESS, 0)), 0);
    CHECK_EQ_INT(in.cursor, 5);
    CHECK_EQ_INT(spool_input_mouse(&empty, r, click(4, 0)), 1);
    CHECK_EQ_INT(empty.cursor, 0);
}

/* Draws the field 10 wide and returns what it shows. */
static const char *shown(const spool_input *in, int w) {
    spool_frame *f = screen(w, 1);
    spool_input_view(in, f, rect(0, 0, w, 1), SPOOL_STYLE_DEFAULT);
    return line(f, 0);
}

TEST(test_click_does_not_scroll) {
    char b[32];
    spool_input in = focused(b, sizeof b, "abcdefghijklmnopqrstuvwxyz");
    spool_rect r = rect(0, 0, 10, 1);
    CHECK_EQ_STR(shown(&in, 10), "rstuvwxyz");
    CHECK_EQ_INT(spool_input_mouse(&in, r, click(0, 0)), 1);
    CHECK_EQ_INT(in.cursor, 17); /* 'r' */
    CHECK_EQ_STR(shown(&in, 10), "rstuvwxyz"); /* the text stays under the pointer */
    spool_input_mouse(&in, r, click(0, 0));
    CHECK_EQ_INT(in.cursor, 17); /* same spot, same character */
    spool_input_mouse(&in, r, click(4, 0));
    CHECK_EQ_INT(in.cursor, 21);
    CHECK_EQ_STR(shown(&in, 10), "rstuvwxyz");
}

TEST(test_keys_scroll_only_as_needed) {
    char b[32];
    spool_input in = focused(b, sizeof b, "abcdefghijklmnopqrstuvwxyz");
    spool_input_set_width(&in, 10);
    spool_input_mouse(&in, rect(0, 0, 10, 1), click(0, 0)); /* cursor on 'r' */
    spool_input_update(&in, k(SPOOL_KEY_LEFT));
    CHECK_EQ_STR(shown(&in, 10), "qrstuvwxyz"); /* one step, not a jump */
    spool_input_update(&in, k(SPOOL_KEY_RIGHT));
    spool_input_update(&in, k(SPOOL_KEY_RIGHT));
    CHECK_EQ_STR(shown(&in, 10), "qrstuvwxyz"); /* still visible: no scroll */
    spool_input_update(&in, k(SPOOL_KEY_END));
    CHECK_EQ_STR(shown(&in, 10), "rstuvwxyz");
    spool_input_update(&in, k(SPOOL_KEY_HOME));
    CHECK_EQ_STR(shown(&in, 10), "abcdefghij");
}

TEST(test_scroll_pulls_back_when_text_shrinks) {
    char b[32];
    spool_input in = focused(b, sizeof b, "abcdefghijklmnopqrstuvwxyz");
    spool_input_set_width(&in, 10);
    spool_input_update(&in, k(SPOOL_KEY_END));
    spool_input_update(&in, ctrl('u')); /* erase everything before the cursor */
    CHECK_EQ_INT(in.len, 0);
    spool_input_set(&in, "abc");
    CHECK_EQ_STR(shown(&in, 10), "abc");
}

int main(void) {
    RUN(test_make_keeps_text);
    RUN(test_make_terminates);
    RUN(test_insert);
    RUN(test_insert_utf8);
    RUN(test_unfocused_ignores);
    RUN(test_full_buffer);
    RUN(test_cursor_moves);
    RUN(test_backspace_delete);
    RUN(test_combining_moves_together);
    RUN(test_kills);
    RUN(test_mods_not_inserted);
    RUN(test_set_truncates);
    RUN(test_view_text_and_cursor);
    RUN(test_view_placeholder);
    RUN(test_view_mask);
    RUN(test_view_scrolls);
    RUN(test_view_scroll_wide);
    RUN(test_view_unfocused_no_cursor);
    RUN(test_fields_set_by_hand);
    RUN(test_view_cursor_on_wide_at_edge);
    spool__grid_free(&grid);
    RUN(test_mouse_click_moves_cursor);
    RUN(test_mouse_click_scrolled);
    RUN(test_mouse_click_wide);
    RUN(test_mouse_input_ignored);
    RUN(test_click_does_not_scroll);
    RUN(test_keys_scroll_only_as_needed);
    RUN(test_scroll_pulls_back_when_text_shrinks);
    return TEST_EXIT();
}
