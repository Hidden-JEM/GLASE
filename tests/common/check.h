/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Minimal test harness. Each test is a void function registered with
 * CHECK_RUN. CHECK records a failure and keeps going so one run reports
 * every broken expectation. The process exit code is the failure count.
 */
#ifndef GLASE_TEST_CHECK_H
#define GLASE_TEST_CHECK_H

#include <math.h>
#include <stdio.h>
#include <string.h>

static int check_failures;
static int check_total;
static const char *check_current = "";

#define CHECK(condition) \
    check_record((condition) ? 1 : 0, #condition, __FILE__, __LINE__)

#define CHECK_MSG(condition, ...) \
    do { \
        if (!check_record((condition) ? 1 : 0, #condition, __FILE__, __LINE__)) { \
            fprintf(stderr, "        "); \
            fprintf(stderr, __VA_ARGS__); \
            fprintf(stderr, "\n"); \
        } \
    } while (0)

#define CHECK_INT(actual, expected) \
    do { \
        long long check_a_ = (long long)(actual), check_e_ = (long long)(expected); \
        CHECK_MSG(check_a_ == check_e_, "%s = %lld, expected %lld", #actual, check_a_, check_e_); \
    } while (0)

#define CHECK_NEAR(actual, expected, tolerance) \
    do { \
        double check_a_ = (double)(actual), check_e_ = (double)(expected); \
        CHECK_MSG(fabs(check_a_ - check_e_) <= (tolerance), \
                  "%s = %.6g, expected %.6g (+/- %g)", #actual, check_a_, check_e_, \
                  (double)(tolerance)); \
    } while (0)

#define CHECK_STR_CONTAINS(haystack, needle) \
    CHECK_MSG(strstr((haystack), (needle)) != NULL, "\"%s\" does not contain \"%s\"", \
              (haystack), (needle))

#define CHECK_RUN(test) \
    do { \
        int check_before_ = check_failures; \
        check_current = #test; \
        test(); \
        printf("%s %s\n", check_failures == check_before_ ? "PASS" : "FAIL", #test); \
    } while (0)

static inline int check_record(int ok, const char *expression, const char *file, int line)
{
    ++check_total;
    if (!ok) {
        ++check_failures;
        fprintf(stderr, "    %s:%d: %s: CHECK(%s) failed\n", file, line, check_current,
                expression);
    }
    return ok;
}

static inline int check_finish(const char *suite)
{
    printf("%s: %d checks, %d failed\n", suite, check_total, check_failures);
    return check_failures ? 1 : 0;
}

#endif
