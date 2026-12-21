// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Normalization against NormalizationTest.txt: every invariant of its
// five columns under the four forms, and, as its Part 1 asks, every code
// point it does not list left alone by all four. Quick checks are held
// to the results: a Yes must leave the text alone and a No must change
// it. The decomposition and composition pairs of every code point
// against the UCD files.

#include "test_harness.h"

#include "maul-unicode/encoding.h"
#include "maul-unicode/normalize.h"
#include "maul-unicode/properties.h"

#ifdef MUNI_UCD_DATA
#include "ucd.h"
#endif

#include <stdlib.h>
#include <string.h>

#define MAX_TEXT 512

typedef struct Text
{
    char bytes[MAX_TEXT];
    size_t length;
} Text;

static bool ParseColumn(const char* field, Text* out)
{
    out->length = 0;
    const char* cursor = field;
    while (*cursor != '\0' && *cursor != ';')
    {
        char* end = nullptr;
        unsigned long codePoint = strtoul(cursor, &end, 16);
        if (end == cursor)
        {
            cursor += 1;
            continue;
        }
        size_t size = 0;
        if (muniEncodeUtf8((uint32_t)codePoint, out->bytes + out->length, MAX_TEXT - out->length,
                           &size) != muni_success)
        {
            return false;
        }
        out->length += size;
        cursor = end;
    }
    return true;
}

// Whether the form of source is expected, and the quick check agrees.
static bool Normalizes(const Text* source, muniNormalForm form, const Text* expected)
{
    static char output[MAX_TEXT * 18];
    size_t needed = 0;
    muniTextResult result = muniNormalize(source->bytes, source->length, form, muni_convertStrict,
                                          output, sizeof(output), &needed);
    if (result.status != muni_success || needed != expected->length ||
        memcmp(output, expected->bytes, needed) != 0)
    {
        return false;
    }
    muniQuickCheck answer = muni_quickCheckMaybe;
    if (muniCheckNormalization(source->bytes, source->length, form, &answer).status != muni_success)
    {
        return false;
    }
    bool same = needed == source->length && memcmp(output, source->bytes, needed) == 0;
    return answer == muni_quickCheckMaybe || (answer == muni_quickCheckYes) == same;
}

// The invariants of one line: c2 = NFC(c1..c3), c4 = NFC(c4, c5),
// c3 = NFD(c1..c3), c5 = NFD(c4, c5), c4 = NFKC(c1..c5), c5 = NFKD(c1..c5).
static bool CheckLine(const Text* c)
{
    for (int i = 0; i < 5; i++)
    {
        const Text* composed = i < 3 ? &c[1] : &c[3];
        const Text* decomposed = i < 3 ? &c[2] : &c[4];
        if (!Normalizes(&c[i], muni_nfc, composed) || !Normalizes(&c[i], muni_nfd, decomposed) ||
            !Normalizes(&c[i], muni_nfkc, &c[3]) || !Normalizes(&c[i], muni_nfkd, &c[4]))
        {
            return false;
        }
    }
    return true;
}

static void TestConformance(void)
{
    FILE* file = fopen(MUNI_UCD_DATA "/NormalizationTest.txt", "r");
    CHECK(file != nullptr, "NormalizationTest.txt opens");
    if (file == nullptr)
    {
        return;
    }
    static uint8_t listed[0x110000];
    static char line[4096];
    static Text columns[5];
    int part = -1;
    int cases = 0;
    int failures = 0;
    int lineNumber = 0;
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        lineNumber += 1;
        if (strncmp(line, "@Part", 5) == 0)
        {
            part = atoi(line + 5);
            continue;
        }
        if (line[0] == '#' || line[0] == '\n')
        {
            continue;
        }
        const char* field = line;
        bool parsed = true;
        for (int i = 0; i < 5 && parsed; i++)
        {
            parsed = ParseColumn(field, &columns[i]);
            field = strchr(field, ';') + 1;
        }
        if (part == 1)
        {
            listed[strtoul(line, nullptr, 16)] = 1;
        }
        cases += 1;
        if (!parsed || !CheckLine(columns))
        {
            if (failures < 10)
            {
                printf("NormalizationTest.txt:%d: %s", lineNumber, line);
            }
            failures += 1;
        }
    }
    fclose(file);
    printf("NormalizationTest.txt: %d cases, %d failures\n", cases, failures);
    CHECK(cases > 19000 && failures == 0, "every NormalizationTest case");
    int unchanged = 0;
    for (uint32_t codePoint = 0; codePoint < 0x110000; codePoint++)
    {
        if (listed[codePoint] || (codePoint >= 0xD800 && codePoint <= 0xDFFF))
        {
            continue;
        }
        Text single;
        (void)muniEncodeUtf8(codePoint, single.bytes, sizeof(single.bytes), &single.length);
        bool same = true;
        for (muniNormalForm form = 0; form < 4 && same; form++)
        {
            same = Normalizes(&single, form, &single);
        }
        unchanged += same ? 0 : 1;
        if (!same && unchanged <= 5)
        {
            printf("U+%04X changes but is not in Part 1\n", codePoint);
        }
    }
    CHECK(unchanged == 0, "code points outside Part 1 stay the same");
}

// muniCheckNormalization refuses a NULL text with a length, a NULL
// answer and an unknown form, and writes no answer.
static void TestCheckArguments(void)
{
    muniQuickCheck answer = muni_quickCheckMaybe;
    muniTextResult result = muniCheckNormalization(nullptr, 1, muni_nfc, &answer);
    CHECK(result.status == muni_errorInvalid && result.offset == 0 &&
              answer == muni_quickCheckMaybe,
          "no text with a length");
    CHECK(muniCheckNormalization("a", 1, muni_nfc, nullptr).status == muni_errorInvalid,
          "no answer");
    result = muniCheckNormalization("a", 1, (muniNormalForm)9, &answer);
    CHECK(result.status == muni_errorInvalid && answer == muni_quickCheckMaybe, "an unknown form");
}

static void TestLimitsAndErrors(void)
{
    char output[256];
    size_t needed = 0;
    // "a" and 40 combining acute accents: more marks than a segment holds.
    char marks[1 + 40 * 2];
    marks[0] = 'a';
    for (int i = 0; i < 40; i++)
    {
        marks[1 + 2 * i] = (char)0xCC;
        marks[2 + 2 * i] = (char)0x81;
    }
    muniTextResult result =
        muniNormalize(marks, sizeof(marks), muni_nfc, muni_convertStrict, output, 256, &needed);
    CHECK(result.status == muni_errorLimit && result.offset > 0, "too many marks is refused");
    // A segment holds the starter and MUNI_MAX_NORMALIZATION_SEGMENT - 1
    // marks; the next mark, at byte 1 + 2 * 31, is the first refused.
    size_t fits = 1 + 2 * (MUNI_MAX_NORMALIZATION_SEGMENT - 1);
    result = muniNormalize(marks, fits, muni_nfd, muni_convertStrict, output, 256, &needed);
    CHECK(result.status == muni_success && needed == fits, "a full segment");
    result = muniNormalize(marks, fits + 2, muni_nfd, muni_convertStrict, output, 256, &needed);
    CHECK(result.status == muni_errorLimit && result.offset == fits, "one mark past the segment");
    result = muniNormalize("e\xCC\x81", 3, muni_nfc, muni_convertStrict, output, 1, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 2, "e and acute need two bytes");
    result = muniNormalize("a\xFF", 2, muni_nfc, muni_convertStrict, output, 256, &needed);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 1 && needed == 1,
          "ill-formed input in strict mode");
    result = muniNormalize("a\xFF", 2, muni_nfc, muni_convertReplace, output, 256, &needed);
    CHECK(result.status == muni_success && needed == 4, "ill-formed input replaced");
    CHECK(muniNormalize("a", 1, 7, muni_convertStrict, output, 256, &needed).status ==
              muni_errorInvalid,
          "an unknown form");
    needed = 7;
    memcpy(output, "xxxx", 4);
    CHECK(muniNormalize(nullptr, 1, muni_nfc, muni_convertStrict, output, 256, &needed).status ==
                  muni_errorInvalid &&
              needed == 7 && memcmp(output, "xxxx", 4) == 0,
          "no text with a length, and nothing is written");
    CHECK(muniNormalize("a", 1, muni_nfc, muni_convertStrict, nullptr, 256, &needed).status ==
                  muni_errorInvalid &&
              needed == 7,
          "no output with a capacity");
    CHECK(muniNormalize("a", 1, muni_nfc, muni_convertStrict, output, 256, nullptr).status ==
                  muni_errorInvalid &&
              memcmp(output, "xxxx", 4) == 0,
          "no needed size out");
    // An empty text may be NULL, and is normalized in every form.
    bool empty = true;
    for (muniNormalForm form = muni_nfc; form <= muni_nfkd; form++)
    {
        needed = 9;
        muniQuickCheck answer = muni_quickCheckNo;
        empty = empty &&
                muniNormalize(nullptr, 0, form, muni_convertStrict, nullptr, 0, &needed).status ==
                    muni_success &&
                needed == 0 &&
                muniCheckNormalization(nullptr, 0, form, &answer).status == muni_success &&
                answer == muni_quickCheckYes;
    }
    CHECK(empty, "an empty text is normalized in every form");
    uint32_t first = 0;
    uint32_t second = 0;
    size_t count = 9;
    CHECK(muniDecomposePair(0x00E9, &first, &second, &count) == muni_success && count == 2 &&
              first == 'e' && second == 0x0301,
          "e acute decomposes");
    CHECK(muniDecomposePair(0xAC01, &first, &second, &count) == muni_success && count == 2 &&
              first == 0xAC00 && second == 0x11A8,
          "a Hangul LVT syllable splits into LV and T");
    CHECK(muniDecomposePair(0x212B, &first, &second, &count) == muni_success && count == 1 &&
              first == 0x00C5 && second == 0,
          "the angstrom sign is a singleton");
    CHECK(muniDecomposePair('a', &first, &second, &count) == muni_success && count == 0 &&
              first == 0 && second == 0,
          "a does not decompose");
    count = 9;
    CHECK(muniDecomposePair(0x00E9, &first, nullptr, &count) == muni_errorInvalid && count == 9,
          "a NULL output");
    second = 5;
    CHECK(muniDecomposePair(0x00E9, nullptr, &second, &count) == muni_errorInvalid && second == 5 &&
              count == 9,
          "a NULL first output");
    CHECK(muniDecomposePair(0x00E9, &first, &second, nullptr) == muni_errorInvalid, "no count");
    CHECK(muniComposePair('e', 0x0301) == 0x00E9, "e and acute compose");
    CHECK(muniComposePair(0x1100, 0x1161) == 0xAC00, "Hangul L and V compose");
    CHECK(muniComposePair(0x0915, 0x093C) == 0, "U+0958 is excluded from composition");
    for (int i = 0; i < 2; i++)
    {
        uint32_t past = i == 0 ? 0x110000 : UINT32_MAX;
        first = 1;
        second = 1;
        count = 9;
        CHECK(muniDecomposePair(past, &first, &second, &count) == muni_success && count == 0 &&
                  first == 0 && second == 0,
              "past U+10FFFF does not decompose");
        CHECK(muniComposePair(past, 0x0301) == 0 && muniComposePair('e', past) == 0 &&
                  muniComposePair(0x1100, past) == 0 && muniComposePair(0xAC00, past) == 0 &&
                  muniComposePair(past, 0x1161) == 0,
              "past U+10FFFF composes with nothing, Hangul included");
    }
}

// An output that overlaps the text, on either side, is refused and
// nothing is written. The text is 8 bytes and so is its normal form, and
// the output starts 0, 1 or 7 bytes after the text or 1 or 7 bytes before
// it. Right beside the text, 8 bytes after or before it, it is apart.
static void TestOverlap(void)
{
    enum
    {
        size = 8
    };
    static const char input[size + 1] = "Abcdefgh";
    static const ptrdiff_t shifts[] = {0, 1, size - 1, -1, -(size - 1)};
    char buffer[3 * size];
    char* text = buffer + size;
    bool refused = true;
    for (size_t i = 0; i < sizeof(shifts) / sizeof(shifts[0]); i++)
    {
        memset(buffer, '#', sizeof(buffer));
        memcpy(text, input, size);
        char before[sizeof(buffer)];
        memcpy(before, buffer, sizeof(buffer));
        size_t needed = 99;
        muniTextResult result = muniNormalize(text, size, muni_nfc, muni_convertStrict,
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
        size_t needed = 0;
        char* output = side == 0 ? text + size : text - size;
        muniTextResult result =
            muniNormalize(text, size, muni_nfc, muni_convertStrict, output, size, &needed);
        apart = apart && result.status == muni_success && needed == size &&
                memcmp(output, input, size) == 0 && memcmp(text, input, size) == 0;
    }
    CHECK(apart, "an output right beside the text, on either side, written");
}

// More of the limits: an output that fits exactly, the quick check of
// ill-formed text, and the trailing consonants a Hangul LV syllable
// takes, U+11A8 to U+11C2 and no further.
static void TestEdges(void)
{
    char output[4];
    size_t needed = 0;
    muniTextResult result =
        muniNormalize("e\xCC\x81", 3, muni_nfc, muni_convertStrict, output, 2, &needed);
    CHECK(result.status == muni_success && needed == 2 && memcmp(output, "\xC3\xA9", 2) == 0,
          "two bytes into two");
    muniQuickCheck answer = muni_quickCheckYes;
    result = muniCheckNormalization("a\xFF", 2, muni_nfc, &answer);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 1, "the check finds the fault");
    // U+0340 is NFC_Quick_Check=No, and U+0316 below U+0301 is out of
    // order; either settles the answer, and the fault after it still counts.
    result = muniCheckNormalization("a\xCD\x80"
                                    "b\xFF",
                                    5, muni_nfc, &answer);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 4 && answer == muni_quickCheckYes,
          "a fault after a No code point");
    result = muniCheckNormalization("a\xCC\x81\xCC\x96\xFF", 6, muni_nfd, &answer);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 5 && answer == muni_quickCheckYes,
          "a fault after marks out of order");
    CHECK(muniComposePair(0xAC00, 0x11C2) == 0xAC1B, "the last trailing consonant composes");
    CHECK(muniComposePair(0xAC00, 0x11C3) == 0, "the next code point does not");
}

// Whether text normalizes to expected in form, in replace mode.
static bool NormalizesTo(const char* text, size_t length, muniNormalForm form, const char* expected,
                         size_t expectedLength)
{
    char output[64];
    size_t needed = 0;
    muniTextResult result =
        muniNormalize(text, length, form, muni_convertReplace, output, sizeof(output), &needed);
    return result.status == muni_success && needed == expectedLength &&
           memcmp(output, expected, needed) == 0;
}

// Runs of code points that need no segment of their own are copied as
// they are, all but the last, which a mark after it may still change.
static void TestCopiedRuns(void)
{
    CHECK(NormalizesTo("abce\xCC\x81", 6, muni_nfc, "abc\xC3\xA9", 5),
          "the last of a run composes with the mark after it");
    CHECK(NormalizesTo("abc\xC3\xA9x", 6, muni_nfd, "abce\xCC\x81x", 7),
          "a decomposing code point ends a run in NFD");
    CHECK(NormalizesTo("x\xEA\xB0\x80\xE1\x86\xA8", 7, muni_nfc, "x\xEA\xB0\x81", 4),
          "a Hangul syllable at the end of a run takes the trailing consonant after it");
    // U+0315 has class 232 and is NFC_QC=Yes; it is no run's member, so
    // U+0300 (230) still moves before it and composes with the a.
    CHECK(NormalizesTo("xa\xCC\x95\xCC\x80", 6, muni_nfc, "x\xC3\xA0\xCC\x95", 5),
          "a mark that is NFC_QC=Yes still takes part in ordering");
    CHECK(NormalizesTo("\xD0\xBA\xD0\xBE\xD1\x82\xC2\xA0!", 9, muni_nfkc,
                       "\xD0\xBA\xD0\xBE\xD1\x82 !", 8),
          "a compatibility character ends a run in NFKC");
    CHECK(NormalizesTo("\xD0\xBA\xD0\xBE\xD1\x82\xC2\xA0!", 9, muni_nfc,
                       "\xD0\xBA\xD0\xBE\xD1\x82\xC2\xA0!", 9),
          "and is copied in NFC");
    CHECK(NormalizesTo("ab\xFF"
                       "cd",
                       5, muni_nfc,
                       "ab\xEF\xBF\xBD"
                       "cd",
                       7),
          "an ill-formed byte in a run is replaced");
    char output[8] = {0};
    size_t needed = 0;
    muniTextResult result = muniNormalize("ab\xFF"
                                          "cd",
                                          5, muni_nfc, muni_convertStrict, output, 8, &needed);
    CHECK(result.status == muni_errorUtf8Lead && result.offset == 2 && needed == 2 &&
              memcmp(output, "ab", 2) == 0,
          "an ill-formed byte in a run, in strict mode");
    memset(output, 0, sizeof(output));
    result = muniNormalize("abcdef", 6, muni_nfd, muni_convertStrict, output, 3, &needed);
    CHECK(result.status == muni_errorCapacity && needed == 6 && memcmp(output, "abc\0", 4) == 0,
          "a run cut by the capacity writes what fits and counts the rest");
}

// A run of ASCII is scanned eight bytes at a time. A mark after it, at
// every offset from a word's start and past the scan's last full word,
// still composes with the last letter of the run, or a decomposing letter
// still ends it; each text lies alone in its heap allocation.
static void TestAsciiRuns(void)
{
    bool all = true;
    for (size_t before = 0; before <= 20 && all; before++)
    {
        for (size_t after = 0; after <= 10 && all; after++)
        {
            char decomposed[40];
            char composed[40];
            size_t d = 0;
            size_t c = 0;
            for (size_t i = 0; i < before; i++)
            {
                decomposed[d++] = (char)('a' + i % 26);
                composed[c++] = (char)('a' + i % 26);
            }
            memcpy(decomposed + d, "e\xCC\x81", 3); // e and U+0301
            d += 3;
            memcpy(composed + c, "\xC3\xA9", 2); // U+00E9
            c += 2;
            for (size_t i = 0; i < after; i++)
            {
                decomposed[d++] = (char)('z' - i % 26);
                composed[c++] = (char)('z' - i % 26);
            }
            char* source = malloc(d);
            char* target = malloc(c);
            all = source != nullptr && target != nullptr;
            if (all)
            {
                memcpy(source, decomposed, d);
                memcpy(target, composed, c);
                all = NormalizesTo(source, d, muni_nfc, composed, c) &&
                      NormalizesTo(source, d, muni_nfkc, composed, c) &&
                      NormalizesTo(target, c, muni_nfd, decomposed, d) &&
                      NormalizesTo(target, c, muni_nfkd, decomposed, d) &&
                      NormalizesTo(source, d, muni_nfd, decomposed, d);
            }
            if (!all)
            {
                printf("ASCII runs: %zu letters before the mark, %zu after\n", before, after);
            }
            free(source);
            free(target);
        }
    }
    CHECK(all, "a mark composes with the last of a run of ASCII at every offset");
}

// Normalizes prefix, repeated count times, then tail, in form, from its
// own heap allocation, and whether it gives expected, prefix repeated as
// many times before expectedTail.
static bool RunNormalizesTo(const char* prefix, size_t count, const char* tail, muniNormalForm form,
                            const char* expectedTail)
{
    char text[128];
    char expected[128];
    size_t length = 0;
    size_t expectedLength = 0;
    for (size_t i = 0; i < count; i++)
    {
        memcpy(text + length, prefix, strlen(prefix));
        length += strlen(prefix);
        memcpy(expected + expectedLength, prefix, strlen(prefix));
        expectedLength += strlen(prefix);
    }
    memcpy(text + length, tail, strlen(tail));
    length += strlen(tail);
    memcpy(expected + expectedLength, expectedTail, strlen(expectedTail));
    expectedLength += strlen(expectedTail);
    char* source = malloc(length);
    if (source == nullptr)
    {
        return false;
    }
    memcpy(source, text, length);
    bool same = NormalizesTo(source, length, form, expected, expectedLength);
    free(source);
    return same;
}

// Runs of two- and three-byte code points are read without the general
// decoder, and three-byte ones in a block where every code point is
// inert without the table. Each case puts the code point that ends the
// run, or the mark that changes its last member, after 0 to 6 members.
static void TestMultibyteRuns(void)
{
    bool all = true;
    for (size_t count = 0; count <= 6 && all; count++)
    {
        // U+4E00, an ideograph, in a block inert in every form.
        all = all && RunNormalizesTo("\xE4\xB8\x80", count, "x", muni_nfc, "x") &&
              RunNormalizesTo("\xE4\xB8\x80", count, "\xE4\xB8\x80\xCC\x81", muni_nfd,
                              "\xE4\xB8\x80\xCC\x81");
        // U+AC00 then U+11A8: the last syllable of the run takes the
        // trailing consonant in the composing forms, and every syllable
        // decomposes in NFD.
        all = all &&
              RunNormalizesTo("\xEA\xB0\x80", count, "\xEA\xB0\x80\xE1\x86\xA8", muni_nfc,
                              "\xEA\xB0\x81") &&
              RunNormalizesTo("\xEA\xB0\x80", count, "\xEA\xB0\x80\xE1\x86\xA8", muni_nfkc,
                              "\xEA\xB0\x81");
        // U+304C decomposes in NFD among hiragana, whose block holds such
        // letters and so takes the table.
        all = all && RunNormalizesTo("\xE3\x81\x82", count, "\xE3\x81\x8C", muni_nfd,
                                     "\xE3\x81\x8B\xE3\x82\x99");
        // A Cyrillic run: U+0438 and U+0306 compose into U+0439 in NFC,
        // and U+0439 decomposes in NFD.
        all = all && RunNormalizesTo("\xD0\xB0", count, "\xD0\xB8\xCC\x86", muni_nfc, "\xD0\xB9") &&
              RunNormalizesTo("\xD0\xB0", count, "\xD0\xB9", muni_nfd, "\xD0\xB8\xCC\x86");
        // An overlong sequence and a surrogate end a run of ideographs and
        // are replaced, one U+FFFD per byte, with a letter after them so
        // that neither is the last member of a run. So does an ideograph
        // cut by the end, or by a letter where its last byte belongs.
        all = all &&
              RunNormalizesTo("\xE4\xB8\x80", count, "\xE0\x80\x80x", muni_nfc,
                              "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBDx") &&
              RunNormalizesTo("\xE4\xB8\x80", count, "\xED\xA0\x80x", muni_nfkc,
                              "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBDx") &&
              RunNormalizesTo("\xE4\xB8\x80", count, "\xE4\xB8", muni_nfc, "\xEF\xBF\xBD") &&
              RunNormalizesTo("\xE4\xB8\x80", count, "\xE4\xB8xy", muni_nfc, "\xEF\xBF\xBDxy");
        if (!all)
        {
            printf("multibyte runs: %zu members before the last\n", count);
        }
    }
    CHECK(all, "runs of two- and three-byte code points end where they should");
}

// Every two-byte code point, inside a run between two letters, in every
// form: the run reads its quick check from a flat array, and in every
// build that keeps assertions an assertion holds each value read to the
// QuickCheck table, which TestQuickCheckEverywhere holds to the UCD. The
// result must be the code point normalized alone between the letters.
static void TestTwoByteRuns(void)
{
    static const muniNormalForm forms[] = {muni_nfc, muni_nfd, muni_nfkc, muni_nfkd};
    bool all = true;
    for (uint32_t c = 0x80; c < 0x800 && all; c++)
    {
        char text[4] = {'a', (char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F)), 'a'};
        for (size_t i = 0; i < sizeof(forms) / sizeof(forms[0]) && all; i++)
        {
            char alone[64];
            size_t aloneLength = 0;
            char run[64];
            size_t runLength = 0;
            all = muniNormalize(text + 1, 2, forms[i], muni_convertStrict, alone, sizeof(alone),
                                &aloneLength)
                          .status == muni_success &&
                  muniNormalize(text, 4, forms[i], muni_convertStrict, run, sizeof(run), &runLength)
                          .status == muni_success;
            // A starter composes with neither letter here, so the run is
            // the letters around it normalized alone; a mark may compose
            // with the letter before it.
            if (all && muniGetCombiningClass(c) == 0)
            {
                all = runLength == aloneLength + 2 && run[0] == 'a' && run[runLength - 1] == 'a' &&
                      memcmp(run + 1, alone, aloneLength) == 0;
            }
            if (!all)
            {
                printf("U+%04X form %d between letters\n", (unsigned)c, (int)forms[i]);
            }
        }
    }
    CHECK(all, "every two-byte code point in a run between letters");
}

// A mark is never copied as part of a run: between two letters after a
// mark of class 240 (U+0345), every mark of a lower class still moves
// before it, so b, U+0345, the mark and c normalize as b, the mark,
// U+0345 and c do, in every form.
static void TestMarksAmongCopies(void)
{
    int failures = 0;
    for (uint32_t mark = 0; mark < 0x110000; mark++)
    {
        uint8_t markClass = muniGetCombiningClass(mark);
        if (markClass == 0 || markClass >= 240)
        {
            continue;
        }
        char encoded[4];
        size_t size = 0;
        (void)muniEncodeUtf8(mark, encoded, sizeof(encoded), &size);
        char before[16] = "b\xCD\x85";
        char after[16] = "b";
        memcpy(before + 3, encoded, size);
        before[3 + size] = 'c';
        memcpy(after + 1, encoded, size);
        memcpy(after + 1 + size,
               "\xCD\x85"
               "c",
               3);
        for (muniNormalForm form = 0; form < 4; form++)
        {
            char first[64];
            char second[64];
            size_t firstLength = 0;
            size_t secondLength = 0;
            bool same = muniNormalize(before, 4 + size, form, muni_convertStrict, first,
                                      sizeof(first), &firstLength)
                                .status == muni_success &&
                        muniNormalize(after, 4 + size, form, muni_convertStrict, second,
                                      sizeof(second), &secondLength)
                                .status == muni_success &&
                        firstLength == secondLength && memcmp(first, second, firstLength) == 0;
            if (!same && failures++ < 5)
            {
                printf("U+%04X form %d: the orders differ\n", (unsigned)mark, (int)form);
            }
        }
    }
    CHECK(failures == 0, "every mark is ordered, never copied");
}

#ifdef MUNI_UCD_DATA
// The quick check property of each form, from DerivedNormalizationProps.txt:
// Yes unless listed.
static uint8_t s_quickCheck[4][0x110000];

static bool LoadQuickChecks(void)
{
    FILE* file = fopen(MUNI_UCD_DATA "/DerivedNormalizationProps.txt", "r");
    if (file == nullptr)
    {
        return false;
    }
    static const struct
    {
        const char* name;
        muniNormalForm form;
    } properties[] = {{"; NFC_QC; ", muni_nfc},
                      {"; NFD_QC; ", muni_nfd},
                      {"; NFKC_QC; ", muni_nfkc},
                      {"; NFKD_QC; ", muni_nfkd}};
    static char line[1024];
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        for (size_t p = 0; p < 4; p++)
        {
            const char* at = strstr(line, properties[p].name);
            if (line[0] == '#' || at == nullptr)
            {
                continue;
            }
            char value = at[strlen(properties[p].name)];
            char* end = nullptr;
            uint32_t first = (uint32_t)strtoul(line, &end, 16);
            uint32_t last = end[0] == '.' ? (uint32_t)strtoul(end + 2, &end, 16) : first;
            for (uint32_t codePoint = first; codePoint <= last; codePoint++)
            {
                s_quickCheck[properties[p].form][codePoint] =
                    value == 'N' ? muni_quickCheckNo : muni_quickCheckMaybe;
            }
        }
    }
    fclose(file);
    return true;
}

// Each code point alone gets its quick check property in every form.
static void TestQuickCheckEverywhere(void)
{
    CHECK(LoadQuickChecks(), "DerivedNormalizationProps.txt opens");
    int failures = 0;
    for (uint32_t codePoint = 0; codePoint < 0x110000; codePoint++)
    {
        char text[4];
        size_t size = 0;
        if (muniEncodeUtf8(codePoint, text, sizeof(text), &size) != muni_success)
        {
            continue;
        }
        for (muniNormalForm form = 0; form < 4; form++)
        {
            muniQuickCheck answer = muni_quickCheckYes;
            muniTextResult result = muniCheckNormalization(text, size, form, &answer);
            if (result.status != muni_success || answer != s_quickCheck[form][codePoint])
            {
                if (failures++ < 5)
                {
                    printf("U+%04X form %d: %d, not %d\n", (unsigned)codePoint, (int)form,
                           (int)answer, (int)s_quickCheck[form][codePoint]);
                }
            }
        }
    }
    CHECK(failures == 0, "the quick check of every code point");
}

// The pairs of every code point against UnicodeData.txt and
// DerivedNormalizationProps.txt, read here without the generator: each
// canonical decomposition of one or two code points is what
// muniDecomposePair gives, a pair composes back unless the code point
// has Full_Composition_Exclusion, and a code point without one does not
// decompose. Hangul syllables split as Unicode's arithmetic says.
static void TestPairsAgainstTheUcd(void)
{
    static uint8_t excluded[0x110000];
    static uint8_t decomposes[0x110000];
    memset(excluded, 0, sizeof(excluded));
    memset(decomposes, 0, sizeof(decomposes));
    bool read =
        UcdFillBinary("DerivedNormalizationProps.txt", "Full_Composition_Exclusion", excluded);
    FILE* file = UcdOpen("UnicodeData.txt");
    CHECK(read && file != nullptr, "UnicodeData.txt and DerivedNormalizationProps.txt read");
    if (file == nullptr)
    {
        return;
    }
    static char buffer[4096];
    UcdLine line;
    int failures = 0;
    while (UcdNext(file, buffer, sizeof(buffer), &line))
    {
        const char* mapping = line.fields[4];
        if (mapping[0] == '\0' || mapping[0] == '<')
        {
            continue;
        }
        char* end = nullptr;
        uint32_t want[2] = {(uint32_t)strtoul(mapping, &end, 16), 0};
        size_t wantCount = 1;
        if (*end != '\0')
        {
            want[1] = (uint32_t)strtoul(end, nullptr, 16);
            wantCount = 2;
        }
        decomposes[line.first] = 1;
        uint32_t first = 0;
        uint32_t second = 0;
        size_t count = 0;
        bool same = muniDecomposePair(line.first, &first, &second, &count) == muni_success &&
                    count == wantCount && first == want[0] && second == want[1];
        uint32_t composite = wantCount == 2 && excluded[line.first] == 0 ? line.first : 0;
        same = same && (wantCount == 1 || muniComposePair(want[0], want[1]) == composite);
        if (!same && failures++ < 5)
        {
            printf("the pair of U+%04X differs\n", (unsigned)line.first);
        }
    }
    fclose(file);
    for (uint32_t c = 0; c < 0x110000; c++)
    {
        uint32_t want[2] = {0, 0};
        size_t wantCount = 0;
        if (c >= 0xAC00 && c <= 0xD7A3)
        {
            uint32_t index = c - 0xAC00;
            want[0] = index % 28 != 0 ? c - index % 28 : 0x1100 + index / 588;
            want[1] = index % 28 != 0 ? 0x11A7 + index % 28 : 0x1161 + index % 588 / 28;
            wantCount = 2;
        }
        uint32_t first = 1;
        uint32_t second = 1;
        size_t count = 9;
        bool same =
            decomposes[c] != 0 || (muniDecomposePair(c, &first, &second, &count) == muni_success &&
                                   count == wantCount && first == want[0] && second == want[1] &&
                                   (wantCount == 0 || muniComposePair(want[0], want[1]) == c));
        if (!same && failures++ < 5)
        {
            printf("the pair of U+%04X differs\n", (unsigned)c);
        }
    }
    CHECK(failures == 0, "the pairs of every code point match the UCD");
}

#endif

// A kind is an int32_t, so a caller can pass a negative one; every call
// that takes a kind refuses -1 and INT32_MIN as it refuses a kind past the
// last, and leaves its outputs as they were.
static const int32_t s_negative[] = {-1, INT32_MIN};

static void TestNegativeKinds(void)
{
    bool refused = true;
    for (size_t i = 0; i < sizeof(s_negative) / sizeof(s_negative[0]); i++)
    {
        char output[4] = {7, 7, 7, 7};
        size_t needed = 99;
        muniQuickCheck answer = muni_quickCheckMaybe;
        uint32_t parts[1] = {7};
        refused =
            refused &&
            muniGetDecomposition(0x00E9, s_negative[i], parts, 1, &needed) == muni_errorInvalid &&
            parts[0] == 7 &&
            muniNormalize("a", 1, s_negative[i], muni_convertStrict, output, 4, &needed).status ==
                muni_errorInvalid &&
            muniNormalize("a", 1, muni_nfc, s_negative[i], output, 4, &needed).status ==
                muni_errorInvalid &&
            muniCheckNormalization("a", 1, s_negative[i], &answer).status == muni_errorInvalid &&
            needed == 99 && output[0] == 7 && answer == muni_quickCheckMaybe;
    }
    CHECK(refused, "a negative form or mode refused");
}

static void TestDecomposition(void)
{
    uint32_t parts[MUNI_MAX_DECOMPOSITION];
    size_t count = 0;
    CHECK(muniGetDecomposition(0x01D5, muni_nfd, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                  muni_success &&
              count == 3 && parts[0] == 'U' && parts[1] == 0x0308 && parts[2] == 0x0304,
          "U with diaeresis and macron, through U+00DC");
    CHECK(muniGetDecomposition(0xAC01, muni_nfd, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                  muni_success &&
              count == 3 && parts[0] == 0x1100 && parts[1] == 0x1161 && parts[2] == 0x11A8,
          "a Hangul LVT syllable gives its three jamo");
    CHECK(muniGetDecomposition(0xFB01, muni_nfd, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                  muni_success &&
              count == 1 && parts[0] == 0xFB01,
          "the fi ligature has no canonical decomposition");
    CHECK(muniGetDecomposition(0xFB01, muni_nfkd, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                  muni_success &&
              count == 2 && parts[0] == 'f' && parts[1] == 'i',
          "but a compatibility one");
    CHECK(muniGetDecomposition(0xFDFA, muni_nfkd, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                  muni_success &&
              count == MUNI_MAX_DECOMPOSITION,
          "U+FDFA fills MUNI_MAX_DECOMPOSITION");
    parts[1] = 7;
    CHECK(muniGetDecomposition(0x00E9, muni_nfd, parts, 1, &count) == muni_errorCapacity &&
              count == 2 && parts[0] == 'e' && parts[1] == 7,
          "too small: the one that fits, the count it needs");
    CHECK(muniGetDecomposition(0x00E9, muni_nfd, nullptr, 0, &count) == muni_errorCapacity &&
              count == 2,
          "measured with no output");
    count = 9;
    parts[0] = 7;
    CHECK(muniGetDecomposition(0x00E9, muni_nfc, parts, 1, &count) == muni_errorInvalid &&
              muniGetDecomposition(0x00E9, muni_nfkc, parts, 1, &count) == muni_errorInvalid &&
              muniGetDecomposition(0x00E9, 4, parts, 1, &count) == muni_errorInvalid &&
              muniGetDecomposition(0x00E9, muni_nfd, nullptr, 1, &count) == muni_errorInvalid &&
              count == 9 && parts[0] == 7,
          "a composed or unknown form, or no output with a capacity, writes nothing");
    CHECK(muniGetDecomposition(0x00E9, muni_nfd, parts, 1, nullptr) == muni_errorInvalid &&
              parts[0] == 7,
          "no count");
    for (int i = 0; i < 2; i++)
    {
        uint32_t past = i == 0 ? 0x110000 : UINT32_MAX;
        CHECK(muniGetDecomposition(past, muni_nfkd, parts, 1, &count) == muni_success &&
                  count == 1 && parts[0] == past,
              "past U+10FFFF gives itself");
    }
}

// The decomposition of every code point is what normalizing it alone to
// NFD or NFKD gives, and MUNI_MAX_DECOMPOSITION is the longest.
static void TestDecompositionEverywhere(void)
{
    int failures = 0;
    size_t longest = 0;
    for (uint32_t c = 0; c <= 0x10FFFF; c++)
    {
        if (c >= 0xD800 && c < 0xE000)
        {
            continue;
        }
        char input[4];
        size_t inputLength = 0;
        (void)muniEncodeUtf8(c, input, sizeof(input), &inputLength);
        for (int k = 0; k < 2; k++)
        {
            muniNormalForm form = k == 0 ? muni_nfd : muni_nfkd;
            uint32_t parts[MUNI_MAX_DECOMPOSITION];
            size_t count = 0;
            bool same = muniGetDecomposition(c, form, parts, MUNI_MAX_DECOMPOSITION, &count) ==
                        muni_success;
            char expected[MUNI_MAX_DECOMPOSITION * 4];
            size_t expectedLength = 0;
            same = same && muniNormalize(input, inputLength, form, muni_convertStrict, expected,
                                         sizeof(expected), &expectedLength)
                                   .status == muni_success;
            char given[MUNI_MAX_DECOMPOSITION * 4];
            size_t givenLength = 0;
            for (size_t i = 0; same && i < count; i++)
            {
                size_t size = 0;
                same = muniEncodeUtf8(parts[i], given + givenLength, 4, &size) == muni_success;
                givenLength += size;
            }
            same =
                same && givenLength == expectedLength && memcmp(given, expected, givenLength) == 0;
            if (!same && failures++ < 5)
            {
                printf("the decomposition of U+%04X, form %d, differs\n", (unsigned)c, (int)form);
            }
            longest = count > longest ? count : longest;
        }
    }
    CHECK(failures == 0 && longest == MUNI_MAX_DECOMPOSITION,
          "every decomposition is the code point's NFD or NFKD, the longest the bound");
}

int main(void)
{
    TestCheckArguments();
    TestConformance();
    TestLimitsAndErrors();
    TestEdges();
    TestCopiedRuns();
    TestAsciiRuns();
    TestMultibyteRuns();
    TestTwoByteRuns();
    TestMarksAmongCopies();
    TestOverlap();
    TestNegativeKinds();
    TestDecomposition();
    TestDecompositionEverywhere();
#ifdef MUNI_UCD_DATA
    TestQuickCheckEverywhere();
    TestPairsAgainstTheUcd();
#endif
    return s_failures == 0 ? 0 : 1;
}
