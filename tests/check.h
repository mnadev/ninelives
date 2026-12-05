// Checks and a runner shared by the host-side test programs.
#pragma once

#include "shim.h"

static int s_checks;
static int s_failures;
static int s_test_failures;

#define CHECK(cond)                                                        \
  do {                                                                     \
    s_checks++;                                                            \
    if (!(cond)) {                                                         \
      s_failures++;                                                        \
      s_test_failures++;                                                   \
      printf("    %s:%d: expected %s\n", __FILE__, __LINE__, #cond);       \
    }                                                                      \
  } while (0)

#define CHECK_EQ(actual, expected)                                         \
  do {                                                                     \
    const long long actual_ = (long long)(actual);                         \
    const long long expected_ = (long long)(expected);                     \
    s_checks++;                                                            \
    if (actual_ != expected_) {                                            \
      s_failures++;                                                        \
      s_test_failures++;                                                   \
      printf("    %s:%d: %s is %lld, expected %lld\n", __FILE__, __LINE__, \
             #actual, actual_, expected_);                                 \
    }                                                                      \
  } while (0)

typedef struct {
  const char *name;
  void (*fn)(void);
} TestCase;

#define TEST_CASE(fn) { #fn, fn }

// Runs each test on a fresh fake watch, in UTC, and returns how many failed.
static int run_tests(const TestCase *tests, int count) {
  setenv("TZ", "UTC", 1);
  tzset();

  int failed_tests = 0;
  for (int i = 0; i < count; i++) {
    shim_reset();
    s_test_failures = 0;
    tests[i].fn();
    printf("%s %s\n", s_test_failures ? "FAIL" : "ok  ", tests[i].name);
    if (s_test_failures) {
      failed_tests++;
    }
  }
  printf("\n%d tests, %d checks, %d failed tests\n", count, s_checks, failed_tests);
  return failed_tests;
}
