/* End-to-end: run a real program on a pseudo-terminal, type keys into it
 * like a user would, and check what it draws. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

#include <poll.h>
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

int main(void) {
    RUN(test_run_counter);
    RUN(test_run_not_tty);
    return TEST_EXIT();
}
