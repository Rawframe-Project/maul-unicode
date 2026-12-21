// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The bidi algorithm against BidiCharacterTest.txt (code points, with
// brackets) and BidiTest.txt (bidi classes, which the test turns into
// one representative code point each). Levels are compared after rule L1
// and the visual order through muniReorderBidiLine, both over the whole
// paragraph as one line, as the files expect.

#include "test_harness.h"

#include "maul-unicode/bidi.h"
#include "maul-unicode/encoding.h"
#include "maul-unicode/properties.h"

#include <stdlib.h>
#include <string.h>

#define MAX_CODE_POINTS 256
#define NO_LEVEL        0xFF

// One case: its code points as UTF-8, and what the file expects.
typedef struct Case
{
    char text[MAX_CODE_POINTS * 4];
    size_t length;
    size_t offsets[MAX_CODE_POINTS + 1]; // byte offset of each code point
    size_t count;
    uint8_t expectedLevels[MAX_CODE_POINTS]; // NO_LEVEL for x
    size_t expectedOrder[MAX_CODE_POINTS];
    size_t orderCount;
} Case;

static bool AddCodePoint(Case* c, uint32_t codePoint)
{
    size_t size = 0;
    if (c->count == MAX_CODE_POINTS ||
        muniEncodeUtf8(codePoint, c->text + c->length, sizeof(c->text) - c->length, &size) !=
            muni_success)
    {
        return false;
    }
    c->offsets[c->count++] = c->length;
    c->length += size;
    c->offsets[c->count] = c->length;
    return true;
}

// Parses space-separated levels, with x for none.
static bool ParseLevels(const char* text, Case* c)
{
    size_t count = 0;
    while (*text != '\0' && *text != ';' && *text != '\n')
    {
        if (*text == ' ' || *text == '\t')
        {
            text += 1;
            continue;
        }
        if (count == MAX_CODE_POINTS)
        {
            return false;
        }
        if (*text == 'x')
        {
            c->expectedLevels[count++] = NO_LEVEL;
            text += 1;
            continue;
        }
        char* end = nullptr;
        c->expectedLevels[count++] = (uint8_t)strtoul(text, &end, 10);
        text = end;
    }
    return count == c->count;
}

static void ParseOrder(const char* text, Case* c)
{
    c->orderCount = 0;
    while (*text != '\0' && *text != '\n' && *text != ';')
    {
        if (*text == ' ' || *text == '\t')
        {
            text += 1;
            continue;
        }
        char* end = nullptr;
        c->expectedOrder[c->orderCount++] = strtoul(text, &end, 10);
        text = end;
    }
}

static uint8_t s_lineLevels[MAX_CODE_POINTS * 4];

// The base direction of a text whose paragraph level muniResolveBidi
// found with muni_bidiAuto: right to left exactly when that level is 1,
// found at a strong character of its direction, or, with none, at the
// end of the paragraph or its separator.
static bool BaseDirectionAgrees(const char* text, size_t length, uint8_t paragraphLevel)
{
    muniBidiDirection direction = 99;
    size_t offset = SIZE_MAX;
    if (muniGetBaseDirection(text, length, &direction, &offset) != muni_success || offset > length)
    {
        return false;
    }
    if (direction == muni_bidiAuto)
    {
        uint32_t codePoint = 0;
        size_t size = 0;
        return paragraphLevel == 0 &&
               (offset == length || (muniDecodeUtf8(text + offset, length - offset, &codePoint,
                                                    &size) == muni_success &&
                                     muniGetBidiClass(codePoint) == muni_bcB));
    }
    uint32_t codePoint = 0;
    size_t size = 0;
    if (offset == length ||
        muniDecodeUtf8(text + offset, length - offset, &codePoint, &size) != muni_success)
    {
        return false;
    }
    muniBidiClass type = muniGetBidiClass(codePoint);
    return direction == muni_bidiRightToLeft
               ? paragraphLevel == 1 && (type == muni_bcR || type == muni_bcAl)
               : direction == muni_bidiLeftToRight && paragraphLevel == 0 && type == muni_bcL;
}

// Resolves the case into the buffers given and compares levels and order.
static bool Resolved(const Case* c, const char* text, uint8_t* levels, uint8_t* workspace,
                     muniBidiRun** runsOut, muniBidiDirection direction, int expectedParagraphLevel)
{
    uint8_t* lineLevels = s_lineLevels;
    size_t paragraphLength = 0;
    uint8_t paragraphLevel = 0;
    if (muniResolveBidi(text, c->length, direction, levels, workspace, &paragraphLength,
                        &paragraphLevel) != muni_success ||
        paragraphLength != c->length ||
        (expectedParagraphLevel >= 0 && paragraphLevel != expectedParagraphLevel) ||
        (direction == muni_bidiAuto && !BaseDirectionAgrees(text, c->length, paragraphLevel)))
    {
        return false;
    }
    size_t runCount = 0;
    muniResult measured =
        muniReorderBidiLine(text, levels, c->length, paragraphLevel, nullptr, 0, &runCount);
    if ((measured != muni_errorCapacity && runCount != 0) || runCount == 0)
    {
        return false;
    }
    muniBidiRun* runs = malloc(runCount * sizeof(muniBidiRun));
    *runsOut = runs;
    size_t written = 0;
    if (runs == nullptr ||
        muniReorderBidiLine(text, levels, c->length, paragraphLevel, runs, runCount, &written) !=
            muni_success ||
        written != runCount)
    {
        return false;
    }
    for (size_t r = 0; r < runCount; r++)
    {
        memset(lineLevels + runs[r].start, runs[r].level, runs[r].length);
    }
    size_t visual = 0;
    for (size_t r = 0; r < runCount; r++)
    {
        bool reversed = (runs[r].level & 1) != 0;
        for (size_t k = 0; k < c->count; k++)
        {
            size_t i = reversed ? c->count - 1 - k : k;
            if (c->offsets[i] < runs[r].start || c->offsets[i] >= runs[r].start + runs[r].length ||
                c->expectedLevels[i] == NO_LEVEL)
            {
                continue;
            }
            if (visual >= c->orderCount || c->expectedOrder[visual] != i)
            {
                return false;
            }
            visual += 1;
        }
    }
    for (size_t i = 0; i < c->count; i++)
    {
        if (c->expectedLevels[i] != NO_LEVEL && lineLevels[c->offsets[i]] != c->expectedLevels[i])
        {
            return false;
        }
    }
    return visual == c->orderCount;
}

// Resolves the case and compares levels and order. The text, levels,
// workspace and runs each sit alone in a heap allocation of exactly their
// size, so that AddressSanitizer sees any access past them, and the runs
// are counted first and then written into an array that fits exactly.
static bool Check(const Case* c, muniBidiDirection direction, int expectedParagraphLevel)
{
    size_t length = c->length;
    char* text = malloc(length);
    uint8_t* levels = malloc(length);
    uint8_t* workspace = malloc(length);
    muniBidiRun* runs = nullptr;
    bool passed = false;
    if (text != nullptr && levels != nullptr && workspace != nullptr)
    {
        memcpy(text, c->text, length);
        passed = Resolved(c, text, levels, workspace, &runs, direction, expectedParagraphLevel);
    }
    free(runs);
    free(workspace);
    free(levels);
    free(text);
    return passed;
}

static char* NextField(char* text)
{
    char* separator = strchr(text, ';');
    return separator != nullptr ? separator + 1 : nullptr;
}

// BidiCharacterTest.txt: code points; direction; paragraph level; levels;
// order.
static bool RunCharacterLine(char* line, Case* c)
{
    memset(c, 0, sizeof(*c));
    char* cursor = line;
    while (*cursor != ';')
    {
        char* end = nullptr;
        unsigned long codePoint = strtoul(cursor, &end, 16);
        if (end == cursor)
        {
            cursor += 1;
            continue;
        }
        if (!AddCodePoint(c, (uint32_t)codePoint))
        {
            return false;
        }
        cursor = end;
    }
    char* direction = NextField(line);
    char* paragraphLevel = NextField(direction);
    char* levels = NextField(paragraphLevel);
    char* order = NextField(levels);
    if (order == nullptr || !ParseLevels(levels, c))
    {
        return false;
    }
    ParseOrder(order, c);
    static const muniBidiDirection directions[3] = {muni_bidiLeftToRight, muni_bidiRightToLeft,
                                                    muni_bidiAuto};
    return Check(c, directions[atoi(direction) % 3], atoi(paragraphLevel));
}

static void TestCharacterFile(void)
{
    FILE* file = fopen(MUNI_UCD_DATA "/BidiCharacterTest.txt", "r");
    CHECK(file != nullptr, "BidiCharacterTest.txt opens");
    if (file == nullptr)
    {
        return;
    }
    static char line[8192];
    static Case c;
    int cases = 0;
    int failures = 0;
    int lineNumber = 0;
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        lineNumber += 1;
        if (line[0] == '#' || line[0] == '\n')
        {
            continue;
        }
        cases += 1;
        if (!RunCharacterLine(line, &c))
        {
            if (failures < 10)
            {
                printf("BidiCharacterTest.txt:%d: %s", lineNumber, line);
            }
            failures += 1;
        }
    }
    fclose(file);
    printf("BidiCharacterTest.txt: %d cases, %d failures\n", cases, failures);
    CHECK(cases > 90000 && failures == 0, "every BidiCharacterTest case");
}

// A code point of each bidi class, in the order of the muni_bc values.
static const char* const s_classNames[] = {"L",   "R",   "AL",  "EN",  "ES",  "ET",  "AN",  "CS",
                                           "NSM", "BN",  "B",   "S",   "WS",  "ON",  "LRE", "LRO",
                                           "RLE", "RLO", "PDF", "LRI", "RLI", "FSI", "PDI"};
static const uint32_t s_classSamples[] = {
    0x0061, 0x05D0, 0x0627, 0x0031, 0x002B, 0x0023, 0x0660, 0x002C, 0x0300, 0x00AD, 0x2029, 0x0009,
    0x0020, 0x0021, 0x202A, 0x202D, 0x202B, 0x202E, 0x202C, 0x2066, 0x2067, 0x2068, 0x2069};

static bool ParseClasses(char* text, Case* c)
{
    c->count = 0;
    c->length = 0;
    char* token = strtok(text, " \t");
    while (token != nullptr)
    {
        size_t k = 0;
        while (k < sizeof(s_classSamples) / sizeof(s_classSamples[0]) &&
               strcmp(token, s_classNames[k]) != 0)
        {
            k += 1;
        }
        if (k == sizeof(s_classSamples) / sizeof(s_classSamples[0]) ||
            !AddCodePoint(c, s_classSamples[k]))
        {
            return false;
        }
        token = strtok(nullptr, " \t");
    }
    return true;
}

static void TestClassFile(void)
{
    FILE* file = fopen(MUNI_UCD_DATA "/BidiTest.txt", "r");
    CHECK(file != nullptr, "BidiTest.txt opens");
    if (file == nullptr)
    {
        return;
    }
    static char line[8192];
    static char levels[8192];
    static Case c;
    int cases = 0;
    int failures = 0;
    int lineNumber = 0;
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        lineNumber += 1;
        if (strncmp(line, "@Levels:", 8) == 0)
        {
            snprintf(levels, sizeof(levels), "%s", line + 8);
            continue;
        }
        if (strncmp(line, "@Reorder:", 9) == 0)
        {
            ParseOrder(line + 9, &c);
            continue;
        }
        char* bits = strchr(line, ';');
        if (line[0] == '#' || line[0] == '@' || bits == nullptr)
        {
            continue;
        }
        *bits = '\0';
        int set = atoi(bits + 1);
        bool parsed = ParseClasses(line, &c) && ParseLevels(levels, &c);
        static const muniBidiDirection directions[3] = {muni_bidiAuto, muni_bidiLeftToRight,
                                                        muni_bidiRightToLeft};
        for (int bit = 0; bit < 3; bit++)
        {
            if ((set & (1 << bit)) == 0)
            {
                continue;
            }
            cases += 1;
            if (!parsed || !Check(&c, directions[bit], -1))
            {
                if (failures < 10)
                {
                    printf("BidiTest.txt:%d: bit %d: %s\n", lineNumber, bit, line);
                }
                failures += 1;
            }
        }
    }
    fclose(file);
    printf("BidiTest.txt: %d cases, %d failures\n", cases, failures);
    CHECK(cases > 400000 && failures == 0, "every BidiTest case");
}

static void TestParagraphsAndLines(void)
{
    // "abc" then a Hebrew word, a newline, and a second paragraph in
    // Hebrew: U+05D0 U+05D1.
    const char text[] = "ab \xD7\x90\xD7\x91\n\xD7\x90\xD7\x91";
    size_t length = sizeof(text) - 1;
    uint8_t levels[32];
    uint8_t workspace[32];
    size_t paragraph = 0;
    uint8_t level = 9;
    CHECK(muniResolveBidi(text, length, muni_bidiAuto, levels, workspace, &paragraph, &level) ==
                  muni_success &&
              paragraph == 8 && level == 0,
          "the first paragraph ends after the newline, left to right");
    CHECK(levels[0] == 0 && levels[3] == 1 && levels[4] == 1 && levels[6] == 1,
          "the Hebrew word is at level 1, the newline too before L1");
    muniBidiRun runs[4];
    size_t count = 0;
    CHECK(muniReorderBidiLine(text, levels, paragraph, level, runs, 4, &count) == muni_success &&
              count == 3,
          "three runs");
    CHECK(runs[0].start == 0 && runs[0].length == 3 && runs[1].start == 3 && runs[1].level == 1 &&
              runs[2].start == 7 && runs[2].level == 0,
          "ab, the Hebrew word, the newline reset to the paragraph level");
    muniBidiRun untouched[4];
    memset(runs, 0xA5, sizeof(runs));
    memset(untouched, 0xA5, sizeof(untouched));
    CHECK(muniReorderBidiLine(text, levels, paragraph, level, runs, 2, &count) ==
                  muni_errorCapacity &&
              count == 3 && memcmp(runs, untouched, sizeof(runs)) == 0,
          "too few runs, and none written");
    CHECK(muniResolveBidi(text + paragraph, length - paragraph, muni_bidiAuto, levels, workspace,
                          &paragraph, &level) == muni_success &&
              paragraph == 4 && level == 1,
          "the second paragraph is right to left");
    CHECK(muniResolveBidi("\r\nx", 3, muni_bidiAuto, levels, workspace, &paragraph, &level) ==
                  muni_success &&
              paragraph == 2,
          "CR LF ends one paragraph");
    CHECK(muniResolveBidi(nullptr, 0, muni_bidiRightToLeft, nullptr, nullptr, &paragraph, &level) ==
                  muni_success &&
              paragraph == 0 && level == 1,
          "an empty paragraph");
    bool empty = true;
    for (muniBidiDirection direction = muni_bidiAuto; direction < muni_bidiRightToLeft; direction++)
    {
        level = 7;
        empty = empty &&
                muniResolveBidi(nullptr, 0, direction, nullptr, nullptr, &paragraph, &level) ==
                    muni_success &&
                level == 0;
    }
    CHECK(empty, "an empty paragraph, automatic or left to right, is at level 0");
    level = 1;
    // Each refusal leaves the empty paragraph's outputs as they were.
    CHECK(muniResolveBidi("a", 1, 3, levels, workspace, &paragraph, &level) == muni_errorInvalid &&
              paragraph == 0 && level == 1,
          "an unknown direction");
    CHECK(muniResolveBidi("a", 1, muni_bidiAuto, nullptr, workspace, &paragraph, &level) ==
                  muni_errorInvalid &&
              paragraph == 0 && level == 1,
          "no levels");
    levels[0] = 7;
    CHECK(muniResolveBidi("a", 1, muni_bidiAuto, levels, nullptr, &paragraph, &level) ==
                  muni_errorInvalid &&
              paragraph == 0 && level == 1 && levels[0] == 7,
          "no workspace, and no level written");
    CHECK(muniResolveBidi(nullptr, 0, muni_bidiAuto, nullptr, nullptr, nullptr, &level) ==
                  muni_errorInvalid &&
              level == 1 &&
              muniResolveBidi(nullptr, 0, muni_bidiAuto, nullptr, nullptr, &paragraph, nullptr) ==
                  muni_errorInvalid &&
              paragraph == 0,
          "the paragraph outputs are needed even for empty text");
    muniBidiRun run = {7, 7, 7};
    size_t runCount = 7;
    CHECK(muniReorderBidiLine(nullptr, nullptr, 0, 0, nullptr, 0, &runCount) == muni_success &&
              runCount == 0,
          "an empty line, with no text and no levels");
    runCount = 7;
    CHECK(muniReorderBidiLine(nullptr, nullptr, 0, 0, &run, 1, nullptr) == muni_errorInvalid &&
              run.start == 7,
          "a line needs a count out even when empty");
    CHECK(muniReorderBidiLine(nullptr, levels, 1, 0, &run, 1, &runCount) == muni_errorInvalid &&
              runCount == 7 && run.start == 7,
          "no line with a length");
    CHECK(muniReorderBidiLine("a", nullptr, 1, 0, &run, 1, &runCount) == muni_errorInvalid &&
              runCount == 7 && run.start == 7,
          "no levels with a length");
    levels[0] = 0;
    CHECK(muniReorderBidiLine("a", levels, 1, 0, nullptr, 1, &runCount) == muni_errorInvalid &&
              runCount == 7,
          "no runs with a capacity");
}

// The length and levels of a left-to-right paragraph at level 0.
static bool LeftToRight(const char* text, size_t length, muniBidiDirection direction,
                        size_t expected)
{
    uint8_t levels[32];
    uint8_t workspace[32];
    memset(levels, 0xFF, sizeof(levels));
    size_t paragraph = 0;
    uint8_t level = 9;
    if (muniResolveBidi(text, length, direction, levels, workspace, &paragraph, &level) !=
            muni_success ||
        paragraph != expected || level != 0)
    {
        return false;
    }
    for (size_t i = 0; i < paragraph; i++)
    {
        if (levels[i] != 0)
        {
            return false;
        }
    }
    return true;
}

// A paragraph at level 0 with nothing that raises a level is found
// without the explicit rules: its end at any paragraph separator, and its
// levels all 0. One with an R goes through them, even after ASCII.
static void TestLeftToRightParagraphs(void)
{
    CHECK(LeftToRight("ab\r\ncd", 6, muni_bidiLeftToRight, 4), "CR LF ends the paragraph");
    CHECK(LeftToRight("ab\r\ncd", 6, muni_bidiAuto, 4), "and so with an automatic direction");
    CHECK(LeftToRight("ab\rcd", 5, muni_bidiLeftToRight, 3), "a CR alone");
    CHECK(LeftToRight("a\xE2\x80\xA9"
                      "b",
                      5, muni_bidiLeftToRight, 4),
          "U+2029 ends the paragraph");
    CHECK(LeftToRight("a\xC2\x85"
                      "b",
                      4, muni_bidiLeftToRight, 3),
          "U+0085 ends the paragraph");
    CHECK(LeftToRight("a\x1C"
                      "b",
                      3, muni_bidiLeftToRight, 2),
          "U+001C ends the paragraph");
    CHECK(LeftToRight("a\tb \xD0\xB4", 6, muni_bidiLeftToRight, 6),
          "a tab, a space and a Cyrillic letter raise nothing");
    CHECK(LeftToRight("ab\n\xD7\x90", 5, muni_bidiLeftToRight, 3),
          "a Hebrew letter in the next paragraph does not count");
    uint8_t levels[32];
    uint8_t workspace[32];
    size_t paragraph = 0;
    uint8_t level = 9;
    CHECK(muniResolveBidi("abc def \xD7\x90\n", 11, muni_bidiLeftToRight, levels, workspace,
                          &paragraph, &level) == muni_success &&
              paragraph == 11 && level == 0 && levels[7] == 0 && levels[8] == 1 && levels[9] == 1,
          "a Hebrew letter after ASCII raises its level");
    // Runs keep their levels; trailing whitespace and the separator reset.
    muniBidiRun runs[8];
    size_t count = 0;
    CHECK(muniReorderBidiLine("abc def \xD7\x90\n", levels, paragraph, level, runs, 8, &count) ==
                  muni_success &&
              count == 3 && runs[0].start == 0 && runs[0].length == 8 && runs[0].level == 0 &&
              runs[1].start == 8 && runs[1].length == 2 && runs[1].level == 1 &&
              runs[2].start == 10 && runs[2].length == 1 && runs[2].level == 0,
          "the runs of a line with a Hebrew letter");
    const char spaced[] = "\xD7\x90\xD7\x91 ab  ";
    CHECK(muniResolveBidi(spaced, sizeof(spaced) - 1, muni_bidiRightToLeft, levels, workspace,
                          &paragraph, &level) == muni_success &&
              paragraph == sizeof(spaced) - 1 && level == 1,
          "a right-to-left paragraph");
    CHECK(muniReorderBidiLine(spaced, levels, paragraph, level, runs, 8, &count) == muni_success &&
              count == 3 && runs[0].start == 7 && runs[0].length == 2 && runs[0].level == 1 &&
              runs[1].start == 5 && runs[1].length == 2 && runs[1].level == 2 &&
              runs[2].start == 0 && runs[2].length == 5 && runs[2].level == 1,
          "trailing spaces take the paragraph level, in visual order");
}

// Whether a code point is one the explicit and implicit rules or P1
// read: R, AL, AN, an explicit formatting character or B.
static bool RaisesOrSeparates(uint32_t c)
{
    int32_t type = muniGetBidiClass(c);
    return type == muni_bcR || type == muni_bcAl || type == muni_bcAn || type == muni_bcB ||
           (type >= muni_bcLre && type <= muni_bcPdi);
}

// Resolves a letter and the code points from first to end, which raise
// and separate nothing, as one text of exactly its length; whether it is
// one paragraph at level 0 throughout.
static bool StaysLeftToRight(uint32_t first, uint32_t end)
{
    size_t length = 1;
    for (uint32_t c = first; c < end; c++)
    {
        length += c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    }
    char* text = malloc(length);
    uint8_t* levels = malloc(length);
    uint8_t* workspace = malloc(length);
    bool zero = text != nullptr && levels != nullptr && workspace != nullptr;
    size_t at = 1;
    for (uint32_t c = first; zero && c < end; c++)
    {
        size_t size = 0;
        zero = muniEncodeUtf8(c, text + at, length - at, &size) == muni_success;
        at += size;
    }
    if (zero)
    {
        text[0] = 'a';
        size_t paragraph = 0;
        uint8_t level = 9;
        zero = muniResolveBidi(text, length, muni_bidiLeftToRight, levels, workspace, &paragraph,
                               &level) == muni_success &&
               paragraph == length && level == 0;
        for (size_t k = 0; zero && k < length; k++)
        {
            zero = levels[k] == 0;
        }
    }
    free(text);
    free(levels);
    free(workspace);
    return zero;
}

// Every code point that raises and separates nothing, after a letter at
// level 0, in texts of up to 65536 of them: the whole text is one
// paragraph at level 0, which the scan for left-to-right text decides,
// for most of them without the table.
static void TestEveryCodePointLeftToRight(void)
{
    int failures = 0;
    uint32_t c = 0;
    while (c <= 0x10FFFF)
    {
        if ((c >= 0xD800 && c <= 0xDFFF) || RaisesOrSeparates(c))
        {
            c += 1;
            continue;
        }
        uint32_t first = c;
        while (c <= 0x10FFFF && c - first < 65536 && !(c >= 0xD800 && c <= 0xDFFF) &&
               !RaisesOrSeparates(c))
        {
            c += 1;
        }
        failures += StaysLeftToRight(first, c) ? 0 : 1;
    }
    CHECK(failures == 0, "every left-to-right code point keeps level 0");
}

// Every R, AL and AN code point after a letter, at level 0, in a text of
// exactly its length: it raises its own level (I1), so the scan for
// left-to-right text must not pass it, with the table or without. A range
// the scan skips the table for that took in such a code point would fail
// here in every build, and its assertion in builds that keep them.
static void TestEveryCodePointThatRaises(void)
{
    char* texts[6] = {nullptr};
    for (size_t length = 2; length <= 5; length++)
    {
        texts[length] = malloc(length);
        if (texts[length] == nullptr)
        {
            CHECK(false, "texts allocated");
            return;
        }
    }
    int failures = 0;
    int raising = 0;
    for (uint32_t c = 0x80; c <= 0x10FFFF; c++)
    {
        int32_t type = c >= 0xD800 && c <= 0xDFFF ? muni_bcL : muniGetBidiClass(c);
        if (type != muni_bcR && type != muni_bcAl && type != muni_bcAn)
        {
            continue;
        }
        raising += 1;
        char encoded[4];
        size_t size = 0;
        if (muniEncodeUtf8(c, encoded, sizeof(encoded), &size) != muni_success)
        {
            failures += 1;
            continue;
        }
        char* text = texts[1 + size];
        text[0] = 'a';
        memcpy(text + 1, encoded, size);
        uint8_t levels[5];
        uint8_t workspace[5];
        size_t paragraph = 0;
        uint8_t level = 9;
        bool raised = muniResolveBidi(text, 1 + size, muni_bidiLeftToRight, levels, workspace,
                                      &paragraph, &level) == muni_success &&
                      paragraph == 1 + size && level == 0 && levels[0] == 0 && levels[1] != 0;
        failures += raised ? 0 : 1;
    }
    for (size_t length = 2; length <= 5; length++)
    {
        free(texts[length]);
    }
    CHECK(raising > 0 && failures == 0, "every R, AL and AN code point raises its level");
}

// A line at the paragraph level throughout is one run, counted first
// when there is no room for it; an empty line has none.
static void TestOneRunLines(void)
{
    const uint8_t zeros[6] = {0, 0, 0, 0, 0, 0};
    const uint8_t ones[4] = {1, 1, 1, 1};
    muniBidiRun runs[2] = {{7, 7, 7}, {7, 7, 7}};
    size_t count = 9;
    CHECK(muniReorderBidiLine("abc de", zeros, 6, 0, runs, 2, &count) == muni_success &&
              count == 1 && runs[0].start == 0 && runs[0].length == 6 && runs[0].level == 0 &&
              runs[1].start == 7,
          "a left-to-right line is one run");
    count = 9;
    CHECK(muniReorderBidiLine("abc de", zeros, 6, 0, nullptr, 0, &count) == muni_errorCapacity &&
              count == 1,
          "one run counted with no room");
    count = 9;
    CHECK(muniReorderBidiLine("", zeros, 0, 0, nullptr, 0, &count) == muni_success && count == 0,
          "an empty line has no run");
    CHECK(muniReorderBidiLine("××", ones, 4, 1, runs, 2, &count) == muni_success &&
              count == 1 && runs[0].start == 0 && runs[0].length == 4 && runs[0].level == 1,
          "a right-to-left line at its paragraph level is one run");
}

// The level of the byte probe bytes into the content of an FSI that
// follows left-to-right embeddings (each raises the level by 2) and then
// the given extra initiator.
static uint8_t LevelInFsi(int embeddings, const char* extra, const char* content, size_t probe)
{
    char text[256];
    size_t length = 0;
    for (int i = 0; i < embeddings; i++)
    {
        memcpy(text + length, "\xE2\x80\xAA", 3); // LRE
        length += 3;
    }
    memcpy(text + length, extra, strlen(extra));
    length += strlen(extra);
    memcpy(text + length, "\xE2\x81\xA8", 3); // FSI
    length += 3;
    size_t at = length + probe;
    memcpy(text + length, content, strlen(content));
    length += strlen(content);
    memcpy(text + length, "\xE2\x81\xA9", 3); // PDI
    length += 3;
    uint8_t levels[256];
    uint8_t workspace[256];
    size_t paragraph = 0;
    uint8_t level = 0;
    if (muniResolveBidi(text, length, muni_bidiLeftToRight, levels, workspace, &paragraph,
                        &level) != muni_success ||
        paragraph != length)
    {
        return 0xFF;
    }
    return levels[at];
}

static void TestIsolateDepth(void)
{
    // A Hebrew letter, then a Latin one. Inside a right-to-left isolate at
    // 125 the Latin letter rises to 126 (I2); when the FSI overflows, it
    // stays at the even level outside, while the Hebrew letter reaches 125
    // either way (I1), so only the Latin letter tells the two apart.
    const char* hebrewLatin = "\xD7\x90"
                              "a";
    const char* rle = "\xE2\x80\xAB";
    // At 124 a right-to-left isolate fits at 125 and a left-to-right one
    // at 126 does not, so the FSI's direction decides whether it takes a
    // level.
    CHECK(LevelInFsi(62, "", hebrewLatin, 0) == 125, "Hebrew in an FSI at 124");
    CHECK(LevelInFsi(62, "", hebrewLatin, 2) == 126, "an FSI of Hebrew at 124 isolates at 125");
    CHECK(LevelInFsi(62, "", "a", 0) == 124, "an FSI of Latin at 124 overflows");
    // At 123 both fit: right to left at 125, left to right at 124.
    CHECK(LevelInFsi(61, rle, hebrewLatin, 2) == 126, "an FSI of Hebrew at 123 isolates at 125");
    CHECK(LevelInFsi(61, rle, "a", 0) == 124, "an FSI of Latin at 123 isolates at 124");
    // At 125 neither fits: the FSI overflows whatever follows it.
    CHECK(LevelInFsi(62, rle, hebrewLatin, 0) == 125, "Hebrew in an FSI at 125");
    CHECK(LevelInFsi(62, rle, hebrewLatin, 2) == 126, "an FSI of Hebrew at 125 overflows");
    CHECK(LevelInFsi(62, rle, "a", 0) == 126, "an FSI of Latin at 125 overflows");
    // A PDF inside the overflowed FSI does nothing (X7), so the Latin
    // letter after it stays at 125 and rises to 126; were the RLE popped,
    // it would sit at 124.
    CHECK(LevelInFsi(62, rle,
                     "\xE2\x80\xAC"
                     "a",
                     3) == 126,
          "a PDF inside an overflowed FSI");
    // An LRI inside the overflowed FSI overflows too and stays in the same
    // isolating run sequence, so rule W1 makes the combining mark after it
    // a neutral, which takes the direction of the letters around it (N1).
    // ICU 74.2 gives the same levels.
    CHECK(LevelInFsi(62, rle,
                     "\xD7\x90\xE2\x81\xA6\xCC\x80"
                     "\xD7\x90",
                     5) == 125,
          "a mark after an overflowed LRI, between Hebrew letters");
    CHECK(LevelInFsi(62, rle,
                     "a\xE2\x81\xA6\xCC\x80"
                     "a",
                     4) == 126,
          "a mark after an overflowed LRI, between Latin letters");
    // A Hebrew letter, RLE, a Latin letter, PDF, a PDI that matches no
    // initiator, and a combining mark: the PDI starts a level run of its
    // own at the paragraph level, and the mark after it is a neutral.
    uint8_t levels[16];
    uint8_t workspace[16];
    size_t paragraph = 0;
    uint8_t level = 0;
    const char unmatched[] = "\xD7\x90\xE2\x80\xAB"
                             "a\xE2\x80\xAC\xE2\x81\xA9\xCC\x80";
    CHECK(muniResolveBidi(unmatched, sizeof(unmatched) - 1, muni_bidiLeftToRight, levels, workspace,
                          &paragraph, &level) == muni_success &&
              paragraph == sizeof(unmatched) - 1 && levels[0] == 1 && levels[5] == 2 &&
              levels[9] == 0 && levels[12] == 0,
          "a PDI that matches nothing, after a closed embedding");
}

// Bidi takes work in proportion to its text. A long run of FSIs with no
// PDI and no strong character keeps every FSI's isolate open, and each
// FSI that can still take a level looks ahead for its direction, so
// work that grew faster than the text would outlast the suite's timeout
// here.
static void TestLongIsolateRun(void)
{
    const size_t units = 512 * 1024; // 2 MiB of FSI, then a digit
    size_t length = units * 4;
    char* text = malloc(length);
    uint8_t* levels = malloc(length);
    uint8_t* workspace = malloc(length);
    CHECK(text != nullptr && levels != nullptr && workspace != nullptr, "memory for a long text");
    if (text != nullptr && levels != nullptr && workspace != nullptr)
    {
        for (size_t i = 0; i < units; i++)
        {
            memcpy(text + 4 * i,
                   "\xE2\x81\xA8"
                   "1",
                   4);
        }
        size_t paragraph = 0;
        uint8_t level = 0;
        CHECK(muniResolveBidi(text, length, muni_bidiLeftToRight, levels, workspace, &paragraph,
                              &level) == muni_success &&
                  paragraph == length,
              "a long run of FSIs is one paragraph");
        // 62 left-to-right isolates reach 124 and the rest overflow; the
        // digits, which W7 makes L after a left-to-right start, stay there.
        CHECK(levels[length - 1] == 124, "the last digit of a long run of FSIs");
    }
    free(text);
    free(levels);
    free(workspace);
}

static void TestMaps(void)
{
    const uint8_t levels[] = {0, 0, 1, 1, 2, 1, 0};
    size_t visual[7];
    size_t logical[7];
    CHECK(muniReorderBidiLevels(levels, 7, visual) == muni_success, "reorder levels");
    const size_t expected[] = {0, 1, 5, 4, 3, 2, 6};
    CHECK(memcmp(visual, expected, sizeof(expected)) == 0, "the visual order");
    CHECK(muniInvertBidiMap(visual, 7, logical) == muni_success && logical[5] == 2 &&
              logical[2] == 5,
          "the inverse");
    const uint8_t deep[] = {0, 126, 127};
    CHECK(muniReorderBidiLevels(deep, 2, visual) == muni_success, "a level of 126");
    CHECK(muniReorderBidiLevels(nullptr, 0, nullptr) == muni_success &&
              muniInvertBidiMap(nullptr, 0, nullptr) == muni_success,
          "no units, and no arrays for them");
    memset(visual, 0xA5, sizeof(visual));
    CHECK(muniReorderBidiLevels(deep, 3, visual) == muni_errorInvalid && visual[0] != 0,
          "a level above 126, and no map written");
    CHECK(muniReorderBidiLevels(nullptr, 1, visual) == muni_errorInvalid && visual[0] != 0,
          "no levels for a unit, and no map written");
    CHECK(muniReorderBidiLevels(deep, 1, nullptr) == muni_errorInvalid, "no map for a unit");
    muniBidiRun runs[3];
    memset(runs, 0xA5, sizeof(runs));
    muniBidiRun untouched;
    memset(&untouched, 0xA5, sizeof(untouched));
    size_t count = 7;
    CHECK(muniReorderBidiLine("abc", deep, 3, 0, runs, 3, &count) == muni_errorInvalid &&
              count == 7 && memcmp(&runs[0], &untouched, sizeof(untouched)) == 0,
          "a line with a level above 126, and nothing written");
    const uint8_t flat[] = {0, 0};
    CHECK(muniReorderBidiLine("a ", flat, 2, 2, runs, 3, &count) == muni_errorInvalid &&
              count == 7 && memcmp(&runs[0], &untouched, sizeof(untouched)) == 0,
          "a paragraph level of 2, and nothing written");
    CHECK(muniReorderBidiLine("a ", flat, 2, 200, runs, 3, &count) == muni_errorInvalid &&
              count == 7 && memcmp(&runs[0], &untouched, sizeof(untouched)) == 0,
          "a paragraph level of 200, and nothing written");
    CHECK(muniReorderBidiLine("a ", flat, 2, 1, runs, 3, &count) == muni_success,
          "a paragraph level of 1");
    // A map refused for its entries clears the inverse, which the call
    // used to check it.
    const size_t broken[] = {0, 9};
    memset(logical, 0xA5, sizeof(logical));
    CHECK(muniInvertBidiMap(broken, 2, logical) == muni_errorInvalid && logical[0] == 0 &&
              logical[1] == 0 && logical[2] != 0,
          "an entry out of range, and the inverse cleared");
    const size_t repeated[] = {2, 0, 2};
    memset(logical, 0xA5, sizeof(logical));
    CHECK(muniInvertBidiMap(repeated, 3, logical) == muni_errorInvalid && logical[0] == 0 &&
              logical[1] == 0 && logical[2] == 0 && logical[3] != 0,
          "a repeated entry, and the inverse cleared");
    const size_t first[] = {0, 0};
    memset(logical, 0xA5, sizeof(logical));
    CHECK(muniInvertBidiMap(first, 2, logical) == muni_errorInvalid && logical[0] == 0 &&
              logical[1] == 0 && logical[2] != 0,
          "a repeated first entry, and the inverse cleared");
    logical[0] = 7;
    CHECK(muniInvertBidiMap(nullptr, 1, logical) == muni_errorInvalid && logical[0] == 7,
          "no map with a count, and nothing written");
    CHECK(muniInvertBidiMap(first, 1, nullptr) == muni_errorInvalid, "no inverse with a count");
}

// An inverseOut that overlaps the map, on either side, is refused and
// nothing is written. The map has 8 entries, and the inverse starts 0, 1
// or 7 entries after the map or 1 or 7 entries before it. Right beside
// the map, 8 entries after or before it, it is apart.
static void TestMapOverlap(void)
{
    enum
    {
        size = 8
    };
    static const size_t reversed[size] = {7, 6, 5, 4, 3, 2, 1, 0};
    static const ptrdiff_t shifts[] = {0, 1, size - 1, -1, -(size - 1)};
    size_t buffer[3 * size];
    size_t* map = buffer + size;
    bool refused = true;
    for (size_t i = 0; i < sizeof(shifts) / sizeof(shifts[0]); i++)
    {
        memset(buffer, 0xA5, sizeof(buffer));
        memcpy(map, reversed, sizeof(reversed));
        size_t before[3 * size];
        memcpy(before, buffer, sizeof(buffer));
        refused = refused && muniInvertBidiMap(map, size, map + shifts[i]) == muni_errorInvalid &&
                  memcmp(buffer, before, sizeof(buffer)) == 0;
    }
    CHECK(refused, "an inverse that overlaps the map refused, nothing written");
    bool apart = true;
    for (int side = 0; side < 2; side++)
    {
        memset(buffer, 0xA5, sizeof(buffer));
        memcpy(map, reversed, sizeof(reversed));
        size_t* inverse = side == 0 ? map + size : map - size;
        apart = apart && muniInvertBidiMap(map, size, inverse) == muni_success &&
                memcmp(inverse, reversed, sizeof(reversed)) == 0 &&
                memcmp(map, reversed, sizeof(reversed)) == 0;
    }
    CHECK(apart, "an inverse right beside the map, on either side, written");
}

// A kind is an int32_t, so a caller can pass a negative one; every call
// that takes a kind refuses -1 and INT32_MIN as it refuses a kind past the
// last, and leaves its outputs as they were.
static const int32_t s_negative[] = {-1, INT32_MIN};

static void TestNegativeDirection(void)
{
    bool refused = true;
    for (size_t i = 0; i < sizeof(s_negative) / sizeof(s_negative[0]); i++)
    {
        uint8_t levels[1] = {7};
        uint8_t workspace[1];
        size_t length = 99;
        uint8_t level = 7;
        refused = refused &&
                  muniResolveBidi("a", 1, s_negative[i], levels, workspace, &length, &level) ==
                      muni_errorInvalid &&
                  levels[0] == 7 && length == 99 && level == 7;
    }
    CHECK(refused, "a negative direction refused");
}

static void TestBaseDirection(void)
{
    // An isolate's letters do not count; a paragraph separator ends the
    // search; ill-formed bytes are neutral.
    static const struct
    {
        const char* text;
        muniBidiDirection direction;
        size_t offset;
    } cases[] = {
        {"abc", muni_bidiLeftToRight, 0},
        {"12 \xD7\x90", muni_bidiRightToLeft, 3}, // digits, then alef
        {"\xE2\x81\xA7\xD7\x90\xE2\x81\xA9"
         "b",
         muni_bidiLeftToRight, 8},                  // RLI alef PDI b
        {"\xE2\x81\xA6\xD7\x90", muni_bidiAuto, 5}, // LRI alef, never closed
        {"1\n\xD7\x90", muni_bidiAuto, 1},          // the alef is in the next paragraph
        {"\xFF\xD8\xA7", muni_bidiRightToLeft, 1},  // an ill-formed byte, then Arabic alef
        {"", muni_bidiAuto, 0},
    };
    int mismatches = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        size_t length = strlen(cases[i].text);
        // Exactly the text's bytes, so AddressSanitizer sees a read past
        // them.
        char* text = malloc(length == 0 ? 1 : length);
        memcpy(text, cases[i].text, length);
        muniBidiDirection direction = 99;
        size_t offset = 99;
        bool agrees = muniGetBaseDirection(length == 0 ? nullptr : text, length, &direction,
                                           &offset) == muni_success &&
                      direction == cases[i].direction && offset == cases[i].offset;
        if (!agrees && mismatches++ < 5)
        {
            printf("base direction of case %zu: %d at %zu\n", i, (int)direction, offset);
        }
        free(text);
    }
    CHECK(mismatches == 0, "base directions");
    muniBidiDirection direction = 99;
    size_t offset = 99;
    CHECK(muniGetBaseDirection(nullptr, 1, &direction, &offset) == muni_errorInvalid &&
              direction == 99 && offset == 99,
          "base direction: NULL text with a length");
    CHECK(muniGetBaseDirection("a", 1, nullptr, &offset) == muni_errorInvalid && offset == 99,
          "base direction: NULL directionOut");
    CHECK(muniGetBaseDirection("a", 1, &direction, nullptr) == muni_success &&
              direction == muni_bidiLeftToRight,
          "base direction: no offsetOut");
}

// A CR LF ends a paragraph that holds right-to-left text or an embedding
// as it ends a plain one: both bytes belong to the paragraph and take its
// level (rule X8), and the next paragraph starts after them. A CR alone
// ends it too.
static void TestCrLfAfterRightToLeft(void)
{
    static const struct
    {
        const char* text;
        size_t length;
        muniBidiDirection direction;
        size_t paragraph;
        uint8_t level;
        uint8_t levels[6];
        const char* what;
    } s_cases[] = {
        {"\xD7\x90\r\n\xD7\x91", 6, muni_bidiAuto, 4, 1, {1, 1, 1, 1}, "a Hebrew letter"},
        {"a\xD7\x90\r\nb", 6, muni_bidiAuto, 5, 0, {0, 1, 1, 0, 0}, "Latin, then Hebrew"},
        {"a\r\nb", 4, muni_bidiRightToLeft, 3, 1, {2, 1, 1}, "Latin, right to left"},
        {"\xE2\x80\xAB"
         "a\r\nb",
         7,
         muni_bidiLeftToRight,
         6,
         0,
         {0, 0, 0, 2, 0, 0},
         "an open embedding"},
        {"\xD7\x90\r\xD7\x91", 5, muni_bidiAuto, 3, 1, {1, 1, 1}, "a CR alone"},
        {"\xD7\x90\r", 3, muni_bidiAuto, 3, 1, {1, 1, 1}, "a CR at the end"},
    };
    for (size_t i = 0; i < sizeof(s_cases) / sizeof(s_cases[0]); i++)
    {
        uint8_t levels[8];
        uint8_t workspace[8];
        size_t paragraph = 0;
        uint8_t level = 9;
        CHECK(muniResolveBidi(s_cases[i].text, s_cases[i].length, s_cases[i].direction, levels,
                              workspace, &paragraph, &level) == muni_success &&
                  paragraph == s_cases[i].paragraph && level == s_cases[i].level &&
                  memcmp(levels, s_cases[i].levels, paragraph) == 0,
              s_cases[i].what);
    }
}

int main(void)
{
    TestEveryCodePointLeftToRight();
    TestEveryCodePointThatRaises();
    TestOneRunLines();
    TestCharacterFile();
    TestClassFile();
    TestParagraphsAndLines();
    TestLeftToRightParagraphs();
    TestCrLfAfterRightToLeft();
    TestIsolateDepth();
    TestLongIsolateRun();
    TestMaps();
    TestMapOverlap();
    TestNegativeDirection();
    TestBaseDirection();
    return s_failures == 0 ? 0 : 1;
}
