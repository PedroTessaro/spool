/* Commands, ticks and user messages. Uses the base void* API on purpose. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

static int data_freed, user_freed, fn_ran;

static void count_data_free(void *p) { (void)p; data_freed++; }
static void count_user_free(void *p) { (void)p; user_freed++; }

static spool_msg make_42(void *data) {
    (void)data;
    fn_ran++;
    return spool_user_int(7, 42);
}
static spool_msg make_a(void *data) { (void)data; fn_ran++; return spool_user_int(1, 'A'); }
static spool_msg make_b(void *data) { (void)data; fn_ran++; return spool_user_int(1, 'B'); }
static spool_msg make_owned(void *data) {
    fn_ran++;
    return spool_user_msg(2, data, count_user_free);
}

typedef struct {
    int scenario;
    int64_t got;        /* last user int received */
    char seq[8];        /* order of received 'A'/'B' */
    int nseq;
    int ticks;
    int last_tick_kind;
    uint64_t last_tick_time;
    int user_msgs;
} M;

enum { S_FN, S_TICK, S_TICK_REPEAT, S_BATCH, S_UNDELIVERED, S_AFTER_QUIT, S_PLAIN, S_SEQUENCE,
       S_SEQUENCE_AFTER_QUIT, S_MOUSE, S_MOUSE_AFTER_QUIT };

static int dummy;

static spool_cmd upd(void *model, spool_msg msg) {
    M *m = (M *)model;
    if (msg.type == SPOOL_MSG_INIT) {
        switch (m->scenario) {
        case S_FN: return spool_cmd_fn(make_42, &dummy, count_data_free);
        case S_TICK: case S_TICK_REPEAT: return spool_tick(100, 7);
        case S_BATCH: return spool_batch(2, spool_cmd_fn(make_a, NULL, NULL),
                                         spool_cmd_fn(make_b, NULL, NULL));
        case S_UNDELIVERED: return spool_batch(2, spool_cmd_fn(make_owned, &dummy, NULL),
                                               spool_quit());
        case S_AFTER_QUIT: return spool_batch(2, spool_quit(),
                                              spool_cmd_fn(make_42, &dummy, count_data_free));
        case S_SEQUENCE: return spool_sequence(2, spool_cmd_fn(make_a, NULL, NULL),
                                               spool_cmd_fn(make_b, NULL, NULL));
        case S_SEQUENCE_AFTER_QUIT:
            return spool_batch(2, spool_quit(),
                               spool_sequence(2, spool_cmd_fn(make_42, &dummy, count_data_free),
                                              spool_cmd_fn(make_42, &dummy, count_data_free)));
        case S_MOUSE: return spool_batch(2, spool_mouse(SPOOL_MOUSE_CLICKS), spool_mouse(SPOOL_MOUSE_DRAG));
        case S_MOUSE_AFTER_QUIT: return spool_batch(2, spool_quit(), spool_mouse(SPOOL_MOUSE_ALL));
        default: return SPOOL_NONE;
        }
    }
    if (msg.type == SPOOL_MSG_USER) {
        m->user_msgs++;
        m->got = msg.user.i;
        if (msg.user.kind == 1 && m->nseq < 7) m->seq[m->nseq++] = (char)msg.user.i;
    }
    if (msg.type == SPOOL_MSG_TICK) {
        m->ticks++;
        m->last_tick_kind = msg.tick.kind;
        m->last_tick_time = msg.tick.time_ms;
        if (m->scenario == S_TICK_REPEAT) return spool_tick(100, 7);
    }
    return SPOOL_NONE;
}

static void vw(const void *model, spool_frame *f) { (void)model; (void)f; }

static spool_headless *start(M *m, int scenario) {
    spool_program p;
    memset(m, 0, sizeof *m);
    m->scenario = scenario;
    data_freed = user_freed = fn_ran = 0;
    p.model = m;
    p.update = upd;
    p.view = vw;
    return spool_headless_new(&p, 10, 2);
}

TEST(test_cmd_fn_delivers) {
    M m;
    spool_headless *h = start(&m, S_FN);
    CHECK_EQ_INT(m.got, 42);
    CHECK_EQ_INT(fn_ran, 1);
    CHECK_EQ_INT(data_freed, 1);
    spool_headless_free(h);
    CHECK_EQ_INT(data_freed, 1);
}

TEST(test_tick_once) {
    M m;
    spool_headless *h = start(&m, S_TICK);
    spool_headless_advance(h, 99);
    CHECK_EQ_INT(m.ticks, 0);
    spool_headless_advance(h, 1);
    CHECK_EQ_INT(m.ticks, 1);
    CHECK_EQ_INT(m.last_tick_kind, 7);
    CHECK_EQ_INT(m.last_tick_time, 100);
    spool_headless_advance(h, 1000);
    CHECK_EQ_INT(m.ticks, 1); /* fires once */
    spool_headless_free(h);
}

TEST(test_tick_rearm) {
    M m;
    spool_headless *h = start(&m, S_TICK_REPEAT);
    spool_headless_advance(h, 100);
    spool_headless_advance(h, 100);
    spool_headless_advance(h, 100);
    CHECK_EQ_INT(m.ticks, 3);
    CHECK_EQ_INT(m.last_tick_time, 300);
    spool_headless_free(h);
}

TEST(test_batch) {
    M m;
    spool_headless *h = start(&m, S_BATCH);
    CHECK_EQ_INT(m.nseq, 2);
    CHECK(m.seq[0] == 'A' && m.seq[1] == 'B');
    spool_headless_free(h);
}

TEST(test_user_msg_owned_after_delivery) {
    M m;
    spool_headless *h = start(&m, S_PLAIN);
    spool_headless_send(h, spool_user_msg(3, &dummy, count_user_free));
    CHECK_EQ_INT(m.user_msgs, 1);
    CHECK_EQ_INT(user_freed, 0); /* delivered: it's the program's now */
    spool_headless_free(h);
    CHECK_EQ_INT(user_freed, 0);
}

TEST(test_undelivered_freed) {
    M m;
    spool_headless *h = start(&m, S_UNDELIVERED);
    CHECK(spool_headless_quit_requested(h));
    CHECK_EQ_INT(fn_ran, 1);
    CHECK_EQ_INT(m.user_msgs, 0);
    spool_headless_free(h);
    CHECK_EQ_INT(user_freed, 1);
}

TEST(test_cmds_after_quit_discarded) {
    M m;
    spool_headless *h = start(&m, S_AFTER_QUIT);
    CHECK_EQ_INT(fn_ran, 0);
    CHECK_EQ_INT(data_freed, 1); /* never ran, but its data was freed */
    spool_headless_free(h);
    CHECK_EQ_INT(data_freed, 1);
}

TEST(test_send_after_quit_freed) {
    M m;
    spool_headless *h = start(&m, S_UNDELIVERED);
    spool_headless_send(h, spool_user_msg(3, &dummy, count_user_free));
    CHECK_EQ_INT(user_freed, 1);
    spool_headless_free(h);
    CHECK_EQ_INT(user_freed, 2);
}

TEST(test_user_value_constructors) {
    spool_msg a = spool_user_double(5, 2.5);
    spool_msg b = spool_user_msg(6, &dummy, NULL);
    CHECK_EQ_INT(a.type, SPOOL_MSG_USER);
    CHECK_EQ_INT(a.user.kind, 5);
    CHECK(a.user.d == 2.5);
    CHECK(b.user.ptr == &dummy);
    CHECK(b.user.free_fn == NULL);
}

TEST(test_sequence_headless_order) {
    M m;
    spool_headless *h = start(&m, S_SEQUENCE);
    CHECK_EQ_INT(m.nseq, 2);
    CHECK(m.seq[0] == 'A' && m.seq[1] == 'B');
    spool_headless_free(h);
}

TEST(test_sequence_discard_frees) {
    M m;
    spool_headless *h = start(&m, S_SEQUENCE_AFTER_QUIT);
    CHECK_EQ_INT(fn_ran, 0);
    CHECK_EQ_INT(data_freed, 2);
    spool_headless_free(h);
}

TEST(test_mouse_mode_headless) {
    M m;
    spool_headless *h = start(&m, S_PLAIN);
    CHECK_EQ_INT(spool_headless_mouse(h), SPOOL_MOUSE_OFF);
    spool_headless_free(h);
    h = start(&m, S_MOUSE);
    CHECK_EQ_INT(spool_headless_mouse(h), SPOOL_MOUSE_DRAG); /* the last one wins */
    spool_headless_free(h);
    h = start(&m, S_MOUSE_AFTER_QUIT);
    CHECK_EQ_INT(spool_headless_mouse(h), SPOOL_MOUSE_OFF);
    spool_headless_free(h);
}

TEST(test_mouse_mode_out_of_range) {
    spool_cmd c = spool_mouse((spool_mouse_mode)42);
    spool_cmd d = spool_mouse((spool_mouse_mode)-1);
    CHECK_EQ_INT(c.kind, SPOOL__CMD_MOUSE);
    CHECK_EQ_INT(c.tick_kind, SPOOL_MOUSE_ALL);
    CHECK_EQ_INT(d.tick_kind, SPOOL_MOUSE_OFF);
}

/* ---- the engine's submit hook (what spool_run uses for threads) ---------- */

static int hooked_fn, hooked_seq, refuse, refuse_seq;
static spool_cmd kept[8];
static int nkept;

static int fake_submit(void *ctx, spool_cmd *c) {
    (void)ctx;
    if (refuse) return -1;
    if (refuse == 0 && refuse_seq && c->kind == SPOOL__CMD_SEQUENCE) return -1;
    if (c->kind == SPOOL__CMD_FN) hooked_fn++;
    if (c->kind == SPOOL__CMD_SEQUENCE) hooked_seq++;
    if (nkept < 8) kept[nkept++] = *c;
    return 0;
}

static void engine_start(spool__engine *e, M *m) {
    spool_program p;
    memset(m, 0, sizeof *m);
    m->scenario = S_PLAIN;
    p.model = m;
    p.update = upd;
    p.view = vw;
    spool__engine_init(e, &p, 10, 2);
    spool__engine_step(e, 0);
    e->submit = fake_submit;
    hooked_fn = hooked_seq = refuse = refuse_seq = nkept = 0;
    data_freed = fn_ran = 0;
}

static void engine_end(spool__engine *e) {
    int i;
    for (i = 0; i < nkept; i++) spool__cmd_discard(&kept[i]);
    spool__engine_destroy(e);
}

TEST(test_engine_submit_hook) {
    spool__engine e;
    M m;
    spool_cmd c;
    engine_start(&e, &m);
    c = spool_cmd_fn(make_42, &dummy, count_data_free);
    spool__engine_run_cmd(&e, &c);
    c = spool_sequence(2, spool_cmd_fn(make_a, NULL, NULL), spool_cmd_fn(make_b, NULL, NULL));
    spool__engine_run_cmd(&e, &c);
    c = spool_batch(3, spool_cmd_fn(make_a, NULL, NULL), spool_tick(10, 3),
                    spool_cmd_fn(make_b, NULL, NULL));
    spool__engine_run_cmd(&e, &c);
    CHECK_EQ_INT(hooked_fn, 3);
    CHECK_EQ_INT(hooked_seq, 1);
    CHECK_EQ_INT(fn_ran, 0);   /* the hook took them: nothing ran inline */
    CHECK_EQ_INT((int)e.ntimers, 1);
    c = spool_quit();
    spool__engine_run_cmd(&e, &c);
    CHECK(e.quit);
    engine_end(&e);
    CHECK_EQ_INT(data_freed, 1);
}

TEST(test_engine_submit_refused) {
    spool__engine e;
    M m;
    spool_cmd c;
    engine_start(&e, &m);
    refuse = 1;
    c = spool_cmd_fn(make_42, &dummy, count_data_free);
    spool__engine_run_cmd(&e, &c);
    CHECK_EQ_INT(fn_ran, 1);
    CHECK_EQ_INT(data_freed, 1);
    spool__engine_step(&e, 0);
    CHECK_EQ_INT(m.got, 42);
    engine_end(&e);
}

TEST(test_engine_deliver) {
    spool__engine e;
    M m;
    spool__result r;
    engine_start(&e, &m);
    memset(&r, 0, sizeof r);
    r.msg = spool_user_int(7, 5);
    spool__engine_deliver(&e, &r, 0);
    spool__engine_step(&e, 0);
    CHECK_EQ_INT(m.got, 5);
    memset(&r, 0, sizeof r);
    r.is_cmd = 1;
    r.cmd = spool_tick(10, 4);
    spool__engine_deliver(&e, &r, 0);
    CHECK_EQ_INT((int)e.ntimers, 1);
    engine_end(&e);
}

/* A sequence the hook refused runs here, in order: its functions must not
 * be handed to the hook one by one, or they could run out of order. */
TEST(test_refused_sequence_stays_in_order) {
    spool__engine e;
    M m;
    spool_cmd c;
    engine_start(&e, &m);
    m.scenario = S_SEQUENCE;
    refuse_seq = 1;
    c = spool_sequence(2, spool_cmd_fn(make_a, NULL, NULL), spool_cmd_fn(make_b, NULL, NULL));
    spool__engine_run_cmd(&e, &c);
    CHECK_EQ_INT(hooked_fn, 0);
    CHECK_EQ_INT(fn_ran, 2);
    spool__engine_step(&e, 0);
    CHECK(m.nseq == 2 && m.seq[0] == 'A' && m.seq[1] == 'B');
    engine_end(&e);
}

/* A tick sent back by a worker is scheduled from the time it arrives, not
 * from the last time the engine stepped. */
TEST(test_engine_deliver_tick_uses_arrival_time) {
    spool__engine e;
    M m;
    spool__result r;
    engine_start(&e, &m);
    memset(&r, 0, sizeof r);
    r.is_cmd = 1;
    r.cmd = spool_tick(10, 4);
    spool__engine_deliver(&e, &r, 1000);
    CHECK_EQ_INT((int)e.ntimers, 1);
    CHECK_EQ_INT((int)e.timers[0].due, 1010);
    engine_end(&e);
}

int main(void) {
    RUN(test_cmd_fn_delivers);
    RUN(test_tick_once);
    RUN(test_tick_rearm);
    RUN(test_batch);
    RUN(test_user_msg_owned_after_delivery);
    RUN(test_undelivered_freed);
    RUN(test_cmds_after_quit_discarded);
    RUN(test_send_after_quit_freed);
    RUN(test_user_value_constructors);
    RUN(test_sequence_headless_order);
    RUN(test_sequence_discard_frees);
    RUN(test_engine_submit_hook);
    RUN(test_engine_submit_refused);
    RUN(test_engine_deliver);
    RUN(test_engine_deliver_tick_uses_arrival_time);
    RUN(test_refused_sequence_stays_in_order);
    RUN(test_mouse_mode_headless);
    RUN(test_mouse_mode_out_of_range);
    return TEST_EXIT();
}
