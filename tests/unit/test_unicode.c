/* 2026 by Piotr Rozentreter (Rozsoft) */

#include "py68k_unicode.h"

#include <stdio.h>
#include <string.h>

static int check(int condition, const char *message)
{
    if (!condition) fprintf(stderr, "FAIL: %s\n", message);
    return condition;
}

static int normalize_case(Py68Allocator *allocator, const char *input,
                          Py68U32 input_length, const char *expected,
                          Py68U32 expected_length)
{
    Py68U8 *output = NULL;
    Py68U32 output_length = 0;
    Py68Status status = py68_unicode_nfkc_normalize(
        allocator, (const Py68U8 *)input, input_length, &output,
        &output_length);
    int passed = status == PY68_STATUS_OK &&
                 output_length == expected_length &&
                 memcmp(output, expected, expected_length) == 0;
    py68_free(allocator, PY68_MEM_TEMP, output, output_length + 1);
    return passed;
}

int main(void)
{
    Py68Allocator allocator;
    Py68U8 *output = NULL;
    Py68U32 output_length = 0;
    int passed = 1;

    py68_allocator_initialize(&allocator);
    passed &= check(normalize_case(&allocator, "\342\204\252", 3, "K", 1),
                    "Kelvin sign NFKC mapping");
    passed &= check(normalize_case(&allocator, "\357\274\253", 3, "K", 1),
                    "fullwidth letter NFKC mapping");
    passed &= check(normalize_case(&allocator, "\357\254\203", 3, "ffi", 3),
                    "compatibility ligature expands completely");
    passed &= check(normalize_case(&allocator, "\342\221\240", 3, "1", 1),
                    "circled digit compatibility mapping");
    passed &= check(normalize_case(&allocator, "e\314\201", 3,
                                   "\303\251", 2),
                    "canonical composition follows compatibility decomposition");
    passed &= check(normalize_case(&allocator, "\342\204\253", 3,
                                   "\303\205", 2),
                    "Angstrom sign canonical mapping");
    passed &= check(normalize_case(&allocator,
                                   "\341\204\200\341\205\241\341\206\250",
                                   9, "\352\260\201", 3),
                    "Hangul Jamo composition");
    passed &= check(py68_unicode_is_whitespace(0x00a0) &&
                    py68_unicode_is_whitespace(0x2028) &&
                    !py68_unicode_is_whitespace(0x200b),
                    "Unicode whitespace property matches generated data");

    passed &= check(py68_unicode_nfkc_normalize(
                        &allocator, (const Py68U8 *)"\300", 1, &output,
                        &output_length) == PY68_STATUS_SOURCE_ERROR &&
                    output == NULL,
                    "malformed UTF-8 normalization fails explicitly");
    passed &= check(py68_unicode_nfkc_normalize(
                        &allocator, (const Py68U8 *)"\342\202", 2, &output,
                        &output_length) == PY68_STATUS_SOURCE_ERROR &&
                    output == NULL,
                    "truncated UTF-8 normalization fails explicitly");
    py68_allocator_initialize(&allocator);
    allocator.fail_after_allocation = 1;
    passed &= check(py68_unicode_nfkc_normalize(
                        &allocator, (const Py68U8 *)"\357\254\203", 3,
                        &output, &output_length) == PY68_STATUS_MEMORY_ERROR &&
                    output == NULL &&
                    allocator.stats.current_bytes == 0,
                    "injected normalization allocation failure is clean");
    passed &= check(allocator.stats.current_bytes == 0,
                    "normalization test releases every allocation");

    if (passed) {
        puts("PASS: Unicode normalization tests");
        return 0;
    }
    return 1;
}
