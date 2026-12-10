// tests/tests.h — minimal assertion helpers for the host suite.

#pragma once

#include <stdio.h>
#include <string.h>

// defined in test_main.c; every test resets it and returns it
extern int g_test_failures;

// never reset: the run summary prints these (test_main.c)
extern int g_test_assertions;
extern int g_test_cases;

// One named table-driven case (a joker, a tarot, a boss...). Counted in the summary.
#define TEST_CASE() (g_test_cases++)

#define TEST_ASSERT(cond) \
    do { \
        g_test_assertions++; \
        if (!(cond)) { \
            g_test_failures++; \
            printf("FAIL %s:%d: %s\n", __func__, __LINE__, #cond); \
        } \
    } while (0)

#define TEST_ASSERT_EQ_INT(actual, expected) \
    do { \
        int _a = (int)(actual), _e = (int)(expected); \
        g_test_assertions++; \
        if (_a != _e) { \
            g_test_failures++; \
            printf("FAIL %s:%d: %s == %d, expected %d\n", __func__, __LINE__, #actual, _a, _e); \
        } \
    } while (0)

#define TEST_ASSERT_EQ_DBL(actual, expected, tol) \
    do { \
        double _a = (double)(actual), _e = (double)(expected); \
        double _d = _a - _e; if (_d < 0) _d = -_d; \
        g_test_assertions++; \
        if (_d > (tol)) { \
            g_test_failures++; \
            printf("FAIL %s:%d: %s == %g, expected %g\n", __func__, __LINE__, #actual, _a, _e); \
        } \
    } while (0)

#define TEST_ASSERT_STR_EQ(actual, expected) \
    do { \
        g_test_assertions++; \
        if (strcmp((actual), (expected)) != 0) { \
            g_test_failures++; \
            printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __func__, __LINE__, (actual), (expected)); \
        } \
    } while (0)
