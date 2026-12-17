/* Worker pool tests. Every wait has a timeout, so a bug makes a test fail
 * instead of hanging the suite. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

/* ---- helpers --------------------------------------------------------------- */

static spool__mutex counter_lock;
static int frees, wakes, started, saw_all, saw_cancel;

static void count_free(void *p) {
    (void)p;
    spool__mutex_lock(&counter_lock);
    frees++;
    spool__mutex_unlock(&counter_lock);
}

static void count_wake(void *ctx) {
    (void)ctx;
    spool__mutex_lock(&counter_lock);
    wakes++;
    spool__mutex_unlock(&counter_lock);
}

static int read_counter(int *c) {
    int v;
    spool__mutex_lock(&counter_lock);
    v = *c;
    spool__mutex_unlock(&counter_lock);
    return v;
}

static void reset(void) { frees = wakes = started = saw_all = saw_cancel = 0; }

static spool_msg return_seven(void *data) {
    (void)data;
    return spool_user_int(0, 7);
}

static spool_msg return_value(void *data) { return spool_user_int(0, (int64_t)(size_t)data); }

/* Waits (up to 1 s) until all three jobs have started: only possible if they
 * really run at the same time. */
static spool_msg meet_others(void *data) {
    int i, all = 0;
    (void)data;
    spool__mutex_lock(&counter_lock);
    started++;
    spool__mutex_unlock(&counter_lock);
    for (i = 0; i < 100 && !all; i++) {
        all = read_counter(&started) >= 3;
        if (!all) spool__sleep_ms(10);
    }
    return spool_user_int(0, all);
}

static spool_msg sleep_then_one(void *data) {
    (void)data;
    spool__sleep_ms(50);
    return spool_user_int(0, 1);
}

static spool_msg wait_for_cancel(void *data) {
    int i;
    (void)data;
    for (i = 0; i < 200; i++) {
        if (spool_cancelled()) {
            spool__mutex_lock(&counter_lock);
            saw_cancel = 1;
            spool__mutex_unlock(&counter_lock);
            break;
        }
        spool__sleep_ms(10);
    }
    return spool_user_int(0, 0);
}

static spool_msg must_not_run(void *data) {
    (void)data;
    spool__mutex_lock(&counter_lock);
    started = 99;
    spool__mutex_unlock(&counter_lock);
    return spool_user_int(0, 0);
}

static spool_msg return_owned(void *data) {
    (void)data;
    return spool_user_msg(1, &frees, count_free);
}

static int submit(spool__pool *p, spool_cmd c) { return spool__pool_submit(p, &c); }

/* ---- tests ----------------------------------------------------------------- */

TEST(test_result_arrives) {
    spool__pool p;
    spool__result r;
    reset();
    CHECK_EQ_INT(spool__pool_init(&p, 2, count_wake, NULL), 0);
    CHECK_EQ_INT(submit(&p, spool_cmd_fn(return_seven, NULL, count_free)), 0);
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK_EQ_INT(r.is_cmd, 0);
    CHECK_EQ_INT(r.msg.user.i, 7);
    CHECK(read_counter(&wakes) >= 1);
    CHECK_EQ_INT(read_counter(&frees), 1);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

TEST(test_runs_in_parallel) {
    spool__pool p;
    spool__result r;
    int i;
    reset();
    spool__pool_init(&p, 3, NULL, NULL);
    for (i = 0; i < 3; i++) submit(&p, spool_cmd_fn(meet_others, NULL, NULL));
    for (i = 0; i < 3; i++) {
        CHECK_EQ_INT(spool__pool_wait(&p, &r, 3000), 1);
        CHECK_EQ_INT(r.msg.user.i, 1);
    }
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

TEST(test_sequence_order) {
    spool__pool p;
    spool__result r;
    reset();
    spool__pool_init(&p, 2, NULL, NULL);
    submit(&p, spool_sequence(4, spool_cmd_fn(sleep_then_one, NULL, NULL),
                              spool_cmd_fn(return_value, (void *)2, NULL), spool_tick(10, 5),
                              spool_quit()));
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(!r.is_cmd && r.msg.user.i == 1);
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(!r.is_cmd && r.msg.user.i == 2);
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(r.is_cmd && r.cmd.kind == SPOOL__CMD_TICK && r.cmd.tick_kind == 5);
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(r.is_cmd && r.cmd.kind == SPOOL__CMD_QUIT);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

TEST(test_stop_waits_and_cancels) {
    spool__pool p;
    reset();
    spool__pool_init(&p, 1, NULL, NULL);
    submit(&p, spool_cmd_fn(wait_for_cancel, NULL, count_free));
    submit(&p, spool_cmd_fn(must_not_run, NULL, count_free));
    submit(&p, spool_cmd_fn(must_not_run, NULL, count_free));
    spool__sleep_ms(50); /* let the first job start */
    spool__pool_stop(&p);
    CHECK_EQ_INT(read_counter(&saw_cancel), 1);
    CHECK(read_counter(&started) != 99);
    CHECK_EQ_INT(read_counter(&frees), 3);
    CHECK_EQ_INT(spool_cancelled(), 0); /* the pool is gone */
    spool__pool_free(&p);
}

TEST(test_cancelled_outside) { CHECK_EQ_INT(spool_cancelled(), 0); }

TEST(test_zero_workers_rejects) {
    spool__pool p;
    spool_cmd c = spool_cmd_fn(return_seven, NULL, count_free);
    reset();
    spool__pool_init(&p, 0, NULL, NULL);
    CHECK_EQ_INT(spool__pool_submit(&p, &c), -1);
    CHECK_EQ_INT(read_counter(&frees), 0); /* ownership stays with the caller */
    spool__cmd_discard(&c);
    CHECK_EQ_INT(read_counter(&frees), 1);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

TEST(test_leftover_results_freed) {
    spool__pool p;
    int i;
    reset();
    spool__pool_init(&p, 1, NULL, NULL);
    submit(&p, spool_cmd_fn(return_owned, NULL, NULL));
    for (i = 0; i < 200 && read_counter(&wakes) == 0; i++) spool__sleep_ms(5);
    spool__pool_stop(&p); /* waits for the job; its result stays queued */
    CHECK_EQ_INT(read_counter(&frees), 0);
    spool__pool_free(&p);
    CHECK_EQ_INT(read_counter(&frees), 1);
}

/* After a quit inside a sequence, the rest of it is dropped (as in the
 * headless backend) and running functions see spool_cancelled(). */
TEST(test_quit_in_sequence_stops_it) {
    spool__pool p;
    spool__result r;
    reset();
    spool__pool_init(&p, 2, NULL, NULL);
    submit(&p, spool_cmd_fn(wait_for_cancel, NULL, NULL));
    submit(&p, spool_sequence(2, spool_quit(), spool_cmd_fn(must_not_run, NULL, count_free)));
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(r.is_cmd && r.cmd.kind == SPOOL__CMD_QUIT);
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1); /* wait_for_cancel returned */
    CHECK_EQ_INT(read_counter(&saw_cancel), 1);
    CHECK(read_counter(&started) != 99);
    CHECK_EQ_INT(read_counter(&frees), 1);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

/* spool_cancelled from a thread that is not a worker (the user's own),
 * while pools come and go. Checked for races under ThreadSanitizer. */
static int poll_done;
static SPOOL__THREAD_FN poll_cancelled(void *arg) {
    int seen = 0;
    (void)arg;
    while (!read_counter(&poll_done)) seen |= spool_cancelled();
    (void)seen;
    return 0;
}

TEST(test_cancelled_from_other_thread) {
    spool__thread t;
    int round;
    reset();
    poll_done = 0;
    CHECK_EQ_INT(spool__thread_start(&t, poll_cancelled, NULL), 0);
    for (round = 0; round < 20; round++) {
        spool__pool p;
        spool__result r;
        spool__pool_init(&p, 2, NULL, NULL);
        submit(&p, spool_cmd_fn(return_seven, NULL, NULL));
        spool__pool_wait(&p, &r, 2000);
        spool__pool_stop(&p);
        spool__pool_free(&p);
    }
    spool__mutex_lock(&counter_lock);
    poll_done = 1;
    spool__mutex_unlock(&counter_lock);
    spool__thread_join(t);
}

TEST(test_mouse_in_sequence_comes_back) {
    spool__pool p;
    spool__result r;
    reset();
    spool__pool_init(&p, 1, NULL, NULL);
    submit(&p, spool_sequence(1, spool_mouse(SPOOL_MOUSE_ALL)));
    CHECK_EQ_INT(spool__pool_wait(&p, &r, 2000), 1);
    CHECK(r.is_cmd && r.cmd.kind == SPOOL__CMD_MOUSE && r.cmd.tick_kind == SPOOL_MOUSE_ALL);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}

#ifdef TEST_ZERO_WORKERS
/* With SPOOL_WORKERS 0 the pool never starts threads and refuses every
 * command, so spool_run runs them on the main thread. */
TEST(test_workers_macro_zero) {
    spool__pool p;
    spool_cmd c = spool_cmd_fn(return_seven, NULL, count_free);
    reset();
    spool__pool_init(&p, 4, NULL, NULL);
    CHECK_EQ_INT(spool__pool_submit(&p, &c), -1);
    spool__cmd_discard(&c);
    CHECK_EQ_INT(read_counter(&frees), 1);
    spool__pool_stop(&p);
    spool__pool_free(&p);
}
#endif

/* Not a constant, so compilers don't flag the skipped tests as unreachable. */
static volatile int zero_workers_build = SPOOL_WORKERS == 0;

int main(void) {
    spool__mutex_init(&counter_lock);
#ifdef TEST_ZERO_WORKERS
    RUN(test_workers_macro_zero);
    RUN(test_cancelled_outside);
#endif
    if (!zero_workers_build) {
        RUN(test_result_arrives);
        RUN(test_runs_in_parallel);
        RUN(test_sequence_order);
        RUN(test_stop_waits_and_cancels);
        RUN(test_cancelled_outside);
        RUN(test_zero_workers_rejects);
        RUN(test_leftover_results_freed);
        RUN(test_quit_in_sequence_stops_it);
        RUN(test_cancelled_from_other_thread);
        RUN(test_mouse_in_sequence_comes_back);
    }
    spool__mutex_destroy(&counter_lock);
    return TEST_EXIT();
}
