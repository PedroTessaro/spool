#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

typedef struct {
    int count;
    int inits;
    int msgs;           /* messages received */
    int first_type;     /* type of the first message */
    int resizes;
    int last_w, last_h;
} Model;

static spool_cmd update(Model *m, spool_msg msg) {
    if (m->msgs++ == 0) m->first_type = (int)msg.type;
    switch (msg.type) {
    case SPOOL_MSG_INIT:
        m->inits++;
        break;
    case SPOOL_MSG_KEY:
        if (msg.key.code == SPOOL_KEY_UP) m->count++;
        if (msg.key.code == 'q') return spool_quit();
        break;
    case SPOOL_MSG_RESIZE:
        m->resizes++;
        m->last_w = msg.size.width;
        m->last_h = msg.size.height;
        break;
    default:
        break;
    }
    return SPOOL_NONE;
}

static void view(const Model *m, spool_frame *f) {
    spool_printf(f, 0, 0, "Count: %d", m->count);
}

SPOOL_DEFINE(Model, update, view)

static spool_headless *start(Model *m) {
    spool_program p = SPOOL_PROGRAM(m, update, view);
    return spool_headless_new(&p, 20, 3);
}

static const char *line0(spool_headless *h) {
    static char buf[128];
    spool_frame_line(spool_headless_frame(h), 0, buf, sizeof buf);
    return buf;
}

TEST(test_init_first) {
    Model m = {0};
    spool_headless *h = start(&m);
    CHECK_EQ_INT(m.first_type, SPOOL_MSG_INIT);
    CHECK_EQ_INT(m.inits, 1);
    CHECK_EQ_STR(line0(h), "Count: 0");
    CHECK(!spool_headless_quit_requested(h));
    spool_headless_free(h);
}

TEST(test_counter_keys) {
    Model m = {0};
    spool_headless *h = start(&m);
    spool_headless_send(h, spool_key_msg(SPOOL_KEY_UP, 0));
    spool_headless_send(h, spool_key_msg(SPOOL_KEY_UP, 0));
    CHECK_EQ_STR(line0(h), "Count: 2");
    spool_headless_free(h);
}

TEST(test_quit) {
    Model m = {0};
    spool_headless *h = start(&m);
    spool_headless_send(h, spool_key_msg('q', 0));
    CHECK(spool_headless_quit_requested(h));
    spool_headless_send(h, spool_key_msg(SPOOL_KEY_UP, 0)); /* ignored */
    CHECK_EQ_INT(m.count, 0);
    spool_headless_free(h);
}

TEST(test_resize_extremes) {
    Model m = {0};
    spool_headless *h = start(&m);
    spool_rect r;

    spool_headless_resize(h, 0, 0);
    CHECK_EQ_INT(m.last_w, 0);
    r = spool_frame_rect(spool_headless_frame(h));
    CHECK(r.w == 0 && r.h == 0);

    spool_headless_resize(h, 1, 1);
    CHECK_EQ_STR(line0(h), "C");

    spool_headless_resize(h, 200, 60);
    r = spool_frame_rect(spool_headless_frame(h));
    CHECK(r.w == 200 && r.h == 60);
    CHECK_EQ_INT(m.resizes, 4); /* initial size + 3 resizes */
    CHECK_EQ_INT(m.last_h, 60);
    CHECK_EQ_STR(line0(h), "Count: 0");

    spool_headless_resize(h, -5, -5); /* nonsense sizes are clamped to 0 */
    r = spool_frame_rect(spool_headless_frame(h));
    CHECK(r.w == 0 && r.h == 0);
    spool_headless_free(h);
}

TEST(test_initial_size) {
    /* Right after INIT the program learns the screen size. */
    Model m = {0};
    spool_headless *h = start(&m);
    CHECK_EQ_INT(m.resizes, 1);
    CHECK_EQ_INT(m.last_w, 20);
    CHECK_EQ_INT(m.last_h, 3);
    spool_headless_free(h);
}

TEST(test_resize_overflowing_size) {
    /* w * h overflows int (and size_t on 32-bit): treated as no memory,
     * the screen becomes 0x0 instead of corrupting the heap. */
    Model m = {0};
    spool_headless *h = start(&m);
    spool_rect r;
    spool_headless_resize(h, 2139423913, 239508194);
    r = spool_frame_rect(spool_headless_frame(h));
    CHECK(r.w == 0 && r.h == 0);
    spool_headless_resize(h, 70000, 70000);
    r = spool_frame_rect(spool_headless_frame(h));
    CHECK(r.w == 0 && r.h == 0);
    spool_headless_resize(h, 20, 3); /* and it recovers */
    CHECK_EQ_STR(line0(h), "Count: 0");
    spool_headless_free(h);
}

int main(void) {
    RUN(test_resize_overflowing_size);
    RUN(test_init_first);
    RUN(test_initial_size);
    RUN(test_counter_keys);
    RUN(test_quit);
    RUN(test_resize_extremes);
    return TEST_EXIT();
}
