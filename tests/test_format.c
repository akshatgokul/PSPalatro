// tests/test_format.c — score display formatting (core/format.c).

#include "tests.h"
#include "../src/core/format.h"

static void check(double value, const char *expected)
{
    char buf[64];
    format_score(value, buf, sizeof(buf));
    TEST_CASE();
    TEST_ASSERT_STR_EQ(buf, expected);
}

int test_format(void)
{
    g_test_failures = 0;

    check(0, "0");
    check(7, "7");
    check(999, "999");
    check(1000, "1,000");
    check(12345, "12,345");
    check(300000, "300,000");
    check(1234567, "1,234,567");
    check(100000000, "100,000,000");              // ante 8 plain showdown size
    check(99999999999.0, "99,999,999,999");       // last comma-grouped value
    check(-5, "-5");
    check(-1000, "-1,000");
    check(-123456, "-123,456");
    check(1234.4, "1,234");                       // %.0f rounding
    check(1e11, "1.00e11");                       // first scientific value
    check(1.23e12, "1.23e12");
    check(4.56e39, "4.56e39");
    check(-2.5e15, "-2.50e15");
    check(1e100, "1.00e100");
    check(1e-3 * 1e14, "1.00e11");

    // tight buffers: never write more than dst_size bytes, always NUL-terminated
    char small[8];
    char guard[16];
    memset(guard, 'x', sizeof(guard));
    format_score(1234567, guard, 6);              // "1,234,567" needs 10 bytes: falls back to the raw digits, truncated
    TEST_ASSERT(guard[5] == '\0');
    TEST_ASSERT(guard[6] == 'x');
    format_score(12, small, 3);
    TEST_ASSERT_STR_EQ(small, "12");
    format_score(1.5e12, small, 5);               // scientific truncated to fit
    TEST_ASSERT_STR_EQ(small, "1.50");
    memset(guard, 'x', sizeof(guard));
    format_score(5, guard, 0);                    // zero-size buffer: untouched
    TEST_ASSERT(guard[0] == 'x');
    format_score(5, guard, -4);
    TEST_ASSERT(guard[0] == 'x');

    if (g_test_failures == 0) printf("test_format: OK\n");
    return g_test_failures;
}
