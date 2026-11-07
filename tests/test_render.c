#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

static spool__grid prev, next;
static spool__buf out;

static void setup(int w, int h) {
    spool__grid_free(&prev);
    spool__grid_free(&next);
    spool__grid_init(&prev, w, h);
    spool__grid_init(&next, w, h);
    out.len = 0;
}

/* Renders the diff and returns it as a NUL-terminated string. */
static const char *render(int full) {
    out.len = 0;
    spool__render(full ? NULL : &prev, &next, full, &out, SPOOL_COLORS_TRUE);
    spool__buf_append(&out, "", 1);
    out.len--;
    return out.data ? out.data : "";
}

static spool_frame next_frame(void) { return spool__frame_of(&next); }

static int count_char(const char *s, char c) {
    int n = 0;
    for (; *s; s++) n += (*s == c);
    return n;
}

TEST(test_render_identical) {
    setup(5, 2);
    render(0);
    CHECK_EQ_INT(out.len, 0);
}

TEST(test_render_single_cell) {
    spool_frame f;
    setup(5, 2);
    f = next_frame();
    spool_print(&f, 3, 1, "X");
    CHECK(strstr(render(0), "\x1b[2;4H\x1b[0mX") != NULL);
    CHECK(strncmp(out.data, "\x1b[?2026h", 8) == 0);
    CHECK(strstr(out.data, "\x1b[0m\x1b[?2026l") != NULL);
}

TEST(test_render_contiguous) {
    spool_frame f;
    setup(5, 2);
    f = next_frame();
    spool_print(&f, 0, 0, "ab");
    CHECK(strstr(render(0), "\x1b[1;1H\x1b[0mab") != NULL);
    CHECK_EQ_INT(count_char(out.data, 'H'), 1); /* one cursor move only */
}

TEST(test_render_two_runs) {
    spool_frame f;
    setup(6, 1);
    f = next_frame();
    spool_print(&f, 0, 0, "a");
    spool_print(&f, 3, 0, "b");
    render(0);
    CHECK(strstr(out.data, "\x1b[1;1H\x1b[0ma") != NULL);
    CHECK(strstr(out.data, "\x1b[1;4Hb") != NULL); /* same style: no new SGR */
}

TEST(test_render_style_change) {
    spool_frame f;
    spool_style s = SPOOL_STYLE_DEFAULT;
    setup(5, 1);
    f = next_frame();
    s.attrs = SPOOL_BOLD;
    spool_print_styled(&f, 0, 0, s, "B");
    spool_print(&f, 1, 0, "n");
    render(0);
    CHECK(strstr(out.data, "\x1b[0;1mB\x1b[0mn") != NULL);
}

TEST(test_render_full) {
    setup(3, 2);
    CHECK(strncmp(render(1), "\x1b[?2026h\x1b[H", 11) == 0);
    /* every cell is written: 6 blanks */
    CHECK_EQ_INT(count_char(out.data, ' '), 6);
}

TEST(test_render_size_change_is_full) {
    setup(3, 2);
    spool__grid_resize(&next, 4, 2);
    out.len = 0;
    spool__render(&prev, &next, 0, &out, SPOOL_COLORS_TRUE);
    spool__buf_append(&out, "", 1);
    CHECK(strncmp(out.data, "\x1b[?2026h\x1b[H", 11) == 0);
}

TEST(test_render_wide) {
    spool_frame f;
    setup(5, 1);
    f = next_frame();
    spool_print(&f, 0, 0, "\xE4\xB8\xAD" "x");
    render(0);
    /* the wide char moves the cursor 2 columns: no move needed before x */
    CHECK(strstr(out.data, "\x1b[1;1H\x1b[0m\xE4\xB8\xAD" "x") != NULL);
}

TEST(test_render_wide_replaced) {
    spool_frame f;
    setup(5, 1);
    f = spool__frame_of(&prev);
    spool_print(&f, 0, 0, "\xE4\xB8\xAD");
    f = next_frame();
    spool_print(&f, 0, 0, "xy");
    CHECK(strstr(render(0), "xy") != NULL);
}

int main(void) {
    RUN(test_render_identical);
    RUN(test_render_single_cell);
    RUN(test_render_contiguous);
    RUN(test_render_two_runs);
    RUN(test_render_style_change);
    RUN(test_render_full);
    RUN(test_render_size_change_is_full);
    RUN(test_render_wide);
    RUN(test_render_wide_replaced);
    spool__grid_free(&prev);
    spool__grid_free(&next);
    spool__buf_free(&out);
    return TEST_EXIT();
}
