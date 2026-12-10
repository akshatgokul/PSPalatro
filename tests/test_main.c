// tests/test_main.c — host test suite entry point.
//
// Each tests/test_*.c exposes `int test_<name>(void)` returning the number of
// failed assertions. The suite exits non-zero if any test fails.

#include <stdio.h>

int test_hands(void);
int test_rng(void);
int test_pricing(void);
int test_save(void);
int test_cashout(void);
int test_scoring(void);

int main(void)
{
    int failures = 0;

    failures += test_hands();
    failures += test_rng();
    failures += test_pricing();
    failures += test_save();
    failures += test_cashout();
    failures += test_scoring();

    if (failures == 0)
    {
        printf("ALL TESTS PASSED\n");
        return 0;
    }

    printf("%d TEST FAILURE(S)\n", failures);
    return 1;
}

int g_test_failures = 0;
