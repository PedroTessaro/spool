/* POSIX terminal backend, tested against a real pseudo-terminal. */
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

static int master_fd, slave_fd;

static void open_pty(void) {
    if (openpty(&master_fd, &slave_fd, NULL, NULL, NULL) != 0) {
        perror("openpty");
        exit(2);
    }
}

static void close_pty(void) {
    close(master_fd);
    close(slave_fd);
}

/* Reads whatever the "terminal screen" (master side) received so far. */
static const char *drain_master(void) {
    static char buf[4096];
    size_t len = 0;
    struct pollfd p;
    p.fd = master_fd;
    p.events = POLLIN;
    while (len < sizeof buf - 1 && poll(&p, 1, 50) > 0) {
        ssize_t n = read(master_fd, buf + len, sizeof buf - 1 - len);
        if (n <= 0) break;
        len += (size_t)n;
    }
    buf[len] = '\0';
    return buf;
}

TEST(test_enter_leave) {
    spool__term t;
    struct termios before, during, after;
    open_pty();
    tcgetattr(slave_fd, &before);
    CHECK(before.c_lflag & ECHO);

    CHECK_EQ_INT(spool__term_enter(&t, slave_fd, slave_fd), SPOOL_OK);
    tcgetattr(slave_fd, &during);
    CHECK(!(during.c_lflag & ECHO));
    CHECK(!(during.c_lflag & ICANON));
    CHECK(strstr(drain_master(), "\x1b[?1049h") != NULL);

    spool__term_leave(&t);
    tcgetattr(slave_fd, &after);
#ifdef PENDIN
    /* PENDIN ("reprint pending input") is set by the macOS kernel itself
     * when switching back to canonical mode; it is not our state. */
    after.c_lflag &= ~(tcflag_t)PENDIN;
    before.c_lflag &= ~(tcflag_t)PENDIN;
#endif
    CHECK_EQ_INT(after.c_lflag, before.c_lflag);
    CHECK_EQ_INT(after.c_iflag, before.c_iflag);
    CHECK_EQ_INT(after.c_oflag, before.c_oflag);
    CHECK(strstr(drain_master(), "\x1b[?1049l") != NULL);

    spool__term_leave(&t); /* idempotent */
    close_pty();
}

TEST(test_not_tty) {
    spool__term t;
    int fds[2];
    CHECK_EQ_INT(pipe(fds), 0);
    CHECK_EQ_INT(spool__term_enter(&t, fds[0], fds[1]), SPOOL_ERR_NOT_TTY);
    close(fds[0]);
    close(fds[1]);
}

TEST(test_read_and_size) {
    spool__term t;
    struct winsize ws;
    char buf[16];
    int resized = 0, w = 0, h = 0;
    open_pty();
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 100;
    ws.ws_row = 30;
    ioctl(slave_fd, TIOCSWINSZ, &ws);

    CHECK_EQ_INT(spool__term_enter(&t, slave_fd, slave_fd), SPOOL_OK);
    CHECK_EQ_INT(spool__term_size(&t, &w, &h), 0);
    CHECK_EQ_INT(w, 100);
    CHECK_EQ_INT(h, 30);

    CHECK_EQ_INT(spool__term_read(&t, buf, sizeof buf, 10, &resized), 0); /* timeout */
    CHECK_EQ_INT(write(master_fd, "q", 1), 1);
    CHECK_EQ_INT(spool__term_read(&t, buf, sizeof buf, 1000, &resized), 1);
    CHECK_EQ_INT(buf[0], 'q');

    raise(SIGWINCH);
    resized = 0;
    spool__term_read(&t, buf, sizeof buf, 1000, &resized);
    CHECK_EQ_INT(resized, 1);

    CHECK_EQ_INT(spool__term_write(&t, "hello", 5), 0);
    CHECK(strstr(drain_master(), "hello") != NULL);
    spool__term_leave(&t);
    close_pty();
}

TEST(test_sigterm_restores) {
    pid_t pid;
    int status = 0;
    struct termios after;
    open_pty();
    pid = fork();
    if (pid == 0) {
        spool__term t;
        if (spool__term_enter(&t, slave_fd, slave_fd) != SPOOL_OK) _exit(3);
        raise(SIGTERM);
        _exit(4); /* not reached: SIGTERM must still kill us */
    }
    {
        const char *out = drain_master();
        CHECK(strstr(out, "\x1b[?2026l") != NULL); /* ends synchronized output */
        CHECK(strstr(out, "\x1b[?25h") != NULL);
        CHECK(strstr(out, "\x1b[?1049l") != NULL);
    }
    waitpid(pid, &status, 0);
    CHECK(WIFSIGNALED(status));
    if (WIFSIGNALED(status)) CHECK_EQ_INT(WTERMSIG(status), SIGTERM);
    tcgetattr(slave_fd, &after);
    CHECK(after.c_lflag & ECHO);
    CHECK(after.c_lflag & ICANON);
    close_pty();
}

static volatile sig_atomic_t user_handler_ran = 0;
static void user_handler(int sig) { (void)sig; user_handler_ran = 1; }

/* Child helper: is the pty still in raw mode? */
static int still_raw(void) {
    struct termios t;
    tcgetattr(slave_fd, &t);
    return !(t.c_lflag & ECHO) && !(t.c_lflag & ICANON);
}

TEST(test_ignored_signal_stays_ignored) {
    /* Under nohup SIGHUP is ignored: spool must not turn it into "restore
     * the terminal and keep running in a broken state". */
    pid_t pid;
    int status = 0;
    open_pty();
    pid = fork();
    if (pid == 0) {
        spool__term t;
        signal(SIGHUP, SIG_IGN);
        if (spool__term_enter(&t, slave_fd, slave_fd) != SPOOL_OK) _exit(3);
        raise(SIGHUP);
        _exit(still_raw() && spool__active_term == &t ? 0 : 5);
    }
    drain_master();
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status));
    if (WIFEXITED(status)) CHECK_EQ_INT(WEXITSTATUS(status), 0);
    close_pty();
}

TEST(test_user_handler_runs_and_terminal_recovers) {
    /* The program's own SIGTERM handler runs; since it doesn't exit, spool
     * takes the terminal back afterwards. */
    pid_t pid;
    int status = 0;
    open_pty();
    pid = fork();
    if (pid == 0) {
        spool__term t;
        signal(SIGTERM, user_handler);
        if (spool__term_enter(&t, slave_fd, slave_fd) != SPOOL_OK) _exit(3);
        raise(SIGTERM);
        if (!user_handler_ran) _exit(6);
        if (!still_raw()) _exit(7);
        if (spool__active_term != &t) _exit(8);
        raise(SIGTERM); /* still handled: spool's handler was re-installed */
        _exit(spool__term_take_redraw(&t) ? 0 : 9);
    }
    drain_master();
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status));
    if (WIFEXITED(status)) CHECK_EQ_INT(WEXITSTATUS(status), 0);
    close_pty();
}

/* Mouse reporting is turned off whenever the terminal is given back (here,
 * a signal the program handles) and back on when spool takes it again. */
TEST(test_mouse_off_and_back_on) {
    pid_t pid;
    int status = 0;
    const char *out, *off, *on_again;
    open_pty();
    pid = fork();
    if (pid == 0) {
        spool__term t;
        signal(SIGTERM, user_handler);
        if (spool__term_enter(&t, slave_fd, slave_fd) != SPOOL_OK) _exit(3);
        spool__term_set_mouse(&t, SPOOL_MOUSE_DRAG);
        raise(SIGTERM);
        _exit(0);
    }
    waitpid(pid, &status, 0);
    out = drain_master();
    CHECK(strstr(out, "\x1b[?1002h") != NULL);
    off = strstr(out, "\x1b[?1049l");             /* given back... */
    CHECK(off != NULL);
    if (off) {
        CHECK(strstr(out, "\x1b[?1002l\x1b[?1000l\x1b[?1006l\x1b[0m\x1b[?25h\x1b[?1049l") != NULL);
        on_again = strstr(off, "\x1b[?1002h");     /* ...and taken again */
        CHECK(on_again != NULL);
    }
    close_pty();
}

int main(void) {
    RUN(test_ignored_signal_stays_ignored);
    RUN(test_user_handler_runs_and_terminal_recovers);
    RUN(test_enter_leave);
    RUN(test_not_tty);
    RUN(test_read_and_size);
    RUN(test_sigterm_restores);
    RUN(test_mouse_off_and_back_on);
    return TEST_EXIT();
}
