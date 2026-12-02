#define SPOOL_IMPLEMENTATION
#include "../spool.h"
#include "test.h"

TEST(test_version) {
    CHECK_EQ_STR(spool_version(), "0.3.0");
    CHECK_EQ_INT(SPOOL_VERSION_MAJOR, 0);
    CHECK_EQ_INT(SPOOL_VERSION_MINOR, 3);
    CHECK_EQ_INT(SPOOL_VERSION_PATCH, 0);
}

int main(void) {
    RUN(test_version);
    return TEST_EXIT();
}
