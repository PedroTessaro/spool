/* test.h - a tiny, dependency-free test framework for spool's own tests.
 *
 * Usage:
 *     TEST(test_something) { CHECK_EQ_INT(1 + 1, 2); }
 *     int main(void) { RUN(test_something); return TEST_EXIT(); }
 *
 * A failing check prints file:line and the values involved, marks the
 * current test as failed and keeps going, so one run reports every failure.
 */
#ifndef SPOOL_TEST_H
#define SPOOL_TEST_H

#include <stdio.h>
#include <string.h>

static int test__failures = 0;     /* total failed checks */
static int test__current_failed;   /* did the running test fail? */
static int test__tests_run = 0;
static int test__tests_failed = 0;

#define TEST(name) static void name(void)

#define TEST__FAIL_HEADER() \
    (fprintf(stderr, "  %s:%d: ", __FILE__, __LINE__), \
     test__failures++, test__current_failed = 1)

#define CHECK(cond)                                                \
    do {                                                           \
        if (!(cond)) {                                             \
            TEST__FAIL_HEADER();                                   \
            fprintf(stderr, "CHECK(%s) failed\n", #cond);          \
        }                                                          \
    } while (0)

#define CHECK_EQ_INT(a, b)                                                   \
    do {                                                                     \
        long long test__a = (long long)(a), test__b = (long long)(b);        \
        if (test__a != test__b) {                                            \
            TEST__FAIL_HEADER();                                             \
            fprintf(stderr, "%s == %s failed: %lld != %lld\n", #a, #b,       \
                    test__a, test__b);                                       \
        }                                                                    \
    } while (0)

#if defined(__GNUC__) || defined(__clang__)
#  define TEST__MAYBE_UNUSED __attribute__((unused))
#else
#  define TEST__MAYBE_UNUSED
#  ifdef _MSC_VER
#    pragma warning(disable : 4505) /* unused static function */
#  endif
#endif

/* Prints strings with control bytes escaped so ESC sequences are readable. */
TEST__MAYBE_UNUSED static void test__print_escaped(const char *s) {
    if (!s) { fputs("(null)", stderr); return; }
    fputc('"', stderr);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c == 0x7f) fprintf(stderr, "\\x%02x", c);
        else fputc(c, stderr);
    }
    fputc('"', stderr);
}

#define CHECK_EQ_STR(a, b)                                                   \
    do {                                                                     \
        const char *test__a = (a), *test__b = (b);                           \
        if (!test__a || !test__b || strcmp(test__a, test__b) != 0) {         \
            TEST__FAIL_HEADER();                                             \
            fprintf(stderr, "%s == %s failed: ", #a, #b);                    \
            test__print_escaped(test__a);                                    \
            fputs(" != ", stderr);                                           \
            test__print_escaped(test__b);                                    \
            fputc('\n', stderr);                                             \
        }                                                                    \
    } while (0)

#define RUN(name)                                                  \
    do {                                                           \
        test__current_failed = 0;                                  \
        test__tests_run++;                                         \
        name();                                                    \
        if (test__current_failed) {                                \
            test__tests_failed++;                                  \
            fprintf(stderr, "FAIL %s\n", #name);                   \
        } else {                                                   \
            printf("ok   %s\n", #name);                            \
        }                                                          \
    } while (0)

#define TEST_EXIT()                                                          \
    (printf("%d/%d tests passed\n", test__tests_run - test__tests_failed,    \
            test__tests_run),                                                \
     test__failures ? 1 : 0)

#endif /* SPOOL_TEST_H */
