#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 测试统计
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

// 测试断言宏
#define ASSERT(condition) \
    do { \
        tests_run++; \
        if (condition) { \
            tests_passed++; \
        } else { \
            tests_failed++; \
            printf("  [FAIL] %s:%d: Assertion failed: %s\n", __FILE__, __LINE__, #condition); \
        } \
    } while(0)

#define ASSERT_STR_EQ(expected, actual) \
    do { \
        tests_run++; \
        if (strcmp(expected, actual) == 0) { \
            tests_passed++; \
        } else { \
            tests_failed++; \
            printf("  [FAIL] %s:%d: String comparison failed\n", __FILE__, __LINE__); \
            printf("    Expected: '%s'\n", expected); \
            printf("    Actual:   '%s'\n", actual); \
        } \
    } while(0)

#define ASSERT_STR_CONTAINS(haystack, needle) \
    do { \
        tests_run++; \
        if (strstr(haystack, needle) != NULL) { \
            tests_passed++; \
        } else { \
            tests_failed++; \
            printf("  [FAIL] %s:%d: String does not contain expected substring\n", __FILE__, __LINE__); \
            printf("    Haystack: '%s'\n", haystack); \
            printf("    Needle:   '%s'\n", needle); \
        } \
    } while(0)

#define ASSERT_NUM_EQ(expected, actual) \
    do { \
        tests_run++; \
        if ((expected) == (actual)) { \
            tests_passed++; \
        } else { \
            tests_failed++; \
            printf("  [FAIL] %s:%d: Number comparison failed\n", __FILE__, __LINE__); \
            printf("    Expected: %d\n", (int)(expected)); \
            printf("    Actual:   %d\n", (int)(actual)); \
        } \
    } while(0)

#define ASSERT_NEQ(expected, actual) \
    do { \
        tests_run++; \
        if ((expected) != (actual)) { \
            tests_passed++; \
        } else { \
            tests_failed++; \
            printf("  [FAIL] %s:%d: Values should not be equal\n", __FILE__, __LINE__); \
            printf("    Value: %d\n", (int)(expected)); \
        } \
    } while(0)

#define ASSERT_TRUE(condition) ASSERT(condition)
#define ASSERT_FALSE(condition) ASSERT(!(condition))

// 测试套件宏
#define RUN_TEST(test_func) \
    do { \
        printf("Running: %s\n", #test_func); \
        int _saved_run = tests_run; \
        int _saved_passed = tests_passed; \
        int _saved_failed = tests_failed; \
        test_func(); \
        int _current_run = tests_run - _saved_run; \
        int _current_passed = tests_passed - _saved_passed; \
        int _current_failed = tests_failed - _saved_failed; \
        printf("  Result: %d assertions, %d passed, %d failed\n\n", \
               _current_run, _current_passed, _current_failed); \
    } while(0)

#define START_TEST_SUITE(name) \
    printf("\n========== Test Suite: %s ==========\n", name);

#define END_TEST_SUITE() \
    printf("\n========== Test Summary ==========\n"); \
    printf("Total tests run: %d\n", tests_run); \
    printf("Passed: %d\n", tests_passed); \
    printf("Failed: %d\n", tests_failed); \
    printf("==============================\n")

#endif // TEST_FRAMEWORK_H
