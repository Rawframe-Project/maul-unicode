// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// UTF-8, UTF-16 and UTF-32. Validation is compared with an independent
// reference over every one-, two- and three-byte string and a systematic
// set of four-byte strings. The reference decodes by bit layout and then
// checks the value (overlong, surrogate, past U+10FFFF), where the
// library checks byte ranges.

#include "test_harness.h"

#include "maul-unicode/encoding.h"

#include <stdlib.h>
#include <string.h>

// The reference: 1 when bytes[0..length) is exactly one well-formed
// sequence, and its value.
static int ReferenceOne(const uint8_t* bytes, size_t length, uint32_t* valueOut)
{
    size_t expected = bytes[0] < 0x80             ? 1
                      : (bytes[0] & 0xE0) == 0xC0 ? 2
                      : (bytes[0] & 0xF0) == 0xE0 ? 3
                      : (bytes[0] & 0xF8) == 0xF0 ? 4
                                                  : 0;
    if (expected != length)
    {
        return 0;
    }
    uint32_t value = expected == 1 ? bytes[0] : bytes[0] & (0x7Fu >> expected);
    for (size_t i = 1; i < length; i++)
    {
        if ((bytes[i] & 0xC0) != 0x80)
        {
            return 0;
        }
        value = (value << 6) | (bytes[i] & 0x3Fu);
    }
    static const uint32_t minimum[5] = {0, 0, 0x80, 0x800, 0x10000};
    if (value < minimum[length] || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
    {
        return 0;
    }
    *valueOut = value;
    return 1;
}

// 1 when bytes[0..length) is a prefix of some well-formed sequence: some
// completion with continuation bytes makes it one.
static int ReferencePrefix(const uint8_t* bytes, size_t length)
{
    uint8_t candidate[4];
    memcpy(candidate, bytes, length);
    for (size_t total = length; total <= 4; total++)
    {
        size_t missing = total - length;
        uint32_t combinations = missing == 0 ? 1 : 1u << (6 * missing);
        for (uint32_t c = 0; c < combinations; c++)
        {
            for (size_t i = 0; i < missing; i++)
            {
                candidate[length + i] = (uint8_t)(0x80 | ((c >> (6 * i)) & 0x3F));
            }
            uint32_t value;
            if (ReferenceOne(candidate, total, &value))
            {
                return 1;
            }
        }
    }
    return 0;
}

// The reference validation of a whole string: the offset of the first
// error, or length.
static size_t ReferenceFirstError(const uint8_t* bytes, size_t length)
{
    size_t offset = 0;
    while (offset < length)
    {
        size_t size = 0;
        uint32_t value;
        for (size_t k = 1; k <= 4 && offset + k <= length; k++)
        {
            if (ReferenceOne(bytes + offset, k, &value))
            {
                size = k;
                break;
            }
        }
        if (size == 0)
        {
            return offset;
        }
        offset += size;
    }
    return length;
}

static int s_mismatches = 0;

static void Compare(const uint8_t* bytes, size_t length)
{
    muniTextResult result = muniValidateUtf8((const char*)bytes, length);
    size_t expected = ReferenceFirstError(bytes, length);
    bool agree =
        (result.status == muni_success) == (expected == length) && result.offset == expected;
    if (!agree && s_mismatches < 8)
    {
        printf(
            "mismatch: length %zu, bytes %02X %02X %02X %02X, library %d at %zu, reference %zu\n",
            length, bytes[0], length > 1 ? bytes[1] : 0, length > 2 ? bytes[2] : 0,
            length > 3 ? bytes[3] : 0, result.status, result.offset, expected);
    }
    s_mismatches += agree ? 0 : 1;
}

static void TestValidationAgreesOnEveryShortString(void)
{
    uint8_t bytes[4];
    for (uint32_t a = 0; a < 256; a++)
    {
        bytes[0] = (uint8_t)a;
        Compare(bytes, 1);
        for (uint32_t b = 0; b < 256; b++)
        {
            bytes[1] = (uint8_t)b;
            Compare(bytes, 2);
            for (uint32_t c = 0; c < 256; c++)
            {
                bytes[2] = (uint8_t)c;
                Compare(bytes, 3);
            }
        }
    }
    CHECK(s_mismatches == 0, "every string of up to three bytes");
}

static void TestValidationAgreesOnFourByteStrings(void)
{
    static const uint8_t edges[] = {0x00, 0x7F, 0x80, 0x8F, 0x90, 0x9F,
                                    0xA0, 0xBF, 0xC0, 0xF4, 0xFF};
    uint8_t bytes[4];
    s_mismatches = 0;
    for (uint32_t a = 0xE0; a < 256; a++)
    {
        for (uint32_t b = 0; b < 256; b++)
        {
            for (size_t c = 0; c < sizeof(edges); c++)
            {
                for (size_t d = 0; d < sizeof(edges); d++)
                {
                    bytes[0] = (uint8_t)a;
                    bytes[1] = (uint8_t)b;
                    bytes[2] = edges[c];
                    bytes[3] = edges[d];
                    Compare(bytes, 4);
                }
            }
        }
    }
    CHECK(s_mismatches == 0, "four-byte strings over every lead and second byte");
}

static void TestMaximalSubpartsMatchTheReference(void)
{
    int mismatches = 0;
    uint8_t bytes[4] = {0};
    for (uint32_t a = 0x80; a < 256; a++)
    {
        for (uint32_t b = 0; b < 256; b++)
        {
            bytes[0] = (uint8_t)a;
            bytes[1] = (uint8_t)b;
            bytes[2] = 0x41; // an ASCII byte that ends any sequence
            uint32_t codePoint;
            size_t size;
            if (muniDecodeUtf8((const char*)bytes, 3, &codePoint, &size) == muni_success)
            {
                continue;
            }
            size_t expected = ReferencePrefix(bytes, 2) ? 2 : 1;
            mismatches += size == expected ? 0 : 1;
        }
    }
    CHECK(mismatches == 0, "maximal subpart length after each lead and second byte");
}

static void TestErrorKinds(void)
{
    CHECK(muniValidateUtf8("\x80", 1).status == muni_errorUtf8Lead, "lone continuation");
    CHECK(muniValidateUtf8("\xC0\x80", 2).status == muni_errorUtf8Overlong, "C0 80");
    CHECK(muniValidateUtf8("\xE0\x80\x80", 3).status == muni_errorUtf8Overlong, "E0 80 80");
    CHECK(muniValidateUtf8("\xED\xA0\x80", 3).status == muni_errorUtf8Surrogate, "ED A0 80");
    CHECK(muniValidateUtf8("\xF4\x90\x80\x80", 4).status == muni_errorUtf8TooLarge, "F4 90");
    CHECK(muniValidateUtf8("\xF5\x80\x80\x80", 4).status == muni_errorUtf8TooLarge, "F5");
    CHECK(muniValidateUtf8("\xFF", 1).status == muni_errorUtf8Lead, "FF");
    CHECK(muniValidateUtf8("\xE2\x82", 2).status == muni_errorUtf8Truncated, "cut euro sign");
    CHECK(muniValidateUtf8("\xE2\x41\x41", 3).status == muni_errorUtf8Continuation, "E2 41");
    muniTextResult result = muniValidateUtf8("abc\xE2\x82\xAC\xC3", 7);
    CHECK(result.status == muni_errorUtf8Truncated && result.offset == 6, "offset of the error");
    CHECK(muniValidateUtf8(nullptr, 0).status == muni_success, "empty text");
    CHECK(muniValidateUtf8(nullptr, 1).status == muni_errorInvalid, "NULL with a length");
    CHECK(muniValidateUtf16(nullptr, 0).status == muni_success, "empty UTF-16");
    result = muniValidateUtf16(nullptr, 1);
    CHECK(result.status == muni_errorInvalid && result.offset == 0, "NULL units with a length");
}

// Each conversion refuses a NULL input with a nonzero length and leaves
// its output and the count as they were.
static void TestConversionArguments(void)
{
    uint16_t units[2] = {0x7777, 0x7777};
    uint32_t values[2] = {7, 7};
    char bytes[4] = {'x', 'x', 'x', 'x'};
    size_t needed = 7;
    muniTextResult result =
        muniConvertUtf8ToUtf16(nullptr, 1, muni_convertStrict, units, 2, &needed);
    CHECK(result.status == muni_errorInvalid && result.offset == 0 && needed == 7 &&
              units[0] == 0x7777,
          "UTF-8 to UTF-16: no text with a length");
    result = muniConvertUtf16ToUtf8(nullptr, 1, muni_convertStrict, bytes, 4, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7 && bytes[0] == 'x',
          "UTF-16 to UTF-8: no units with a length");
    result = muniConvertUtf8ToUtf32(nullptr, 1, muni_convertReplace, values, 2, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7 && values[0] == 7,
          "UTF-8 to UTF-32: no text with a length");
    result = muniConvertUtf32ToUtf8(nullptr, 1, muni_convertReplace, bytes, 4, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7 && bytes[0] == 'x',
          "UTF-32 to UTF-8: no values with a length");
    const uint16_t a16[1] = {'a'};
    result = muniConvertUtf8ToUtf16("a", 1, muni_convertStrict, nullptr, 2, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7,
          "UTF-8 to UTF-16: no output with a capacity");
    result = muniConvertUtf16ToUtf8(a16, 1, muni_convertStrict, nullptr, 4, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7,
          "UTF-16 to UTF-8: no output with a capacity");
    result = muniConvertUtf8ToUtf32("a", 1, muni_convertStrict, nullptr, 2, &needed);
    CHECK(result.status == muni_errorInvalid && needed == 7,
          "UTF-8 to UTF-32: no output with a capacity");
}

// An empty input may be NULL, and so may its output.
static void TestConversionsOfNothing(void)
{
    size_t needed[4] = {9, 9, 9, 9};
    CHECK(
        muniConvertUtf8ToUtf16(nullptr, 0, muni_convertStrict, nullptr, 0, &needed[0]).status ==
                muni_success &&
            muniConvertUtf16ToUtf8(nullptr, 0, muni_convertStrict, nullptr, 0, &needed[1]).status ==
                muni_success &&
            muniConvertUtf8ToUtf32(nullptr, 0, muni_convertStrict, nullptr, 0, &needed[2]).status ==
                muni_success &&
            muniConvertUtf32ToUtf8(nullptr, 0, muni_convertStrict, nullptr, 0, &needed[3]).status ==
                muni_success,
        "every conversion takes an empty input");
    CHECK(needed[0] == 0 && needed[1] == 0 && needed[2] == 0 && needed[3] == 0,
          "and needs no output for it");
}

// muniDecodeUtf8 refuses no text, a length of 0 and a NULL output, and
// leaves both outputs as they were.
static void TestDecodeArguments(void)
{
    uint32_t codePoint = 7;
    size_t size = 7;
    CHECK(muniDecodeUtf8(nullptr, 1, &codePoint, &size) == muni_errorInvalid && codePoint == 7 &&
              size == 7,
          "no text with a length");
    CHECK(muniDecodeUtf8("a", 0, &codePoint, &size) == muni_errorInvalid && codePoint == 7 &&
              size == 7,
          "a length of 0");
    CHECK(muniDecodeUtf8(nullptr, 0, &codePoint, &size) == muni_errorInvalid && codePoint == 7 &&
              size == 7,
          "no text and a length of 0");
    CHECK(muniDecodeUtf8("a", 1, nullptr, &size) == muni_errorInvalid && size == 7,
          "no code point out");
    CHECK(muniDecodeUtf8("a", 1, &codePoint, nullptr) == muni_errorInvalid && codePoint == 7,
          "no size out");
    CHECK(muniDecodeUtf8("a", 1, &codePoint, &size) == muni_success && codePoint == 'a' &&
              size == 1,
          "the same call with every argument decodes");
}

// muniDecodeUtf16 refuses no text, a length of 0 and a NULL output, and
// leaves both outputs as they were.
static void TestDecodeUtf16Arguments(void)
{
    static const uint16_t a[] = {0x0061};
    uint32_t codePoint = 7;
    size_t size = 7;
    CHECK(muniDecodeUtf16(nullptr, 1, &codePoint, &size) == muni_errorInvalid && codePoint == 7 &&
              size == 7,
          "UTF-16: no text with a length");
    CHECK(muniDecodeUtf16(a, 0, &codePoint, &size) == muni_errorInvalid && codePoint == 7 &&
              size == 7,
          "UTF-16: a length of 0");
    CHECK(muniDecodeUtf16(a, 1, nullptr, &size) == muni_errorInvalid && size == 7,
          "UTF-16: no code point out");
    CHECK(muniDecodeUtf16(a, 1, &codePoint, nullptr) == muni_errorInvalid && codePoint == 7,
          "UTF-16: no size out");
    CHECK(muniDecodeUtf16(a, 1, &codePoint, &size) == muni_success && codePoint == 'a' && size == 1,
          "UTF-16: the same call with every argument decodes");
}

static void TestReplacementFollowsTheStandard(void)
{
    // The example of U+FFFD substitution in chapter 3 of the Unicode
    // Standard: 61 F1 80 80 E1 80 C2 62 80 63 80 BF 64.
    const char text[] = "\x61\xF1\x80\x80\xE1\x80\xC2\x62\x80\x63\x80\xBF\x64";
    const uint32_t expected[] = {0x61,   0xFFFD, 0xFFFD, 0xFFFD, 0x62,
                                 0xFFFD, 0x63,   0xFFFD, 0xFFFD, 0x64};
    uint32_t output[16];
    size_t needed = 0;
    muniTextResult result =
        muniConvertUtf8ToUtf32(text, sizeof(text) - 1, muni_convertReplace, output, 16, &needed);
    CHECK(result.status == muni_success && needed == 10, "ten code points");
    CHECK(memcmp(output, expected, sizeof(expected)) == 0, "the standard's substitution");
}

static void TestConversionsRoundTrip(void)
{
    const char text[] = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z"; // a, e acute, euro, emoji, z
    uint16_t units[16];
    size_t unitCount = 0;
    muniTextResult toUtf16 =
        muniConvertUtf8ToUtf16(text, sizeof(text) - 1, muni_convertStrict, units, 16, &unitCount);
    CHECK(toUtf16.status == muni_success && unitCount == 6, "six UTF-16 units");
    CHECK(units[3] == 0xD83D && units[4] == 0xDE00, "the emoji as a surrogate pair");
    char back[32];
    size_t byteCount = 0;
    muniTextResult toUtf8 =
        muniConvertUtf16ToUtf8(units, unitCount, muni_convertStrict, back, 32, &byteCount);
    CHECK(toUtf8.status == muni_success && byteCount == sizeof(text) - 1, "same length back");
    CHECK(memcmp(back, text, byteCount) == 0, "same bytes back");
    uint32_t codePoints[8];
    size_t codePointCount = 0;
    CHECK(muniConvertUtf8ToUtf32(text, sizeof(text) - 1, muni_convertStrict, codePoints, 8,
                                 &codePointCount)
                      .status == muni_success &&
              codePointCount == 5 && codePoints[3] == 0x1F600,
          "five code points");
    CHECK(
        muniConvertUtf32ToUtf8(codePoints, codePointCount, muni_convertStrict, back, 32, &byteCount)
                    .status == muni_success &&
            byteCount == sizeof(text) - 1 && memcmp(back, text, byteCount) == 0,
        "UTF-32 back to the same bytes");
}

static void TestUtf32Values(void)
{
    const uint32_t values[] = {'a', 0xD800, 0x110000, 'b'};
    char bytes[16];
    size_t needed = 0;
    muniTextResult result =
        muniConvertUtf32ToUtf8(values, 4, muni_convertStrict, bytes, 16, &needed);
    CHECK(result.status == muni_errorUtf32Value && result.offset == 1 && needed == 1,
          "a surrogate is no scalar value");
    result = muniConvertUtf32ToUtf8(values, 4, muni_convertReplace, bytes, 16, &needed);
    CHECK(result.status == muni_success && needed == 8 &&
              memcmp(bytes,
                     "a\xEF\xBF\xBD\xEF\xBF\xBD"
                     "b",
                     8) == 0,
          "each bad value becomes U+FFFD");
    result = muniConvertUtf32ToUtf8(values, 1, muni_convertStrict, nullptr, 4, &needed);
    CHECK(result.status == muni_errorInvalid, "no output buffer with a capacity");
    result = muniConvertUtf32ToUtf8(values + 3, 1, muni_convertStrict, nullptr, 0, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 1, "measuring");
    // The values around the surrogates and past the last code point.
    static const struct
    {
        uint32_t value;
        bool scalar;
    } s_edges[] = {{0xD7FF, true},     {0xD800, false},    {0xDBFF, false},  {0xDC00, false},
                   {0xDFFF, false},    {0xE000, true},     {0x10FFFF, true}, {0x110000, false},
                   {INT32_MAX, false}, {UINT32_MAX, false}};
    bool right = true;
    for (size_t i = 0; i < sizeof(s_edges) / sizeof(s_edges[0]); i++)
    {
        result =
            muniConvertUtf32ToUtf8(&s_edges[i].value, 1, muni_convertStrict, bytes, 16, &needed);
        right = right &&
                result.status == (s_edges[i].scalar ? muni_success : muni_errorUtf32Value) &&
                (needed != 0) == s_edges[i].scalar;
    }
    CHECK(right, "every surrogate and every value past U+10FFFF is refused");
}

static void TestCapacityReportsTheTotal(void)
{
    const char text[] = "\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC"; // three euro signs
    uint16_t units[2];
    size_t needed = 0;
    muniTextResult result =
        muniConvertUtf8ToUtf16(text, sizeof(text) - 1, muni_convertStrict, units, 2, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 3 && result.offset == 6,
          "capacity, three needed, stopped at the third");
    CHECK(units[0] == 0x20AC && units[1] == 0x20AC, "the units that fit are written");
    result =
        muniConvertUtf8ToUtf16(text, sizeof(text) - 1, muni_convertStrict, nullptr, 0, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 3, "measuring with a NULL buffer");
}

// The four conversions in replace mode, by kind: UTF-8 to UTF-16, UTF-16
// to UTF-8, UTF-8 to UTF-32, UTF-32 to UTF-8.
static muniTextResult Convert(int kind, const void* input, size_t length, void* out,
                              size_t capacity, size_t* neededOut)
{
    switch (kind)
    {
    case 0:
        return muniConvertUtf8ToUtf16(input, length, muni_convertReplace, out, capacity, neededOut);
    case 1:
        return muniConvertUtf16ToUtf8(input, length, muni_convertReplace, out, capacity, neededOut);
    case 2:
        return muniConvertUtf8ToUtf32(input, length, muni_convertReplace, out, capacity, neededOut);
    default:
        return muniConvertUtf32ToUtf8(input, length, muni_convertReplace, out, capacity, neededOut);
    }
}

// Converts an input into every capacity up to what it needs. bounds are
// the input's code point boundaries, its start and end included. Each
// call must write the conversion of the input before the last boundary
// whose output fits, nothing after it, report that boundary as the
// offset, and count the whole conversion.
static void CheckStops(int kind, const void* input, const size_t* bounds, size_t count,
                       const char* name)
{
    static const size_t unitSize[4] = {2, 1, 4, 1};
    size_t outputs[16];
    for (size_t k = 0; k < count; k++)
    {
        (void)Convert(kind, input, bounds[k], nullptr, 0, &outputs[k]);
    }
    size_t length = bounds[count - 1];
    size_t total = outputs[count - 1];
    uint32_t full[16];
    size_t needed = 0;
    (void)Convert(kind, input, length, full, sizeof full / unitSize[kind], &needed);
    for (size_t capacity = 0; capacity <= total; capacity++)
    {
        uint32_t out[16];
        memset(out, 0x77, sizeof out);
        muniTextResult result = Convert(kind, input, length, out, capacity, &needed);
        size_t k = count - 1;
        while (outputs[k] > capacity)
        {
            k--;
        }
        muniResult expected = capacity >= total ? muni_success : muni_errorCapacity;
        CHECK(result.status == expected && result.offset == bounds[k] && needed == total, name);
        size_t written = outputs[k] * unitSize[kind];
        CHECK(memcmp(out, full, written) == 0, name);
        bool untouched = true;
        for (size_t i = written; i < sizeof out; i++)
        {
            untouched = untouched && ((const unsigned char*)out)[i] == 0x77;
        }
        CHECK(untouched, name);
    }
}

static void TestCapacityStopsAtACodePoint(void)
{
    // a, é, €, U+1F600, an ill-formed byte, b: one to four bytes each.
    const char utf8[] = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\xFF"
                        "b";
    const size_t utf8Bounds[] = {0, 1, 3, 6, 10, 11, 12};
    CheckStops(0, utf8, utf8Bounds, 7, "UTF-8 to UTF-16 stops at a code point");
    CheckStops(2, utf8, utf8Bounds, 7, "UTF-8 to UTF-32 stops at a code point");
    // The same in UTF-16, the bad byte an unpaired surrogate.
    const uint16_t utf16[] = {'a', 0xE9, 0x20AC, 0xD83D, 0xDE00, 0xD800, 'b'};
    const size_t utf16Bounds[] = {0, 1, 2, 3, 5, 6, 7};
    CheckStops(1, utf16, utf16Bounds, 7, "UTF-16 to UTF-8 stops at a code point");
    // And in UTF-32, the bad value past U+10FFFF.
    const uint32_t utf32[] = {'a', 0xE9, 0x20AC, 0x1F600, 0x110000, 'b'};
    const size_t utf32Bounds[] = {0, 1, 2, 3, 4, 5, 6};
    CheckStops(3, utf32, utf32Bounds, 7, "UTF-32 to UTF-8 stops at a code point");
}

static void TestUtf16Surrogates(void)
{
    const uint16_t lone[] = {0x0061, 0xDC00, 0x0062};
    muniTextResult result = muniValidateUtf16(lone, 3);
    CHECK(result.status == muni_errorUtf16Surrogate && result.offset == 1, "lone low surrogate");
    char bytes[16];
    size_t needed = 0;
    result = muniConvertUtf16ToUtf8(lone, 3, muni_convertReplace, bytes, 16, &needed);
    CHECK(result.status == muni_success && needed == 5, "replaced by U+FFFD");
    CHECK(memcmp(bytes,
                 "a\xEF\xBF\xBD"
                 "b",
                 5) == 0,
          "a, U+FFFD, b");
    const uint16_t last[] = {0xDBFF, 0xDFFF};
    result = muniConvertUtf16ToUtf8(last, 2, muni_convertStrict, bytes, 16, &needed);
    CHECK(result.status == muni_success && needed == 4 && memcmp(bytes, "\xF4\x8F\xBF\xBF", 4) == 0,
          "U+DBFF U+DFFF is U+10FFFF");
    CHECK(muniValidateUtf16(lone, 1).status == muni_success, "nothing past the length is read");
}

// A copy of units in a heap allocation of exactly their length, so
// AddressSanitizer sees a read past the last unit.
static uint16_t* CopyUnits(const uint16_t* units, size_t count)
{
    uint16_t* copy = malloc(count * sizeof(uint16_t));
    if (copy != nullptr)
    {
        memcpy(copy, units, count * sizeof(uint16_t));
    }
    return copy;
}

// Pairs are stepped over whole, a pair in the wrong order or cut by the
// end of the text is refused at its first unit, and strict conversion
// stops there with the bytes of the units before it.
static void TestUtf16Pairs(void)
{
    static const uint16_t paired[] = {0x0061, 0xD83D, 0xDE00, 0x0062};
    uint16_t* units = CopyUnits(paired, 4);
    CHECK(units != nullptr, "allocation");
    if (units == nullptr)
    {
        return;
    }
    muniTextResult result = muniValidateUtf16(units, 4);
    CHECK(result.status == muni_success && result.offset == 4, "a pair between two letters");
    free(units);

    static const uint16_t reversed[] = {0xDE00, 0xD83D};
    units = CopyUnits(reversed, 2);
    CHECK(units != nullptr, "allocation");
    if (units == nullptr)
    {
        return;
    }
    result = muniValidateUtf16(units, 2);
    CHECK(result.status == muni_errorUtf16Surrogate && result.offset == 0,
          "low before high is refused at the low surrogate");
    free(units);

    static const uint16_t cut[] = {0x0061, 0xD83D};
    units = CopyUnits(cut, 2);
    CHECK(units != nullptr, "allocation");
    if (units == nullptr)
    {
        return;
    }
    result = muniValidateUtf16(units, 2);
    CHECK(result.status == muni_errorUtf16Surrogate && result.offset == 1,
          "a high surrogate at the end is refused without a read past it");
    free(units);

    static const uint16_t lone[] = {0x0061, 0x00E9, 0xD800, 0x0063};
    units = CopyUnits(lone, 4);
    CHECK(units != nullptr, "allocation");
    if (units == nullptr)
    {
        return;
    }
    char bytes[8];
    memset(bytes, 'x', sizeof(bytes));
    size_t needed = 0;
    result = muniConvertUtf16ToUtf8(units, 4, muni_convertStrict, bytes, sizeof(bytes), &needed);
    CHECK(result.status == muni_errorUtf16Surrogate && result.offset == 2 && needed == 3 &&
              memcmp(bytes, "a\xC3\xA9x", 4) == 0,
          "strict conversion stops at the surrogate with the bytes before it");
    memset(bytes, 'x', sizeof(bytes));
    result = muniConvertUtf16ToUtf8(units, 4, muni_convertStrict, bytes, 2, &needed);
    CHECK(result.status == muni_errorUtf16Surrogate && result.offset == 2 && needed == 3 &&
              memcmp(bytes, "axx", 3) == 0,
          "the bytes before the surrogate are written as far as they fit");
    free(units);
}

// muniDecodeUtf16 takes a pair whole and anything else one unit at a
// time: an unpaired surrogate is U+FFFD and one unit, as conversion
// replaces it, and a high surrogate at the end is decoded without a read
// past it. Every unit before an "a" and every high surrogate before every
// low one decode as conversion to UTF-8 reads them.
static void TestDecodeUtf16(void)
{
    static const struct
    {
        uint16_t units[2];
        size_t length;
        muniResult status;
        uint32_t codePoint;
        size_t size;
        const char* what;
    } s_cases[] = {
        {{0xD83D, 0xDE00}, 2, muni_success, 0x1F600, 2, "a pair"},
        {{0xDBFF, 0xDFFF}, 2, muni_success, 0x10FFFF, 2, "the last pair"},
        {{0xD83D, 0x0061}, 2, muni_errorUtf16Surrogate, 0xFFFD, 1, "a high surrogate alone"},
        {{0xDE00, 0xD83D}, 2, muni_errorUtf16Surrogate, 0xFFFD, 1, "a pair in the wrong order"},
        {{0xD83D, 0}, 1, muni_errorUtf16Surrogate, 0xFFFD, 1, "a high surrogate at the end"},
        {{0xFFFD, 0}, 1, muni_success, 0xFFFD, 1, "U+FFFD itself"},
        {{0xFFFF, 0}, 1, muni_success, 0xFFFF, 1, "a noncharacter"},
    };
    for (size_t i = 0; i < sizeof(s_cases) / sizeof(s_cases[0]); i++)
    {
        uint16_t* units = CopyUnits(s_cases[i].units, s_cases[i].length);
        uint32_t codePoint = 0;
        size_t size = 0;
        CHECK(units != nullptr &&
                  muniDecodeUtf16(units, s_cases[i].length, &codePoint, &size) ==
                      s_cases[i].status &&
                  codePoint == s_cases[i].codePoint && size == s_cases[i].size,
              s_cases[i].what);
        free(units);
    }
    size_t failures = 0;
    for (uint32_t high = 0; high <= 0xFFFF; high++)
    {
        uint32_t lowFirst = high >= 0xD800 && high <= 0xDBFF ? 0xDC00 : 0x0061;
        uint32_t lowLast = high >= 0xD800 && high <= 0xDBFF ? 0xDFFF : 0x0061;
        for (uint32_t low = lowFirst; low <= lowLast; low++)
        {
            uint16_t units[2] = {(uint16_t)high, (uint16_t)low};
            uint32_t codePoint = 0;
            size_t size = 0;
            muniResult status = muniDecodeUtf16(units, 2, &codePoint, &size);
            char bytes[8];
            char encoded[4];
            size_t needed = 0;
            size_t encodedSize = 0;
            bool same =
                muniConvertUtf16ToUtf8(units, size, muni_convertReplace, bytes, sizeof(bytes),
                                       &needed)
                        .status == muni_success &&
                muniEncodeUtf8(codePoint, encoded, sizeof(encoded), &encodedSize) == muni_success &&
                needed == encodedSize && memcmp(bytes, encoded, needed) == 0 &&
                (status == muni_success) == (muniValidateUtf16(units, size).status == muni_success);
            failures += same ? 0 : 1;
        }
    }
    CHECK(failures == 0, "every unit and every pair decode as conversion reads them");
}

// Strict conversion from UTF-8 stops at the first error with its offset
// and the units or code points of the text before it. The text is a heap
// allocation of exactly its length.
static void TestStrictUtf8Errors(void)
{
    static const char source[] = "a\xC3\xA9\xF0\x9F\x98\x80\xFF"
                                 "b";
    size_t length = sizeof(source) - 1;
    char* text = malloc(length);
    CHECK(text != nullptr, "allocation");
    if (text == nullptr)
    {
        return;
    }
    memcpy(text, source, length);
    uint16_t units[8];
    size_t needed = 0;
    muniTextResult result =
        muniConvertUtf8ToUtf16(text, length, muni_convertStrict, units, 8, &needed);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 7 && needed == 4 &&
              units[0] == 0x61 && units[1] == 0xE9 && units[2] == 0xD83D && units[3] == 0xDE00,
          "UTF-16: the four units before the FF");
    uint32_t codePoints[8];
    result = muniConvertUtf8ToUtf32(text, length, muni_convertStrict, codePoints, 8, &needed);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 7 && needed == 3 &&
              codePoints[0] == 0x61 && codePoints[1] == 0xE9 && codePoints[2] == 0x1F600,
          "UTF-32: the three code points before the FF");
    result = muniConvertUtf8ToUtf32(text, 6, muni_convertStrict, codePoints, 8, &needed);
    CHECK(result.status == muni_errorUtf8Truncated && result.offset == 3 && needed == 2,
          "a code point cut by the length");
    free(text);
}

static void TestEncode(void)
{
    char bytes[4];
    size_t size = 0;
    CHECK(muniEncodeUtf8(0x1F600, bytes, sizeof(bytes), &size) == muni_success && size == 4,
          "four bytes");
    CHECK(memcmp(bytes, "\xF0\x9F\x98\x80", 4) == 0, "U+1F600");
    CHECK(muniEncodeUtf8(0xD800, bytes, sizeof(bytes), &size) == muni_errorInvalid,
          "a surrogate is refused");
    CHECK(muniEncodeUtf8(0x110000, bytes, sizeof(bytes), &size) == muni_errorInvalid,
          "past U+10FFFF");
    CHECK(muniEncodeUtf8(0xDFFF, bytes, sizeof(bytes), &size) == muni_errorInvalid,
          "the last surrogate");
    CHECK(muniEncodeUtf8(0xE000, bytes, sizeof(bytes), &size) == muni_success && size == 3,
          "the first code point after the surrogates");
}

// The output's capacity bounds every write: an encoding that does not
// fit writes nothing and reports its length, and a NULL output with
// capacity 0 measures. The outputs are heap allocations of exactly their
// capacity, so AddressSanitizer sees a byte written past it.
static void TestEncodeCapacity(void)
{
    static const struct
    {
        uint32_t codePoint;
        size_t size;
    } cases[] = {{0x41, 1}, {0xE9, 2}, {0x20AC, 3}, {0x1F600, 4}};
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        size_t size = 0;
        CHECK(muniEncodeUtf8(cases[i].codePoint, nullptr, 0, &size) == muni_errorCapacity &&
                  size == cases[i].size,
              "a NULL output with capacity 0 measures");
        char* exact = malloc(cases[i].size);
        CHECK(exact != nullptr, "allocation");
        if (exact == nullptr)
        {
            continue;
        }
        size = 0;
        CHECK(muniEncodeUtf8(cases[i].codePoint, exact, cases[i].size, &size) == muni_success &&
                  size == cases[i].size,
              "an output of exactly the encoding's length");
        free(exact);
        if (cases[i].size == 1)
        {
            continue;
        }
        size_t room = cases[i].size - 1;
        char* shorter = malloc(room);
        CHECK(shorter != nullptr, "allocation");
        if (shorter == nullptr)
        {
            continue;
        }
        memset(shorter, 'x', room);
        size = 0;
        CHECK(muniEncodeUtf8(cases[i].codePoint, shorter, room, &size) == muni_errorCapacity &&
                  size == cases[i].size,
              "one byte short is refused with the length it needs");
        bool untouched = true;
        for (size_t j = 0; j < room; ++j)
        {
            untouched = untouched && shorter[j] == 'x';
        }
        CHECK(untouched, "nothing is written when the encoding does not fit");
        free(shorter);
    }
    char bytes[4] = {'x', 'x', 'x', 'x'};
    size_t size = 7;
    CHECK(muniEncodeUtf8(0x41, nullptr, 1, &size) == muni_errorInvalid && size == 7,
          "a NULL output with a capacity is invalid and leaves the size");
    CHECK(muniEncodeUtf8(0x41, bytes, sizeof(bytes), nullptr) == muni_errorInvalid &&
              bytes[0] == 'x',
          "a NULL size is invalid and writes nothing");
    CHECK(muniEncodeUtf8(0xD800, bytes, sizeof(bytes), &size) == muni_errorInvalid && size == 7 &&
              bytes[0] == 'x',
          "a surrogate leaves both outputs");
}

// Output that fits exactly: every conversion succeeds and writes all of
// it, and none writes past the capacity given.
static void TestExactFit(void)
{
    const char emoji[] = "\xF0\x9F\x98\x80"; // U+1F600, two UTF-16 units
    uint16_t units[3] = {0, 0, 0xFFFF};
    size_t needed = 0;
    muniTextResult result = muniConvertUtf8ToUtf16(emoji, 4, muni_convertStrict, units, 2, &needed);
    CHECK(result.status == muni_success && needed == 2 && units[0] == 0xD83D &&
              units[1] == 0xDE00 && units[2] == 0xFFFF,
          "a surrogate pair into two units");
    const uint16_t euro[] = {0x20AC};
    char bytes[4] = {0, 0, 0, 'x'};
    result = muniConvertUtf16ToUtf8(euro, 1, muni_convertStrict, bytes, 3, &needed);
    CHECK(result.status == muni_success && needed == 3 && memcmp(bytes, "\xE2\x82\xACx", 4) == 0,
          "three bytes into three");
    uint32_t codePoints[3] = {0, 0, 0xFFFFFFFF};
    result = muniConvertUtf8ToUtf32("ab", 2, muni_convertStrict, codePoints, 2, &needed);
    CHECK(result.status == muni_success && needed == 2 && codePoints[0] == 'a' &&
              codePoints[1] == 'b' && codePoints[2] == 0xFFFFFFFF,
          "two code points into two");
    result = muniConvertUtf8ToUtf32("abc", 3, muni_convertStrict, codePoints, 2, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 3 && codePoints[2] == 0xFFFFFFFF,
          "one too many: nothing past the capacity");
}

// Prefixes of mixed text cut at every length, including inside a code
// point, then three bytes of edge values: errors and truncations land on
// either side of the validator's chunk and ASCII-run boundaries.
// Each conversion also refuses a NULL neededOut and a mode that is
// neither strict nor replace, and then writes nothing.
static void TestConversionRefusals(void)
{
    const uint16_t a16[1] = {'a'};
    const uint32_t a32[1] = {'a'};
    uint16_t units[2] = {0x7777, 0x7777};
    uint32_t values[2] = {7, 7};
    char bytes[4] = {'x', 'x', 'x', 'x'};
    size_t needed = 7;
    CHECK(muniConvertUtf8ToUtf16("a", 1, muni_convertStrict, units, 2, nullptr).status ==
                  muni_errorInvalid &&
              units[0] == 0x7777,
          "UTF-8 to UTF-16: no needed size out");
    CHECK(muniConvertUtf16ToUtf8(a16, 1, muni_convertStrict, bytes, 4, nullptr).status ==
                  muni_errorInvalid &&
              bytes[0] == 'x',
          "UTF-16 to UTF-8: no needed size out");
    CHECK(muniConvertUtf8ToUtf32("a", 1, muni_convertStrict, values, 2, nullptr).status ==
                  muni_errorInvalid &&
              values[0] == 7,
          "UTF-8 to UTF-32: no needed size out");
    CHECK(muniConvertUtf32ToUtf8(a32, 1, muni_convertStrict, bytes, 4, nullptr).status ==
                  muni_errorInvalid &&
              bytes[0] == 'x',
          "UTF-32 to UTF-8: no needed size out");
    muniConvertMode unknown = 2;
    CHECK(muniConvertUtf8ToUtf16("a", 1, unknown, units, 2, &needed).status == muni_errorInvalid &&
              needed == 7 && units[0] == 0x7777,
          "UTF-8 to UTF-16: an unknown mode");
    CHECK(muniConvertUtf16ToUtf8(a16, 1, unknown, bytes, 4, &needed).status == muni_errorInvalid &&
              needed == 7 && bytes[0] == 'x',
          "UTF-16 to UTF-8: an unknown mode");
    CHECK(muniConvertUtf8ToUtf32("a", 1, unknown, values, 2, &needed).status == muni_errorInvalid &&
              needed == 7 && values[0] == 7,
          "UTF-8 to UTF-32: an unknown mode");
    CHECK(muniConvertUtf32ToUtf8(a32, 1, unknown, bytes, 4, &needed).status == muni_errorInvalid &&
              needed == 7 && bytes[0] == 'x',
          "UTF-32 to UTF-8: an unknown mode");
}

static void TestValidationAgreesAfterLongPrefixes(void)
{
    static const uint8_t edges[] = {0x00, 0x7F, 0x80, 0x9F, 0xA0, 0xBF, 0xC1, 0xC2,
                                    0xDF, 0xE0, 0xED, 0xEF, 0xF0, 0xF4, 0xF5, 0xFF};
    static const char unit[] = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"; // a, e acute, euro, emoji
    uint8_t bytes[80];
    size_t prefix = 0;
    while (prefix + sizeof(unit) - 1 <= 72)
    {
        memcpy(bytes + prefix, unit, sizeof(unit) - 1);
        prefix += sizeof(unit) - 1;
    }
    int before = s_mismatches;
    uint8_t tail[80 + 3];
    for (size_t length = 0; length <= prefix; length++)
    {
        memcpy(tail, bytes, length);
        for (size_t a = 0; a < sizeof(edges); a++)
        {
            for (size_t b = 0; b < sizeof(edges); b++)
            {
                for (size_t c = 0; c < sizeof(edges); c++)
                {
                    tail[length] = edges[a];
                    tail[length + 1] = edges[b];
                    tail[length + 2] = edges[c];
                    Compare(tail, length + 3);
                }
            }
        }
    }
    CHECK(s_mismatches == before, "errors after prefixes of every length");
}

// A kind is an int32_t, so a caller can pass a negative one; every call
// that takes a kind refuses -1 and INT32_MIN as it refuses a kind past the
// last, and leaves its outputs as they were.
static const int32_t s_negative[] = {-1, INT32_MIN};

static void TestNegativeModes(void)
{
    bool refused = true;
    for (size_t i = 0; i < sizeof(s_negative) / sizeof(s_negative[0]); i++)
    {
        muniConvertMode mode = s_negative[i];
        uint16_t units[4] = {7, 7, 7, 7};
        uint32_t codePoints[4] = {7, 7, 7, 7};
        char bytes[4] = {7, 7, 7, 7};
        size_t needed = 99;
        refused =
            refused &&
            muniConvertUtf8ToUtf16("a", 1, mode, units, 4, &needed).status == muni_errorInvalid &&
            muniConvertUtf8ToUtf32("a", 1, mode, codePoints, 4, &needed).status ==
                muni_errorInvalid &&
            muniConvertUtf16ToUtf8(units, 1, mode, bytes, 4, &needed).status == muni_errorInvalid &&
            muniConvertUtf32ToUtf8(codePoints, 1, mode, bytes, 4, &needed).status ==
                muni_errorInvalid &&
            needed == 99 && units[0] == 7 && codePoints[0] == 7 && bytes[0] == 7;
    }
    CHECK(refused, "every conversion refuses a negative mode");
}

// The repair of text by the replacing conversions: to UTF-32 and back.
static size_t ReferenceRepair(const char* text, size_t length, char* output, size_t capacity)
{
    uint32_t* codePoints = malloc((length + 1) * sizeof(uint32_t));
    size_t count = 0;
    size_t needed = 0;
    bool converted =
        codePoints != nullptr &&
        muniConvertUtf8ToUtf32(text, length, muni_convertReplace, codePoints, length, &count)
                .status == muni_success &&
        muniConvertUtf32ToUtf8(codePoints, count, muni_convertReplace, output, capacity, &needed)
                .status == muni_success;
    free(codePoints);
    return converted ? needed : SIZE_MAX;
}

// Repairs text in a heap buffer of exactly capacity bytes, so that
// AddressSanitizer sees a write past it, and checks the result against
// the reference: the repaired text when it fits, and otherwise the
// length it needs with the text left as it was. Returns the number of
// mismatches.
static int CheckRepair(const char* text, size_t length, size_t capacity)
{
    char expected[64];
    size_t expectedLength = ReferenceRepair(text, length, expected, sizeof(expected));
    char* buffer = malloc(capacity + 1);
    if (buffer == nullptr || expectedLength == SIZE_MAX)
    {
        free(buffer);
        return 1;
    }
    memset(buffer, 'x', capacity + 1);
    memcpy(buffer, text, length);
    size_t repaired = 99;
    muniResult status = muniRepairUtf8(buffer, length, capacity, &repaired);
    int mismatches = repaired == expectedLength ? 0 : 1;
    if (expectedLength <= capacity)
    {
        mismatches += status == muni_success ? 0 : 1;
        mismatches += memcmp(buffer, expected, expectedLength) == 0 ? 0 : 1;
    }
    else
    {
        mismatches += status == muni_errorCapacity ? 0 : 1;
        mismatches += memcmp(buffer, text, length) == 0 ? 0 : 1;
    }
    size_t untouched = status == muni_success ? expectedLength : length;
    for (size_t i = untouched; i < capacity; i++)
    {
        mismatches += buffer[i] == 'x' ? 0 : 1;
    }
    free(buffer);
    return mismatches;
}

static void TestRepairFollowsTheStandard(void)
{
    // Chapter 3's example: ten code points, six of them U+FFFD.
    const char text[] = "\x61\xF1\x80\x80\xE1\x80\xC2\x62\x80\x63\x80\xBF\x64";
    const char expected[] = "a\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"
                            "b\xEF\xBF\xBD"
                            "c\xEF\xBF\xBD\xEF\xBF\xBD"
                            "d";
    char buffer[64];
    memcpy(buffer, text, sizeof(text) - 1);
    size_t repaired = 0;
    muniResult status = muniRepairUtf8(buffer, sizeof(text) - 1, sizeof(buffer), &repaired);
    CHECK(status == muni_success && repaired == sizeof(expected) - 1 &&
              memcmp(buffer, expected, repaired) == 0,
          "repair: the standard's substitution");
}

// Every string of up to two bytes between two ASCII letters, and after a
// three-byte sequence, in a buffer of exactly the length it needs, of one
// byte less, and of three times its length.
static void TestRepairAgreesWithConversion(void)
{
    int mismatches = 0;
    char text[8];
    // Values below 0x100 are the one-byte strings, the rest the two-byte
    // strings, first byte high.
    for (uint32_t value = 0; value < 0x10100; value++)
    {
        size_t size = value < 0x100 ? 1 : 2;
        uint32_t string = size == 1 ? value : value - 0x100;
        uint8_t bytes[2] = {(uint8_t)(size == 1 ? string : string >> 8), (uint8_t)(string & 0xFF)};
        for (int prefix = 0; prefix < 2; prefix++)
        {
            size_t length = 0;
            if (prefix == 0)
            {
                text[length++] = 'a';
            }
            else
            {
                memcpy(text, "\xE2\x82\xAC", 3);
                length = 3;
            }
            memcpy(text + length, bytes, size);
            length += size;
            text[length++] = 'b';
            char expected[64];
            size_t needed = ReferenceRepair(text, length, expected, sizeof(expected));
            mismatches += CheckRepair(text, length, needed);
            mismatches += needed > length ? CheckRepair(text, length, needed - 1) : 0;
            mismatches += CheckRepair(text, length, 3 * length);
        }
    }
    CHECK(mismatches == 0, "repair agrees with the replacing conversions");
}

static void TestRepairGrowth(void)
{
    // A subpart of one byte grows by two, of two bytes by one, of three by
    // none; a cut sequence at the end is a subpart too.
    const struct
    {
        const char* text;
        size_t length;
        size_t repaired;
    } cases[] = {
        {"\x80", 1, 3},           {"\xFF\xFF", 2, 6},
        {"\xE2\x82", 2, 3},       {"\xF1\x80\x80", 3, 3},
        {"ab\xF0\x9F\x98", 5, 5}, {"\xC0\xAF", 2, 6},
        {"\xED\xA0\x80", 3, 9},   {"", 0, 0},
        {"plain", 5, 5},
    };
    int mismatches = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        mismatches += CheckRepair(cases[i].text, cases[i].length, cases[i].repaired);
        mismatches += CheckRepair(cases[i].text, cases[i].length, 3 * cases[i].length + 2);
        char buffer[16];
        memcpy(buffer, cases[i].text, cases[i].length);
        size_t repaired = 0;
        mismatches +=
            muniRepairUtf8(buffer, cases[i].length, sizeof(buffer), &repaired) == muni_success &&
                    repaired == cases[i].repaired
                ? 0
                : 1;
    }
    CHECK(mismatches == 0, "repair grows each subpart to three bytes");
}

static void TestRepairArguments(void)
{
    char buffer[8] = "a\x80";
    size_t repaired = 99;
    CHECK(muniRepairUtf8(buffer, 2, 8, nullptr) == muni_errorInvalid &&
              memcmp(buffer, "a\x80", 2) == 0,
          "repair: NULL lengthOut");
    CHECK(muniRepairUtf8(nullptr, 0, 1, &repaired) == muni_errorInvalid && repaired == 99,
          "repair: NULL bytes with a capacity");
    CHECK(muniRepairUtf8(buffer, 2, 1, &repaired) == muni_errorInvalid && repaired == 99 &&
              memcmp(buffer, "a\x80", 2) == 0,
          "repair: a capacity below the length");
    CHECK(muniRepairUtf8(nullptr, 0, 0, &repaired) == muni_success && repaired == 0,
          "repair: no text");
    CHECK(muniRepairUtf8(buffer, 2, 3, &repaired) == muni_errorCapacity && repaired == 4 &&
              memcmp(buffer, "a\x80", 2) == 0,
          "repair: capacity reports the length needed and leaves the text");
}

int main(void)
{
    TestValidationAgreesOnEveryShortString();
    TestValidationAgreesAfterLongPrefixes();
    TestValidationAgreesOnFourByteStrings();
    TestMaximalSubpartsMatchTheReference();
    TestErrorKinds();
    TestConversionArguments();
    TestConversionsOfNothing();
    TestDecodeArguments();
    TestDecodeUtf16Arguments();
    TestReplacementFollowsTheStandard();
    TestConversionsRoundTrip();
    TestUtf32Values();
    TestCapacityReportsTheTotal();
    TestCapacityStopsAtACodePoint();
    TestUtf16Surrogates();
    TestUtf16Pairs();
    TestDecodeUtf16();
    TestStrictUtf8Errors();
    TestEncode();
    TestEncodeCapacity();
    TestExactFit();
    TestConversionRefusals();
    TestNegativeModes();
    TestRepairFollowsTheStandard();
    TestRepairAgreesWithConversion();
    TestRepairGrowth();
    TestRepairArguments();
    return s_failures == 0 ? 0 : 1;
}
