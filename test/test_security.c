// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// UTS #39: the Security table against the generator's hash; every line
// of confusables.txt, whose source and prototype must share a skeleton
// that a second pass leaves alone; the bidi skeleton example of section
// 4; the resolved script sets of table 1a; restriction levels, mixed
// numbers and the errors; Identifier_Status and the skeleton of every
// code point against the UCD files.

#include "tables.h"
#include "test_harness.h"

#include "maul-unicode/normalize.h"
#include "maul-unicode/security.h"

#ifdef MUNI_UCD_DATA
#include "ucd.h"
#endif

#include <stdlib.h>
#include <string.h>

#define MAX_TEXT 256

static uint64_t HashSecurity(void)
{
    uint64_t hash = 0xcbf29ce484222325ull;
    for (uint32_t codePoint = 0; codePoint < 0x110000; codePoint++)
    {
        hash ^= muniLookupSecurity(codePoint);
        hash *= 0x100000001b3ull;
    }
    return hash;
}

// The skeleton of text, NUL-terminated in out, or false on an error.
static bool Skeleton(const char* text, size_t length, muniBidiDirection direction, char* out)
{
    static uint8_t workspace[2 * MAX_TEXT * 4];
    size_t needed = 0;
    muniTextResult result = muniGetSkeleton(text, length, direction, workspace, sizeof(workspace),
                                            out, MAX_TEXT * 4 - 1, &needed);
    if (result.status != muni_success)
    {
        return false;
    }
    out[needed] = '\0';
    return true;
}

static bool SameSkeleton(const char* a, const char* b, muniBidiDirection direction)
{
    char first[MAX_TEXT * 4];
    char second[MAX_TEXT * 4];
    return Skeleton(a, strlen(a), direction, first) && Skeleton(b, strlen(b), direction, second) &&
           strcmp(first, second) == 0;
}

// Whether text displays in logical order: no right-to-left class.
static bool IsLeftToRight(const char* text)
{
    size_t offset = 0;
    size_t length = strlen(text);
    while (offset < length)
    {
        uint32_t codePoint;
        size_t size;
        (void)muniDecodeUtf8(text + offset, length - offset, &codePoint, &size);
        muniBidiClass type = muniGetBidiClass(codePoint);
        if (type == muni_bcR || type == muni_bcAl || type == muni_bcAn || type == muni_bcRle ||
            type == muni_bcRlo || type == muni_bcRli || type == muni_bcFsi)
        {
            return false;
        }
        offset += size;
    }
    return true;
}

static size_t CodePoints(const char* text)
{
    size_t count = 0;
    for (const char* byte = text; *byte != '\0'; byte++)
    {
        count += ((uint8_t)*byte & 0xC0) != 0x80 ? 1 : 0;
    }
    return count;
}

// Reads the code points of a field into UTF-8, as many as fit in
// capacity with a NUL after them.
static void ParseField(const char* field, char* out, size_t capacity)
{
    size_t length = 0;
    const char* cursor = field;
    while (*cursor == ' ' || *cursor == '\t' || (*cursor >= '0' && *cursor <= '9') ||
           (*cursor >= 'A' && *cursor <= 'F'))
    {
        char* end = nullptr;
        unsigned long codePoint = strtoul(cursor, &end, 16);
        if (end == cursor)
        {
            cursor += 1;
            continue;
        }
        size_t size = 0;
        if (muniEncodeUtf8((uint32_t)codePoint, out + length, capacity - 1 - length, &size) !=
            muni_success)
        {
            break;
        }
        length += size;
        cursor = end;
    }
    out[length] = '\0';
}

// Every mapping: the source and its prototype share a skeleton, and the
// skeleton is its own skeleton. A mapping of several code points is
// compared only when it displays in logical order, as bidi reorders a
// spelled-out prototype of right-to-left letters and not the single code
// point of its source.
static void TestConfusables(void)
{
    FILE* file = fopen(MUNI_UCD_DATA "/confusables.txt", "r");
    CHECK(file != nullptr, "confusables.txt opens");
    if (file == nullptr)
    {
        return;
    }
    static char line[1024];
    int cases = 0;
    int failures = 0;
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        char* semicolon = strchr(line, ';');
        if (line[0] == '#' || semicolon == nullptr)
        {
            continue;
        }
        char source[64];
        char prototype[MAX_TEXT];
        char skeleton[MAX_TEXT * 4];
        char again[MAX_TEXT * 4];
        ParseField(line, source, sizeof(source));
        ParseField(semicolon + 1, prototype, sizeof(prototype));
        bool single = CodePoints(source) == 1 && CodePoints(prototype) == 1;
        if (!single && (!IsLeftToRight(source) || !IsLeftToRight(prototype)))
        {
            continue;
        }
        cases += 1;
        bool same = SameSkeleton(source, prototype, muni_bidiLeftToRight) &&
                    Skeleton(prototype, strlen(prototype), muni_bidiLeftToRight, skeleton) &&
                    Skeleton(skeleton, strlen(skeleton), muni_bidiLeftToRight, again) &&
                    strcmp(skeleton, again) == 0;
        if (!same && failures++ < 10)
        {
            printf("confusables.txt: %s", line);
        }
    }
    fclose(file);
    printf("confusables.txt: %d cases, %d failures\n", cases, failures);
    CHECK(cases > 6000 && failures == 0, "every confusable bidi leaves in order");
}

static void TestSkeletons(void)
{
    CHECK(SameSkeleton("paypal", "p\xD0\xB0yp\xD0\xB0l", muni_bidiLeftToRight),
          "paypal with Cyrillic a");
    CHECK(SameSkeleton("scope", "\xD1\x95\xD1\x81\xD0\xBE\xD1\x80\xD0\xB5", muni_bidiLeftToRight),
          "scope in Cyrillic");
    CHECK(SameSkeleton("\xC7\x89"
                       "eto",
                       "ljeto", muni_bidiLeftToRight),
          "the lj ligature");
    CHECK(SameSkeleton("rn", "m", muni_bidiLeftToRight), "rn and m");
    CHECK(!SameSkeleton("cat", "dog", muni_bidiLeftToRight), "different words");
    CHECK(SameSkeleton("a\xE2\x80\x8D"
                       "b",
                       "ab", muni_bidiLeftToRight),
          "a zero width joiner is ignored");
    CHECK(SameSkeleton("\xC3\xA9", "e\xCC\x81", muni_bidiLeftToRight), "NFD first");
    // The example of UTS #39 section 4: an A, a one, a less-than sign and
    // a shin with a sin dot; an alpha, a shin with a holam haser, a
    // greater-than sign and a one. They look alike left to right but not
    // right to left.
    const char* first = "A1<\xD7\xA9\xD7\x82";
    const char* second = "\xCE\x91\xD7\xA9\xD6\xBA>1";
    char skeleton[MAX_TEXT * 4];
    CHECK(Skeleton(first, strlen(first), muni_bidiLeftToRight, skeleton) &&
              strcmp(skeleton, "Al<\xD7\xA9\xCC\x87") == 0,
          "the bidi skeleton of the first");
    CHECK(SameSkeleton(first, second, muni_bidiLeftToRight), "the two are LTR-confusable");
    CHECK(!SameSkeleton(first, second, muni_bidiRightToLeft), "the two are not RTL-confusable");
    CHECK(SameSkeleton("(", ")", muni_bidiRightToLeft) == false &&
              Skeleton("(", 1, muni_bidiRightToLeft, skeleton) &&
              SameSkeleton(skeleton, ")", muni_bidiLeftToRight),
          "a right-to-left paragraph mirrors");
    CHECK(SameSkeleton("\xD7\x90\xD7\x91", "\xD7\x91\xD7\x90", muni_bidiLeftToRight) == false &&
              Skeleton("\xD7\x90\xD7\x91", 4, muni_bidiLeftToRight, skeleton) &&
              strncmp(skeleton + strlen(skeleton) - 2, "\xD7\x90", 2) == 0,
          "Hebrew displays reversed");
    CHECK(SameSkeleton("abc", "abc", muni_bidiAuto) && SameSkeleton("x\xE2\x80\xAE"
                                                                    "ab",
                                                                    "xba", muni_bidiLeftToRight),
          "an override reverses");
    // Alef bet, a tab, gimel dalet: rule L1 puts the tab, a segment
    // separator, back at the paragraph's level, so each word is reversed
    // on its own.
    CHECK(Skeleton("\xD7\x90\xD7\x91\t\xD7\x92\xD7\x93", 9, muni_bidiLeftToRight, skeleton) &&
              strcmp(skeleton, "\xD7\x91\xD7\x90\t\xD7\x93\xD7\x92") == 0,
          "a tab goes back to the paragraph level");
    // Marks in either canonical order: a dot below (class 220) goes before
    // an acute or a grave (230) however they come.
    CHECK(SameSkeleton("a\xCC\x81\xCC\xA3", "a\xCC\xA3\xCC\x81", muni_bidiLeftToRight),
          "marks put in canonical order");
    // A right-to-left run that opens with a mark, a hiriq before an alef.
    CHECK(Skeleton("\xD6\xB4\xD7\x90", 4, muni_bidiRightToLeft, skeleton),
          "a right-to-left run may open with a mark");
    // Alef, an enclosing circle (an enclosing mark, General_Category Me),
    // bet: reversed, the circle stays after the alef (L3).
    CHECK(Skeleton("\xD7\x90\xE2\x83\x9D\xD7\x91", 7, muni_bidiAuto, skeleton) &&
              strcmp(skeleton, "\xD7\x91\xD7\x90\xE2\x83\x9D") == 0,
          "an enclosing mark stays after its base");
}

static bool Resolves(const char* text, const muniScript* expected, size_t expectedCount)
{
    muniScript scripts[MUNI_MAX_RESOLVED_SCRIPTS];
    size_t count = 0;
    muniTextResult result =
        muniGetResolvedScripts(text, strlen(text), scripts, MUNI_MAX_RESOLVED_SCRIPTS, &count);
    return result.status == muni_success && count == expectedCount &&
           (count == 0 || memcmp(scripts, expected, sizeof(muniScript) * count) == 0);
}

static void TestScripts(void)
{
    const muniScript latin[] = {MUNI_MAKE_SCRIPT('H', 'n', 't', 'l'),
                                MUNI_MAKE_SCRIPT('L', 'a', 't', 'n')};
    const muniScript cyrillic[] = {MUNI_MAKE_SCRIPT('C', 'y', 'r', 'l')};
    const muniScript all[] = {MUNI_SCRIPT_COMMON};
    const muniScript han[] = {
        MUNI_MAKE_SCRIPT('H', 'a', 'n', 'b'), MUNI_MAKE_SCRIPT('H', 'a', 'n', 'i'),
        MUNI_MAKE_SCRIPT('H', 'n', 't', 'l'), MUNI_MAKE_SCRIPT('J', 'p', 'a', 'n'),
        MUNI_MAKE_SCRIPT('K', 'o', 'r', 'e')};
    const muniScript japanese[] = {MUNI_MAKE_SCRIPT('J', 'p', 'a', 'n')};
    CHECK(Resolves("Circle", latin, 2), "Circle");
    CHECK(Resolves("\xD0\xA1\xD1\x96\xD0\xB3\xD1\x81\xD3\x80\xD0\xB5", cyrillic, 1), "Cyrillic");
    CHECK(Resolves("\xD0\xA1ir\xD1\x81l\xD0\xB5", nullptr, 0), "mixed Latin and Cyrillic");
    CHECK(Resolves("Circ1e", latin, 2), "a digit fits any script");
    CHECK(Resolves("C\xF0\x9D\x97\x82\xF0\x9D\x97\x8B", latin, 2), "math letters are Common");
    CHECK(Resolves("\xF0\x9D\x96\xA2\xF0\x9D\x97\x82", all, 1), "Common alone is every script");
    CHECK(Resolves("", all, 1), "empty text is every script");
    CHECK(Resolves("\xE3\x80\x86\xE5\x88\x87", han, 5), "Han with its writing systems");
    CHECK(Resolves("\xE3\x81\xAD\xE3\x82\xAC", japanese, 1), "Hiragana and Katakana are Jpan");
    muniScript one[1];
    size_t count = 0;
    CHECK(muniGetResolvedScripts("abc", 3, one, 1, &count).status == muni_errorCapacity &&
              count == 2,
          "the scripts do not fit");
    CHECK(muniGetResolvedScripts("\xD0\xA1i", 3, nullptr, 0, &count).status == muni_success &&
              count == 0,
          "no output for mixed scripts");
    size_t most = 0;
    muniScript scripts[64];
    for (uint32_t codePoint = 0; codePoint < 0x110000; codePoint += 1)
    {
        char text[4];
        size_t size = 0;
        if (muniEncodeUtf8(codePoint, text, sizeof(text), &size) == muni_success &&
            muniGetResolvedScripts(text, size, scripts, 64, &count).status == muni_success &&
            count > most)
        {
            most = count;
        }
    }
    printf("the largest resolved script set has %zu scripts\n", most);
    CHECK(most <= 64, "64 scripts are always enough");
}

static muniRestrictionLevel Level(const char* text)
{
    muniRestrictionLevel level = 0;
    muniTextResult result = muniGetRestrictionLevel(text, strlen(text), &level);
    return result.status == muni_success ? level : 0;
}

// A resolved script set is the intersection of its characters' sets, so
// no text has more scripts than its largest single character; none of
// those has more than an array of MUNI_MAX_RESOLVED_SCRIPTS holds.
static void TestResolvedScriptsBound(void)
{
    size_t most = 0;
    for (uint32_t codePoint = 0; codePoint <= 0x10FFFF; ++codePoint)
    {
        char text[4];
        size_t length = 0;
        size_t count = 0;
        if (muniEncodeUtf8(codePoint, text, sizeof(text), &length) == muni_success &&
            muniGetResolvedScripts(text, length, nullptr, 0, &count).status == muni_errorCapacity &&
            count > most)
        {
            most = count;
        }
    }
    CHECK(most > 1 && most <= MUNI_MAX_RESOLVED_SCRIPTS, "the bound holds for every character");
}

static void TestLevels(void)
{
    CHECK(Level("") == muni_restrictionAsciiOnly, "empty text");
    CHECK(Level("user_name") == muni_restrictionAsciiOnly, "ASCII");
    CHECK(Level("a!") == muni_restrictionUnrestricted, "! is outside the profile");
    CHECK(Level("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82") == muni_restrictionSingleScript,
          "Cyrillic");
    CHECK(Level("caf\xC3\xA9") == muni_restrictionSingleScript, "Latin beyond ASCII");
    CHECK(Level("abc\xE3\x81\xAD\xE5\x88\x87") == muni_restrictionHighlyRestrictive,
          "Latin, Hiragana and Han");
    CHECK(Level("a\xE5\x88\x87\xED\x95\x9C") == muni_restrictionHighlyRestrictive,
          "Latin, Han and Hangul");
    CHECK(Level("abc\xD8\xA8") == muni_restrictionModeratelyRestrictive, "Latin and Arabic");
    CHECK(Level("abc\xCE\xB1") == muni_restrictionMinimallyRestrictive, "Latin and Greek");
    CHECK(Level("p\xD0\xB0ypal") == muni_restrictionMinimallyRestrictive, "Latin and Cyrillic");
    CHECK(Level("\xD7\x90\xD8\xA8") == muni_restrictionMinimallyRestrictive, "Hebrew and Arabic");
    CHECK(muniIsIdentifierAllowed('a') && !muniIsIdentifierAllowed('!') &&
              muniIsIdentifierAllowed(0x0430) && !muniIsIdentifierAllowed(0x00AD) &&
              !muniIsIdentifierAllowed(0x110000),
          "Identifier_Status");
}

// Checks text held alone in a heap allocation of its length, so that
// AddressSanitizer sees a read past its end.
static bool Mixed(const char* text)
{
    size_t length = strlen(text);
    char* copy = malloc(length > 0 ? length : 1);
    if (copy == nullptr)
    {
        return false;
    }
    memcpy(copy, text, length);
    bool mixed = false;
    bool ok = muniCheckMixedNumbers(copy, length, &mixed).status == muni_success;
    free(copy);
    return ok && mixed;
}

static void TestNumbers(void)
{
    CHECK(!Mixed("abc123"), "ASCII digits");
    CHECK(Mixed("1\xE0\xA7\xA8"
                "3"),
          "ASCII and Bengali");
    CHECK(!Mixed("\xE0\xA7\xA7\xE0\xA7\xA8"), "Bengali alone");
    CHECK(Mixed("\xD9\xA0\xDB\xB0"), "Arabic-Indic and extended Arabic-Indic zeros");
    CHECK(Mixed("\xF0\x9D\x9F\x8E\xF0\x9D\x9F\x98"), "bold and double-struck math digits");
    CHECK(!Mixed("\xF0\x9D\x9F\x8F\xF0\x9D\x9F\x97"), "bold math digits alone");
}

static void TestErrors(void)
{
    uint8_t workspace[256];
    char output[256];
    size_t needed = 7;
    muniTextResult result =
        muniGetSkeleton("ab\xFF", 3, muni_bidiLeftToRight, workspace, 256, output, 256, &needed);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 2 && needed == 0,
          "ill-formed text");
    char marks[1 + 40 * 2];
    marks[0] = 'a';
    for (int i = 0; i < 40; i++)
    {
        marks[1 + 2 * i] = (char)0xCC;
        marks[2 + 2 * i] = (char)0x81;
    }
    needed = 7;
    result = muniGetSkeleton(marks, sizeof(marks), muni_bidiLeftToRight, workspace, 256, output,
                             256, &needed);
    CHECK(result.status == muni_errorLimit && result.offset > 0 && needed == 0, "too many marks");
    result = muniGetSkeleton("paypal", 6, muni_bidiLeftToRight, workspace, 256, output, 2, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 6 && memcmp(output, "pa", 2) == 0,
          "a short output");
    needed = 7;
    CHECK(muniGetSkeleton("a", 1, 3, workspace, 256, output, 256, &needed).status ==
                  muni_errorInvalid &&
              needed == 7,
          "an unknown direction, which leaves the size as it was");
    CHECK(muniGetSkeleton("a", 1, muni_bidiAuto, nullptr, 2, output, 256, &needed).status ==
              muni_errorInvalid,
          "no workspace for its size");
    needed = 1;
    result = muniGetSkeleton("a", 1, muni_bidiAuto, nullptr, 0, output, 256, &needed);
    CHECK(result.status == muni_errorCapacity && result.offset == 0 && needed == 0, "no workspace");
    // Latin text skips bidi, and still needs the whole workspace.
    needed = 1;
    result = muniGetSkeleton("paypal", 6, muni_bidiAuto, workspace, 11, output, 256, &needed);
    CHECK(result.status == muni_errorCapacity && result.offset == 0 && needed == 0,
          "a workspace one byte short");
    needed = 1;
    result =
        muniGetSkeleton("\xD7\x90\xD7\x91", 4, muni_bidiAuto, workspace, 7, output, 256, &needed);
    CHECK(result.status == muni_errorCapacity && result.offset == 0 && needed == 0,
          "a workspace one byte short for bidi");
    result =
        muniGetSkeleton("\xD7\x90\xD7\x91", 4, muni_bidiAuto, workspace, 8, output, 256, &needed);
    CHECK(result.status == muni_success && needed > 0, "a workspace of exactly two bytes a byte");
    CHECK(muniGetSkeleton(nullptr, 0, muni_bidiAuto, nullptr, 0, nullptr, 0, &needed).status ==
                  muni_success &&
              needed == 0,
          "empty text");
    muniRestrictionLevel level = muni_restrictionAsciiOnly;
    result = muniGetRestrictionLevel(nullptr, 1, &level);
    CHECK(result.status == muni_errorInvalid && level == muni_restrictionAsciiOnly,
          "no text with a length has no level");
    CHECK(muniGetRestrictionLevel("a", 1, nullptr).status == muni_errorInvalid, "no level out");
    {
        muniScript one[1] = {MUNI_SCRIPT_COMMON};
        size_t many = 7;
        CHECK(muniGetResolvedScripts(nullptr, 1, one, 1, &many).status == muni_errorInvalid &&
                  many == 7 && one[0] == MUNI_SCRIPT_COMMON,
              "no text with a length has no scripts");
        CHECK(muniGetResolvedScripts("a", 1, nullptr, 1, &many).status == muni_errorInvalid &&
                  many == 7,
              "no scripts with a capacity");
        CHECK(muniGetResolvedScripts("a", 1, one, 1, nullptr).status == muni_errorInvalid &&
                  one[0] == MUNI_SCRIPT_COMMON,
              "no count");
    }
    result = muniGetRestrictionLevel("a\xC0", 2, &level);
    CHECK(result.status != muni_success && result.offset == 1, "ill-formed text has no level");
    // A truncated euro sign after Latin and Cyrillic, alone in a heap
    // allocation of its length so that AddressSanitizer sees a read past it.
    static const char cut[] = "a\xD0\xA1\xE2\x82";
    char* text = malloc(sizeof(cut) - 1);
    CHECK(text != nullptr, "allocation");
    if (text != nullptr)
    {
        memcpy(text, cut, sizeof(cut) - 1);
        muniScript scripts[2] = {MUNI_SCRIPT_COMMON, MUNI_SCRIPT_COMMON};
        size_t count = 7;
        result = muniGetResolvedScripts(text, sizeof(cut) - 1, scripts, 2, &count);
        CHECK(result.status == muni_errorUtf8Truncated && result.offset == 3 && count == 7 &&
                  scripts[0] == MUNI_SCRIPT_COMMON && scripts[1] == MUNI_SCRIPT_COMMON,
              "ill-formed text has no scripts, and nothing is written");
        free(text);
    }
    bool mixed = false;
    CHECK(muniCheckMixedNumbers("1", 1, nullptr).status == muni_errorInvalid &&
              muniCheckMixedNumbers("\xFF", 1, &mixed).status == muni_errorUtf8Lead,
          "mixed number errors");
    mixed = true;
    CHECK(muniCheckMixedNumbers(nullptr, 1, &mixed).status == muni_errorInvalid && mixed,
          "no text with a length has no answer");
    needed = 7;
    memcpy(output, "xxxx", 4);
    CHECK(muniGetSkeleton(nullptr, 1, muni_bidiAuto, workspace, 256, output, 256, &needed).status ==
                  muni_errorInvalid &&
              needed == 7 && memcmp(output, "xxxx", 4) == 0,
          "no text with a length has no skeleton");
    CHECK(muniGetSkeleton("a", 1, muni_bidiAuto, workspace, 256, nullptr, 256, &needed).status ==
                  muni_errorInvalid &&
              needed == 7,
          "no output with a capacity");
    CHECK(muniGetSkeleton("a", 1, muni_bidiAuto, workspace, 256, output, 256, nullptr).status ==
                  muni_errorInvalid &&
              memcmp(output, "xxxx", 4) == 0,
          "no needed size out");
}

// An empty text may be NULL. It is ASCII, mixes no numbers, and like any
// text of Common characters alone resolves to the one script Zyyy.
static void TestEmptyVerdicts(void)
{
    muniRestrictionLevel level = muni_restrictionUnrestricted;
    CHECK(muniGetRestrictionLevel(nullptr, 0, &level).status == muni_success &&
              level == muni_restrictionAsciiOnly,
          "the level of an empty text");
    bool mixed = true;
    CHECK(muniCheckMixedNumbers(nullptr, 0, &mixed).status == muni_success && !mixed,
          "an empty text mixes no numbers");
    muniScript script = MUNI_MAKE_SCRIPT('L', 'a', 't', 'n');
    size_t count = 9;
    CHECK(muniGetResolvedScripts(nullptr, 0, &script, 1, &count).status == muni_success &&
              count == 1 && script == MUNI_SCRIPT_COMMON,
          "an empty text resolves to Zyyy");
}

// A skeleton takes work in proportion to its text, bidi included: a
// Hebrew letter turns bidi on for a long run of FSIs with no PDI, which
// would outlast the suite's timeout if the work grew faster.
static void TestLongIsolateRun(void)
{
    const size_t units = 512 * 1024; // a Hebrew letter, then 2 MiB of FSI and a digit
    size_t length = 2 + units * 4;
    char* text = malloc(length);
    uint8_t* workspace = malloc(2 * length);
    CHECK(text != nullptr && workspace != nullptr, "memory for a long text");
    if (text != nullptr && workspace != nullptr)
    {
        memcpy(text, "\xD7\x90", 2);
        for (size_t i = 0; i < units; i++)
        {
            memcpy(text + 2 + 4 * i,
                   "\xE2\x81\xA8"
                   "1",
                   4);
        }
        size_t needed = 0;
        muniTextResult result = muniGetSkeleton(text, length, muni_bidiAuto, workspace, 2 * length,
                                                nullptr, 0, &needed);
        // The FSIs are default ignorables, so the alef and the digits remain.
        CHECK(result.status == muni_errorCapacity && needed == 2 + units,
              "the skeleton of a long run of FSIs");
    }
    free(text);
    free(workspace);
}

// An output that overlaps the text, on either side, is refused and
// nothing is written. The text is 8 bytes and so is its skeleton, and the
// output starts 0, 1 or 7 bytes after the text or 1 or 7 bytes before
// it. Right beside the text, 8 bytes after or before it, it is apart.
static void TestOverlap(void)
{
    enum
    {
        size = 8
    };
    static const char input[size + 1] = "abcdefgh";
    static const ptrdiff_t shifts[] = {0, 1, size - 1, -1, -(size - 1)};
    uint8_t workspace[2 * size];
    char expected[size];
    size_t needed = 0;
    muniTextResult result = muniGetSkeleton(input, size, muni_bidiLeftToRight, workspace,
                                            sizeof(workspace), expected, size, &needed);
    CHECK(result.status == muni_success && needed == size, "the skeleton of 8 letters is 8 bytes");
    char buffer[3 * size];
    char* text = buffer + size;
    bool refused = true;
    for (size_t i = 0; i < sizeof(shifts) / sizeof(shifts[0]); i++)
    {
        memset(buffer, '#', sizeof(buffer));
        memcpy(text, input, size);
        char before[sizeof(buffer)];
        memcpy(before, buffer, sizeof(buffer));
        needed = 99;
        result = muniGetSkeleton(text, size, muni_bidiLeftToRight, workspace, sizeof(workspace),
                                 text + shifts[i], size, &needed);
        refused = refused && result.status == muni_errorInvalid && needed == 99 &&
                  memcmp(buffer, before, sizeof(buffer)) == 0;
    }
    CHECK(refused, "an output that overlaps the text refused, nothing written");
    bool apart = true;
    for (int side = 0; side < 2; side++)
    {
        memset(buffer, '#', sizeof(buffer));
        memcpy(text, input, size);
        char* output = side == 0 ? text + size : text - size;
        result = muniGetSkeleton(text, size, muni_bidiLeftToRight, workspace, sizeof(workspace),
                                 output, size, &needed);
        apart = apart && result.status == muni_success && needed == size &&
                memcmp(output, expected, size) == 0 && memcmp(text, input, size) == 0;
    }
    CHECK(apart, "an output right beside the text, on either side, written");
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
        uint8_t workspace[2];
        char output[4] = {7, 7, 7, 7};
        size_t needed = 99;
        refused =
            refused &&
            muniGetSkeleton("a", 1, s_negative[i], workspace, sizeof(workspace), output, 4, &needed)
                    .status == muni_errorInvalid &&
            needed == 99 && output[0] == 7;
    }
    CHECK(refused, "a negative direction refused");
}

// Writes before, "a" with marks acute accents, and after into text, and
// returns its length.
static size_t MarksText(char* text, const char* before, int marks, const char* after)
{
    size_t length = strlen(before);
    memcpy(text, before, length);
    text[length++] = 'a';
    for (int i = 0; i < marks; i++)
    {
        text[length++] = (char)0xCC;
        text[length++] = (char)0x81;
    }
    memcpy(text + length, after, strlen(after));
    return length + strlen(after);
}

// A skeleton refused for a run of marks past the segment limit writes
// the skeleton of the text shown before that run, whole, counts it in
// neededOut, and writes nothing from the run on. Left to right, that is
// "pq", as muniNormalize gives; right to left, the run is shown after the
// Hebrew letters that follow it in the text.
static void TestLimitLeavesTheRest(void)
{
    static const struct
    {
        muniBidiDirection direction;
        const char* before;
        const char* after;
        const char* shownBefore; // the text shown before the run, in the same direction
    } cases[] = {
        {muni_bidiLeftToRight, "pq", "xyz", "pq"},
        {muni_bidiRightToLeft, "\xD7\x90\xD7\x91", "\xD7\x92\xD7\x93", "\xD7\x92\xD7\x93"},
    };
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++)
    {
        uint8_t workspace[256];
        char expected[256];
        size_t expectedNeeded = 0;
        CHECK(muniGetSkeleton(cases[c].shownBefore, strlen(cases[c].shownBefore),
                              cases[c].direction, workspace, sizeof(workspace), expected,
                              sizeof(expected), &expectedNeeded)
                          .status == muni_success &&
                  expectedNeeded > 0,
              "the skeleton of the text shown before the run");
        char text[128];
        size_t length = MarksText(text, cases[c].before, 40, cases[c].after);
        char output[256];
        memset(output, '#', sizeof(output));
        size_t needed = 7;
        muniTextResult result = muniGetSkeleton(text, length, cases[c].direction, workspace,
                                                sizeof(workspace), output, sizeof(output), &needed);
        CHECK(result.status == muni_errorLimit && needed == expectedNeeded &&
                  memcmp(output, expected, needed) == 0,
              "a limit writes the skeleton of the text before the run and counts it");
        bool untouched = true;
        for (size_t i = needed < sizeof(output) ? needed : sizeof(output); i < sizeof(output); i++)
        {
            untouched = untouched && output[i] == '#';
        }
        CHECK(untouched, "a limit writes nothing from the run that hit it on");
        if (cases[c].direction == muni_bidiLeftToRight)
        {
            CHECK(needed == 2 && memcmp(output, "pq", 2) == 0, "left to right, \"pq\"");
        }
    }
}

#ifdef MUNI_UCD_DATA
// Identifier_Status of every code point against IdentifierStatus.txt,
// read here without the generator; Restricted is its @missing value.
static void TestIdentifierStatusAgainstTheUcd(void)
{
    static const UcdName statuses[] = {{"Restricted", "Restricted", 0}, {"Allowed", "Allowed", 1}};
    static uint8_t table[UCD_CODE_POINTS];
    memset(table, 0, sizeof(table));
    bool read = UcdFill("IdentifierStatus.txt", nullptr, 0, statuses, 2, table);
    int failures = 0;
    for (uint32_t c = 0; c < UCD_CODE_POINTS; c++)
    {
        if ((muniIsIdentifierAllowed(c) ? 1 : 0) != table[c] && failures++ < 5)
        {
            printf("Identifier_Status of U+%04X differs\n", (unsigned)c);
        }
    }
    CHECK(read && failures == 0, "Identifier_Status of every code point");
}

// The prototypes of confusables.txt: s_prototypes[c] is 1 more than the
// offset of c's prototype in s_prototypePool, which ends it with 0, or 0
// when c has none.
static uint32_t s_prototypes[UCD_CODE_POINTS];
static uint32_t s_prototypePool[1u << 16];
static uint8_t s_ignorable[UCD_CODE_POINTS];

static bool LoadPrototypes(void)
{
    memset(s_prototypes, 0, sizeof(s_prototypes));
    memset(s_ignorable, 0, sizeof(s_ignorable));
    if (!UcdFillBinary("DerivedCoreProperties.txt", "Default_Ignorable_Code_Point", s_ignorable))
    {
        return false;
    }
    FILE* file = UcdOpen("confusables.txt");
    if (file == nullptr)
    {
        return false;
    }
    static char buffer[4096];
    UcdLine line;
    size_t used = 0;
    bool fits = true;
    while (UcdNext(file, buffer, sizeof(buffer), &line))
    {
        s_prototypes[line.first] = (uint32_t)used + 1;
        for (char* item = strtok(line.fields[0], " "); item != nullptr && fits;
             item = strtok(nullptr, " "))
        {
            s_prototypePool[used++] = (uint32_t)strtoul(item, nullptr, 16);
            fits = used + 1 < sizeof(s_prototypePool) / sizeof(s_prototypePool[0]);
        }
        s_prototypePool[used++] = 0;
    }
    fclose(file);
    return fits && used > 10000;
}

// The NFD of UTF-8 text as code points, through the library's NFD.
static size_t Decomposed(const char* text, size_t length, uint32_t* codePoints, size_t capacity)
{
    char nfd[MAX_TEXT];
    size_t needed = 0;
    size_t count = 0;
    if (muniNormalize(text, length, muni_nfd, muni_convertStrict, nfd, sizeof(nfd), &needed)
                .status != muni_success ||
        muniConvertUtf8ToUtf32(nfd, needed, muni_convertStrict, codePoints, capacity, &count)
                .status != muni_success)
    {
        return 0;
    }
    return count;
}

// The skeleton of every code point alone in a left-to-right paragraph
// against the definition of UTS #39 section 4 over the UCD files: NFD,
// the default ignorables removed, each code point replaced by its
// prototype, and NFD again. The library's NFD, which the normalization
// suite checks against NormalizationTest.txt, does both NFDs.
static void TestSkeletonsAgainstTheUcd(void)
{
    CHECK(LoadPrototypes(), "confusables.txt and DerivedCoreProperties.txt read");
    int failures = 0;
    for (uint32_t c = 0; c < UCD_CODE_POINTS; c++)
    {
        if (c >= 0xD800 && c < 0xE000)
        {
            continue;
        }
        char text[4];
        size_t length = 0;
        (void)muniEncodeUtf8(c, text, sizeof(text), &length);
        uint32_t decomposed[64];
        size_t count = Decomposed(text, length, decomposed, 64);
        uint32_t mapped[256];
        size_t mappedCount = 0;
        for (size_t i = 0; i < count; i++)
        {
            uint32_t d = decomposed[i];
            if (s_ignorable[d] != 0)
            {
                continue;
            }
            if (s_prototypes[d] == 0)
            {
                mapped[mappedCount++] = d;
                continue;
            }
            for (const uint32_t* prototype = &s_prototypePool[s_prototypes[d] - 1];
                 *prototype != 0 && mappedCount < 256; prototype++)
            {
                mapped[mappedCount++] = *prototype;
            }
        }
        char joined[MAX_TEXT * 4];
        size_t joinedSize = 0;
        char expected[MAX_TEXT * 4];
        size_t expectedSize = 0;
        bool computed = muniConvertUtf32ToUtf8(mapped, mappedCount, muni_convertStrict, joined,
                                               sizeof(joined), &joinedSize)
                                .status == muni_success &&
                        muniNormalize(joined, joinedSize, muni_nfd, muni_convertStrict, expected,
                                      sizeof(expected), &expectedSize)
                                .status == muni_success;
        uint8_t workspace[8];
        char skeleton[MAX_TEXT * 4];
        size_t skeletonSize = 0;
        muniTextResult result =
            muniGetSkeleton(text, length, muni_bidiLeftToRight, workspace, sizeof(workspace),
                            skeleton, sizeof(skeleton), &skeletonSize);
        if ((count == 0 || !computed || result.status != muni_success ||
             skeletonSize != expectedSize || memcmp(skeleton, expected, expectedSize) != 0) &&
            failures++ < 5)
        {
            printf("the skeleton of U+%04X differs\n", (unsigned)c);
        }
    }
    CHECK(failures == 0, "the skeleton of every code point alone matches the UCD");
}
#endif

int main(void)
{
    CHECK(HashSecurity() == muniSecurityHash, "the Security table matches the generator");
    TestConfusables();
    TestSkeletons();
    TestScripts();
    TestResolvedScriptsBound();
    TestLevels();
    TestNumbers();
    TestErrors();
    TestEmptyVerdicts();
    TestOverlap();
    TestNegativeDirection();
    TestLongIsolateRun();
    TestLimitLeavesTheRest();
#ifdef MUNI_UCD_DATA
    TestIdentifierStatusAgainstTheUcd();
    TestSkeletonsAgainstTheUcd();
#endif
    return s_failures == 0 ? 0 : 1;
}
