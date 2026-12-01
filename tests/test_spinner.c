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

static spool_msg tick(int kind) {
    spool_msg m;
    memset(&m, 0, sizeof m);
    m.type = SPOOL_MSG_TICK;
    m.tick.kind = kind;
    return m;
}

TEST(test_start) {
    spool_spinner s = spool_spinner_make(7, SPOOL_SPINNER_DOTS);
    spool_cmd c = spool_spinner_start(&s);
    CHECK_EQ_INT(c.kind, SPOOL__CMD_TICK);
    CHECK_EQ_INT(c.ms, 80);
    CHECK_EQ_INT(c.tick_kind, 7);
    CHECK_EQ_INT(s.running, 1);
    CHECK_EQ_INT(s.pending, 1);
}

TEST(test_start_twice) {
    spool_spinner s = spool_spinner_make(7, SPOOL_SPINNER_DOTS);
    spool_spinner_start(&s);
    CHECK_EQ_INT(spool_spinner_start(&s).kind, SPOOL__CMD_NONE);
}

TEST(test_tick_advances) {
    spool_spinner s = spool_spinner_make(7, SPOOL_SPINNER_DOTS);
    spool_spinner_start(&s);
    CHECK_EQ_INT(spool_spinner_update(&s, tick(7)).kind, SPOOL__CMD_TICK);
    CHECK_EQ_INT(s.frame, 1);
    CHECK_EQ_INT(spool_spinner_update(&s, tick(8)).kind, SPOOL__CMD_NONE);
    CHECK_EQ_INT(s.frame, 1);
    CHECK_EQ_INT(spool_spinner_update(&s, spool_key_msg('x', 0)).kind, SPOOL__CMD_NONE);
}

TEST(test_frames_wrap) {
    spool_spinner s = spool_spinner_make(1, SPOOL_SPINNER_LINE);
    int i;
    spool_spinner_start(&s);
    for (i = 0; i < 4; i++) spool_spinner_update(&s, tick(1));
    CHECK_EQ_INT(s.frame, 0);
}

TEST(test_stop_restart) {
    spool_spinner s = spool_spinner_make(7, SPOOL_SPINNER_DOTS);
    spool_spinner_start(&s);
    spool_spinner_stop(&s);
    /* The old tick is still on its way: restarting must not add a second. */
    CHECK_EQ_INT(spool_spinner_start(&s).kind, SPOOL__CMD_NONE);
    CHECK_EQ_INT(spool_spinner_update(&s, tick(7)).kind, SPOOL__CMD_TICK);
    CHECK_EQ_INT(s.frame, 1);
    spool_spinner_stop(&s);
    CHECK_EQ_INT(spool_spinner_update(&s, tick(7)).kind, SPOOL__CMD_NONE);
    CHECK_EQ_INT(s.frame, 1);
    CHECK_EQ_INT(s.pending, 0);
    CHECK_EQ_INT(spool_spinner_start(&s).kind, SPOOL__CMD_TICK);
}

TEST(test_view) {
    spool_frame *f = screen(4, 1);
    spool_spinner s = spool_spinner_make(1, SPOOL_SPINNER_DOTS);
    spool_spinner_view(&s, f, 1, 0, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(spool_frame_cell(f, 1, 0)->text, "\xE2\xA0\x8B"); /* ⠋ */
    s = spool_spinner_make(1, SPOOL_SPINNER_LINE);
    s.frame = 2;
    spool_spinner_view(&s, f, 0, 0, SPOOL_STYLE_DEFAULT);
    CHECK_EQ_STR(spool_frame_cell(f, 0, 0)->text, "-");
    s = spool_spinner_make(1, SPOOL_SPINNER_CIRCLE);
    CHECK_EQ_INT(spool_spinner_start(&s).ms, 120);
}

TEST(test_bad_fields) {
    /* Out-of-range kind or frame must not read past the frame tables. */
    spool_frame *f = screen(4, 1);
    spool_spinner s = spool_spinner_make(1, (spool_spinner_kind)99);
    s.frame = 1000;
    spool_spinner_view(&s, f, 0, 0, SPOOL_STYLE_DEFAULT);
    spool_spinner_start(&s);
    spool_spinner_update(&s, tick(1));
    CHECK(s.frame >= 0 && s.frame < 10);
}

int main(void) {
    RUN(test_start);
    RUN(test_start_twice);
    RUN(test_tick_advances);
    RUN(test_frames_wrap);
    RUN(test_stop_restart);
    RUN(test_view);
    RUN(test_bad_fields);
    spool__grid_free(&grid);
    return TEST_EXIT();
}
