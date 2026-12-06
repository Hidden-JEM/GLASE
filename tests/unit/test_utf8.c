/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* UTF-8 decoding (text.h glase_next_codepoint). The API guide promises that
 * GLASE "measures and renders UTF-8 code points". Malformed input must never
 * read past the slice and should follow the WHATWG/Unicode "maximal subpart"
 * practice: replace with U+FFFD and resume at the next byte.
 */
#include "../common/unit_prelude.h"

/* Decode len bytes; return the number of code points and fill out[]. Also
 * checks that the cursor never moves past the end. */
static int decode(const char *bytes, int len, uint32_t *out, int max)
{
    const unsigned char *cursor = (const unsigned char *)bytes;
    const unsigned char *end = cursor + len;
    int n = 0;
    while (cursor < end && n < max) {
        const unsigned char *before = cursor;
        out[n++] = glase_next_codepoint(&cursor, end);
        CHECK(cursor > before);
        CHECK(cursor <= end);
    }
    return n;
}

#define EXPECT_DECODE(bytes, ...) \
    do { \
        const uint32_t expected_[] = {__VA_ARGS__}; \
        uint32_t actual_[32]; \
        int count_ = decode(bytes, (int)sizeof(bytes) - 1, actual_, 32); \
        CHECK_MSG(count_ == TEST_COUNT(expected_), "%s: %d code points, expected %d", \
                  #bytes, count_, TEST_COUNT(expected_)); \
        for (int i_ = 0; i_ < count_ && i_ < TEST_COUNT(expected_); ++i_) \
            CHECK_MSG(actual_[i_] == expected_[i_], "%s[%d] = U+%04X, expected U+%04X", \
                      #bytes, i_, (unsigned)actual_[i_], (unsigned)expected_[i_]); \
    } while (0)

static void ascii_passes_through(void)
{
    EXPECT_DECODE("A", 'A');
    EXPECT_DECODE("Hi!", 'H', 'i', '!');
    EXPECT_DECODE("\x7f", 0x7f);
    {
        uint32_t out[1];
        const char nul[1] = {0};
        CHECK_INT(decode(nul, 1, out, 1), 1);
        CHECK_INT(out[0], 0);
    }
}

static void valid_multibyte_sequences(void)
{
    EXPECT_DECODE("\xc2\x80", 0x80);               /* smallest 2-byte */
    EXPECT_DECODE("\xc3\xa9", 0xe9);               /* é */
    EXPECT_DECODE("\xdf\xbf", 0x7ff);              /* largest 2-byte */
    EXPECT_DECODE("\xe0\xa0\x80", 0x800);          /* smallest 3-byte */
    EXPECT_DECODE("\xe2\x82\xac", 0x20ac);         /* € */
    EXPECT_DECODE("\xed\x9f\xbf", 0xd7ff);         /* just below surrogates */
    EXPECT_DECODE("\xee\x80\x80", 0xe000);         /* just above surrogates */
    EXPECT_DECODE("\xef\xbf\xbd", 0xfffd);
    EXPECT_DECODE("\xef\xbf\xbf", 0xffff);
    EXPECT_DECODE("\xf0\x90\x80\x80", 0x10000);    /* smallest 4-byte */
    EXPECT_DECODE("\xf0\x9f\x98\x80", 0x1f600);    /* 😀 */
    EXPECT_DECODE("\xf4\x8f\xbf\xbf", 0x10ffff);   /* largest code point */
    EXPECT_DECODE("A\xc3\xa9" "B", 'A', 0xe9, 'B');
}

static void invalid_lead_bytes(void)
{
    EXPECT_DECODE("\x80", 0xfffd);                 /* lone continuation */
    EXPECT_DECODE("\xbf" "A", 0xfffd, 'A');
    EXPECT_DECODE("\xc0\x80", 0xfffd, 0xfffd);     /* overlong lead C0 */
    EXPECT_DECODE("\xc1\xbf", 0xfffd, 0xfffd);     /* overlong lead C1 */
    EXPECT_DECODE("\xf5\x80\x80\x80", 0xfffd, 0xfffd, 0xfffd, 0xfffd);
    EXPECT_DECODE("\xff" "A", 0xfffd, 'A');
}

static void overlong_and_out_of_range(void)
{
    EXPECT_DECODE("\xe0\x80\x80", 0xfffd, 0xfffd, 0xfffd);          /* overlong NUL */
    EXPECT_DECODE("\xe0\x9f\xbf", 0xfffd, 0xfffd, 0xfffd);          /* overlong U+7FF */
    EXPECT_DECODE("\xf0\x80\x80\x80", 0xfffd, 0xfffd, 0xfffd, 0xfffd);
    EXPECT_DECODE("\xf0\x8f\xbf\xbf", 0xfffd, 0xfffd, 0xfffd, 0xfffd); /* overlong U+FFFF */
    EXPECT_DECODE("\xf4\x90\x80\x80", 0xfffd, 0xfffd, 0xfffd, 0xfffd); /* U+110000 */
}

static void surrogates_rejected(void)
{
    EXPECT_DECODE("\xed\xa0\x80", 0xfffd, 0xfffd, 0xfffd);   /* U+D800 */
    EXPECT_DECODE("\xed\xbf\xbf", 0xfffd, 0xfffd, 0xfffd);   /* U+DFFF */
}

static void truncated_sequences_stay_in_bounds(void)
{
    /* Each is cut short by the end of the slice. A valid prefix of a
     * sequence (a maximal subpart) decodes as one replacement. */
    EXPECT_DECODE("\xc3", 0xfffd);
    EXPECT_DECODE("\xe2\x82", 0xfffd);
    EXPECT_DECODE("\xf0\x9f\x98", 0xfffd);

    /* Slice ends inside a sequence that continues in memory: the decoder
     * must not look at the bytes past the slice. */
    {
        const char text[] = "\xe2\x82\xac";
        uint32_t out[4];
        CHECK_INT(decode(text, 2, out, 4), 1);
        CHECK_INT(out[0], 0xfffd);
    }
}

static void bad_continuation_consumes_only_lead(void)
{
    /* The ASCII byte after a broken lead must survive. A valid prefix
     * before it is one replacement. */
    EXPECT_DECODE("\xc3" "A", 0xfffd, 'A');
    EXPECT_DECODE("\xe2\x82" "A", 0xfffd, 'A');
    EXPECT_DECODE("\xe2" "A\xac", 0xfffd, 'A', 0xfffd);
    EXPECT_DECODE("\xf0\x9f" "AB", 0xfffd, 'A', 'B');
    /* A new lead byte in continuation position starts a fresh sequence. */
    EXPECT_DECODE("\xc3\xc3\xa9", 0xfffd, 0xe9);
}

int main(void)
{
    CHECK_RUN(ascii_passes_through);
    CHECK_RUN(valid_multibyte_sequences);
    CHECK_RUN(invalid_lead_bytes);
    CHECK_RUN(overlong_and_out_of_range);
    CHECK_RUN(surrogates_rejected);
    CHECK_RUN(truncated_sequences_stay_in_bounds);
    CHECK_RUN(bad_continuation_consumes_only_lead);
    return check_finish("utf8");
}
