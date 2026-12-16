/* End-to-end: run a real program on a pseudo-terminal, type keys into it
 * like a user would, and check what it draws. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/time.h>
#include <sys/wait.h>
#if defined(__APPLE__)
#  include <util.h>
#else
#  include <pty.h>
#endif

typedef struct { int count; } Model;

static spool_cmd update(Model *m, spool_msg msg) {
    if (msg.type == SPOOL_MSG_KEY) {
        if (msg.key.code == SPOOL_KEY_UP) m->count++;
        if (msg.key.code == 'q') return spool_quit();
    }
    return SPOOL_NONE;
}

static void view(const Model *m, spool_frame *f) {
    spool_printf(f, 0, 0, "Count: %d", m->count);
}

SPOOL_DEFINE(Model, update, view)

static int master_fd;
static char screen[65536];
static size_t screen_len;

/* Reads terminal output until `want` appears or ~3 s pass. */
static int wait_for(const char *want) {
    int tries;
    for (tries = 0; tries < 300; tries++) {
        struct pollfd p;
        p.fd = master_fd;
        p.events = POLLIN;
        if (poll(&p, 1, 10) > 0 && screen_len < sizeof screen - 1) {
            ssize_t n = read(master_fd, screen + screen_len, sizeof screen - 1 - screen_len);
            if (n > 0) screen_len += (size_t)n;
            screen[screen_len] = '\0';
        }
        if (strstr(screen, want)) return 1;
    }
    return 0;
}

/* Reads whatever output is ready (waiting at most 10 ms). */
static void drain_once(void) {
    struct pollfd p;
    p.fd = master_fd;
    p.events = POLLIN;
    if (poll(&p, 1, 10) > 0 && screen_len < sizeof screen - 1) {
        ssize_t n = read(master_fd, screen + screen_len, sizeof screen - 1 - screen_len);
        if (n > 0) screen_len += (size_t)n;
        screen[screen_len] = '\0';
    }
}

TEST(test_run_counter) {
    int slave_fd, status = 0;
    pid_t pid;
    struct winsize ws;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 40;
    ws.ws_row = 10;
    if (openpty(&master_fd, &slave_fd, NULL, NULL, &ws) != 0) {
        CHECK(!"openpty failed");
        return;
    }
    pid = fork();
    if (pid == 0) {
        Model m = {0};
        close(master_fd);
        dup2(slave_fd, 0);
        dup2(slave_fd, 1);
        _exit(SPOOL_RUN(&m, update, view));
    }
    close(slave_fd);
    screen_len = 0;
    screen[0] = '\0';

    CHECK(wait_for("Count: 0"));
    CHECK(wait_for("\x1b[?1049h"));
    CHECK_EQ_INT(write(master_fd, "\x1b[A", 3), 3);
    CHECK(wait_for("1")); /* only the changed cell is redrawn */
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1049l")); /* left the alternate screen */
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status));
    if (WIFEXITED(status)) CHECK_EQ_INT(WEXITSTATUS(status), SPOOL_OK);
    close(master_fd);
}

TEST(test_run_not_tty) {
    int status = 0;
    pid_t pid = fork();
    if (pid == 0) {
        Model m = {0};
        int fds[2];
        if (pipe(fds) != 0) _exit(99);
        dup2(fds[0], 0);
        _exit(SPOOL_RUN(&m, update, view));
    }
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status));
    if (WIFEXITED(status)) CHECK_EQ_INT(WEXITSTATUS(status), SPOOL_ERR_NOT_TTY);
}

/* ---- a program with a slow command ----------------------------------------- */

enum { SLOW_IGNORES_CANCEL, SLOW_STOPS_ON_CANCEL };

typedef struct {
    int slow_kind;
    int keys;
    int done;
} Slow;

/* Takes 400 ms, or up to 2 s unless the program quits first. */
static spool_msg slow_job(void *data) {
    int kind = *(int *)data, i;
    if (kind == SLOW_IGNORES_CANCEL) {
        spool__sleep_ms(400);
    } else {
        for (i = 0; i < 200 && !spool_cancelled(); i++) spool__sleep_ms(10);
    }
    return spool_user_int(1, 1);
}

static spool_cmd slow_update(void *model, spool_msg msg) {
    Slow *m = (Slow *)model;
    if (msg.type == SPOOL_MSG_INIT) return spool_cmd_fn(slow_job, &m->slow_kind, NULL);
    if (msg.type == SPOOL_MSG_USER) m->done = 1;
    if (msg.type == SPOOL_MSG_KEY) {
        if (msg.key.code == 'q') return spool_quit();
        m->keys++;
    }
    return SPOOL_NONE;
}

static void slow_view(const void *model, spool_frame *f) {
    const Slow *m = (const Slow *)model;
    spool_print(f, 0, 0, "waiting");
    if (m->keys) spool_print(f, 0, 1, "KEY");
    if (m->done) spool_print(f, 0, 2, "DONE");
}

static long long now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

static pid_t start_slow(int kind) {
    int slave_fd;
    pid_t pid;
    struct winsize ws;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 40;
    ws.ws_row = 10;
    if (openpty(&master_fd, &slave_fd, NULL, NULL, &ws) != 0) return -1;
    pid = fork();
    if (pid == 0) {
        Slow m;
        spool_program p;
        memset(&m, 0, sizeof m);
        m.slow_kind = kind;
        p.model = &m;
        p.update = slow_update;
        p.view = slow_view;
        close(master_fd);
        dup2(slave_fd, 0);
        dup2(slave_fd, 1);
        _exit(spool_run(&p));
    }
    close(slave_fd);
    screen_len = 0;
    screen[0] = '\0';
    return pid;
}

TEST(test_slow_command_does_not_block) {
    int status = 0;
    pid_t pid = start_slow(SLOW_IGNORES_CANCEL);
    CHECK(pid > 0);
    if (pid <= 0) return;
    CHECK(wait_for("waiting"));
    CHECK_EQ_INT(write(master_fd, "x", 1), 1);
    CHECK(wait_for("KEY"));
    CHECK(strstr(screen, "DONE") == NULL); /* the key got through first */
    CHECK(wait_for("DONE"));
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1049l"));
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SPOOL_OK);
    close(master_fd);
}

TEST(test_quit_cancels_command) {
    int status = 0;
    long long t0;
    pid_t pid = start_slow(SLOW_STOPS_ON_CANCEL);
    CHECK(pid > 0);
    if (pid <= 0) return;
    CHECK(wait_for("waiting"));
    t0 = now_ms();
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1049l"));
    waitpid(pid, &status, 0);
    CHECK(now_ms() - t0 < 1000); /* the command saw spool_cancelled() */
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SPOOL_OK);
    close(master_fd);
}

/* The terminal comes back right away; the process waits for the command. */
TEST(test_quit_restores_then_waits) {
    int status = 0;
    long long t0, restored, exited;
    pid_t pid = start_slow(SLOW_IGNORES_CANCEL);
    CHECK(pid > 0);
    if (pid <= 0) return;
    CHECK(wait_for("waiting"));
    t0 = now_ms();
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1049l"));
    restored = now_ms();
    waitpid(pid, &status, 0);
    exited = now_ms();
    CHECK(restored - t0 < 200);
    CHECK(exited - t0 >= 250);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SPOOL_OK);
    close(master_fd);
}

/* ---- mouse ------------------------------------------------------------------ */

typedef struct {
    int x, y, clicks;
} Clicky;

static spool_cmd clicky_update(void *model, spool_msg msg) {
    Clicky *m = (Clicky *)model;
    if (msg.type == SPOOL_MSG_INIT) return spool_mouse(SPOOL_MOUSE_CLICKS);
    if (msg.type == SPOOL_MSG_MOUSE && msg.mouse.action == SPOOL_MOUSE_PRESS) {
        m->x = msg.mouse.x;
        m->y = msg.mouse.y;
        m->clicks++;
    }
    if (msg.type == SPOOL_MSG_KEY && msg.key.code == 'q') return spool_quit();
    return SPOOL_NONE;
}

static void clicky_view(const void *model, spool_frame *f) {
    const Clicky *m = (const Clicky *)model;
    spool_print(f, 0, 0, "mouse test");
    if (m->clicks) spool_printf(f, 0, 1, "clicked %d,%d", m->x, m->y);
}

TEST(test_mouse_end_to_end) {
    int slave_fd, status = 0;
    pid_t pid;
    struct winsize ws;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 40;
    ws.ws_row = 10;
    if (openpty(&master_fd, &slave_fd, NULL, NULL, &ws) != 0) {
        CHECK(!"openpty failed");
        return;
    }
    pid = fork();
    if (pid == 0) {
        Clicky m;
        spool_program p;
        memset(&m, 0, sizeof m);
        p.model = &m;
        p.update = clicky_update;
        p.view = clicky_view;
        close(master_fd);
        dup2(slave_fd, 0);
        dup2(slave_fd, 1);
        _exit(spool_run(&p));
    }
    close(slave_fd);
    screen_len = 0;
    screen[0] = '\0';
    CHECK(wait_for("mouse test"));
    CHECK(wait_for("\x1b[?1000h"));
    CHECK(wait_for("\x1b[?1006h"));
    CHECK_EQ_INT(write(master_fd, "\x1b[<0;4;3M", 9), 9);
    CHECK(wait_for("clicked")); /* the diff skips the unchanged space */
    CHECK(wait_for("3,2"));
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1000l"));
    CHECK(wait_for("\x1b[?1049l"));
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SPOOL_OK);
    close(master_fd);
}

/* A burst of mouse reports while update is busy fills the input buffer;
 * the report cut at its end must not come out as typed keys. */
typedef struct {
    int keys, mice, slept;
} Flood;

static spool_cmd flood_update(void *model, spool_msg msg) {
    Flood *m = (Flood *)model;
    if (msg.type == SPOOL_MSG_INIT) return spool_mouse(SPOOL_MOUSE_ALL);
    if (msg.type == SPOOL_MSG_MOUSE) {
        m->mice++;
        if (!m->slept) {
            m->slept = 1;
            spool__sleep_ms(400); /* busy: the reports pile up */
        }
    }
    if (msg.type == SPOOL_MSG_KEY) {
        if (msg.key.code == 'q') return spool_quit();
        m->keys++;
    }
    return SPOOL_NONE;
}

static void flood_view(const void *model, spool_frame *f) {
    (void)model;
    spool_print(f, 0, 0, "flood");
}

TEST(test_mouse_flood_never_leaks_keys) {
    int slave_fd, status = 0, i;
    pid_t pid;
    struct winsize ws;
    char batch[8192];
    size_t n = 0;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 250;
    ws.ws_row = 50;
    if (openpty(&master_fd, &slave_fd, NULL, NULL, &ws) != 0) {
        CHECK(!"openpty failed");
        return;
    }
    pid = fork();
    if (pid == 0) {
        Flood m;
        spool_program p;
        memset(&m, 0, sizeof m);
        p.model = &m;
        p.update = flood_update;
        p.view = flood_view;
        close(master_fd);
        dup2(slave_fd, 0);
        dup2(slave_fd, 1);
        spool_run(&p);
        _exit(m.keys == 0 && m.mice == 300 ? 0 : 10 + (m.keys > 50 ? 50 : m.keys));
    }
    close(slave_fd);
    screen_len = 0;
    screen[0] = '\0';
    CHECK(wait_for("flood"));
    CHECK(wait_for("\x1b[?1003h"));
    for (i = 0; i < 300; i++)
        n += (size_t)snprintf(batch + n, sizeof batch - n, "\x1b[<35;%d;%dM", 1 + (i * 58) % 240, 1 + i % 40);
    {   /* A pty takes only so much at once: write in pieces, reading the
         * program's output meanwhile so neither side blocks. */
        size_t off = 0;
        int tries = 0;
        fcntl(master_fd, F_SETFL, fcntl(master_fd, F_GETFL) | O_NONBLOCK);
        while (off < n && tries++ < 1000) {
            ssize_t w = write(master_fd, batch + off, n - off);
            if (w > 0) off += (size_t)w;
            else drain_once();
        }
        fcntl(master_fd, F_SETFL, fcntl(master_fd, F_GETFL) & ~O_NONBLOCK);
        CHECK_EQ_INT((int)off, (int)n);
    }
    spool__sleep_ms(800);
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK(wait_for("\x1b[?1049l"));
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status));
    if (WIFEXITED(status)) CHECK_EQ_INT(WEXITSTATUS(status), 0);
    close(master_fd);
}

int main(void) {
    RUN(test_run_counter);
    RUN(test_run_not_tty);
    RUN(test_slow_command_does_not_block);
    RUN(test_quit_cancels_command);
    RUN(test_quit_restores_then_waits);
    RUN(test_mouse_end_to_end);
    RUN(test_mouse_flood_never_leaks_keys);
    return TEST_EXIT();
}
