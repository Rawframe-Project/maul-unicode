// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// libFuzzer target for the text functions on long text, which the other
// targets, fed at most 256 bytes, never reach; fuzz_bidi_long does the
// same for bidi. The input is a pattern the target repeats into a text
// of 2 KiB to 128 KiB: the first byte picks the function, the second the
// length and the function's variant (an operation and language, a form
// or a direction). A run must finish within libFuzzer's -timeout, so work
// that grows faster than the text is a finding. Each function is also
// checked for what holds on any text: segment breaks and script runs fed
// one byte at a time are those of the whole text, rising to its end; an
// output buffer of the size the first call needs takes the same size;
// normalized text passes its quick check. The normalization, case and
// security functions run when the library has those components.

#include "maul-unicode/encoding.h"
#include "maul-unicode/script.h"
#include "maul-unicode/segment.h"
#ifdef MUNI_FUZZ_NORMALIZATION
#include "maul-unicode/normalize.h"
#endif
#ifdef MUNI_FUZZ_CASE
#include "maul-unicode/case.h"
#endif
#ifdef MUNI_FUZZ_SECURITY
#include "maul-unicode/security.h"
#endif

#include <stdlib.h>
#include <string.h>

static void Require(bool condition)
{
    if (!condition)
    {
        abort();
    }
}

static void* Allocate(size_t size)
{
    void* memory = malloc(size > 0 ? size : 1);
    Require(memory != nullptr);
    return memory;
}

typedef muniResult (*InitFunction)(muniSegmentIterator*, const char*, size_t, bool);

// The breaks of text, whole or fed one byte at a time, into breaks, which
// holds length + 1; returns their count.
static size_t FindBreaks(InitFunction init, const char* text, size_t length, bool byByte,
                         size_t* breaks)
{
    muniSegmentIterator iterator;
    size_t fed = byByte ? 1 : length;
    Require(init(&iterator, text, fed, fed < length) == muni_success);
    size_t count = 0;
    for (;;)
    {
        size_t offset = 0;
        muniResult status = muniSegmentIterator_NextBreak(&iterator, &offset);
        if (status == muni_success)
        {
            Require(count < length + 1 && offset <= fed &&
                    (count == 0 ? offset > 0 : offset > breaks[count - 1]));
            breaks[count++] = offset;
        }
        else if (status == muni_needMoreText)
        {
            Require(fed < length);
            Require(muniSegmentIterator_Feed(&iterator, text + fed, 1, fed + 1 < length) ==
                    muni_success);
            fed++;
        }
        else
        {
            Require(status == muni_done);
            return count;
        }
    }
}

static void CheckSegments(InitFunction init, const char* text, size_t length)
{
    size_t* whole = Allocate((length + 1) * sizeof(size_t));
    size_t* fed = Allocate((length + 1) * sizeof(size_t));
    size_t count = FindBreaks(init, text, length, false, whole);
    Require(count > 0 && whole[count - 1] == length);
    Require(FindBreaks(init, text, length, true, fed) == count);
    Require(memcmp(whole, fed, count * sizeof(size_t)) == 0);
    free(whole);
    free(fed);
}

// The script runs of text, whole or fed one byte at a time; returns their
// count.
static size_t FindRuns(const char* text, size_t length, bool byByte, muniScriptRun* runs)
{
    muniScriptIterator iterator;
    size_t fed = byByte ? 1 : length;
    Require(muniInitScriptIterator(&iterator, text, fed, fed < length) == muni_success);
    size_t count = 0;
    for (;;)
    {
        muniScriptRun run;
        muniResult status = muniScriptIterator_NextRun(&iterator, &run);
        if (status == muni_success)
        {
            Require(count < length && run.end <= fed &&
                    (count == 0 ? run.end > 0 : run.end > runs[count - 1].end));
            runs[count++] = run;
        }
        else if (status == muni_needMoreText)
        {
            Require(fed < length);
            Require(muniScriptIterator_Feed(&iterator, text + fed, 1, fed + 1 < length) ==
                    muni_success);
            fed++;
        }
        else
        {
            Require(status == muni_done);
            return count;
        }
    }
}

static void CheckScripts(const char* text, size_t length)
{
    muniScriptRun* whole = Allocate(length * sizeof(muniScriptRun));
    muniScriptRun* fed = Allocate(length * sizeof(muniScriptRun));
    size_t count = FindRuns(text, length, false, whole);
    Require(count > 0 && whole[count - 1].end == length);
    Require(FindRuns(text, length, true, fed) == count);
    for (size_t i = 0; i < count; i++)
    {
        Require(whole[i].end == fed[i].end && whole[i].script == fed[i].script);
    }
    free(whole);
    free(fed);
}

// A function that writes text for text, as the convert functions do.
typedef muniTextResult (*Produce)(const char* text, size_t length, unsigned variant, char* out,
                                  size_t capacity, size_t* neededOut);

// Runs produce once for its size and once into a buffer of exactly that
// size, which must take it. Returns the output, or nullptr when the text
// goes past a limit.
static char* CheckOutput(Produce produce, const char* text, size_t length, unsigned variant,
                         size_t* lengthOut)
{
    size_t needed = 0;
    muniTextResult sized = produce(text, length, variant, nullptr, 0, &needed);
    if (sized.status == muni_errorLimit)
    {
        return nullptr;
    }
    Require(sized.status == (needed > 0 ? muni_errorCapacity : muni_success));
    char* out = Allocate(needed);
    size_t again = 0;
    muniTextResult written = produce(text, length, variant, out, needed, &again);
    Require(written.status == muni_success && again == needed);
    *lengthOut = needed;
    return out;
}

static void CheckEncoding(const char* text, size_t length)
{
    // Sized first, then into buffers of exactly that size, and back.
    size_t units = 0;
    (void)muniConvertUtf8ToUtf16(text, length, muni_convertReplace, nullptr, 0, &units);
    uint16_t* utf16 = Allocate(units * sizeof(uint16_t));
    size_t written = 0;
    Require(
        muniConvertUtf8ToUtf16(text, length, muni_convertReplace, utf16, units, &written).status ==
            muni_success &&
        written == units);
    size_t bytes = 0;
    (void)muniConvertUtf16ToUtf8(utf16, units, muni_convertStrict, nullptr, 0, &bytes);
    char* back = Allocate(bytes);
    Require(
        muniConvertUtf16ToUtf8(utf16, units, muni_convertStrict, back, bytes, &written).status ==
            muni_success &&
        written == bytes);
    if (muniValidateUtf8(text, length).status == muni_success)
    {
        Require(bytes == length && memcmp(back, text, length) == 0);
    }
    free(utf16);
    free(back);
}

#ifdef MUNI_FUZZ_CASE
static muniTextResult Case(const char* text, size_t length, unsigned variant, char* out,
                           size_t capacity, size_t* neededOut)
{
    muniCaseOperation operation = (muniCaseOperation)(variant % 4);
    muniCaseLanguage language = (muniCaseLanguage)(variant / 4 % 5);
    return muniConvertCase(text, length, operation, language, muni_convertReplace, out, capacity,
                           neededOut);
}
#endif

#ifdef MUNI_FUZZ_NORMALIZATION
static muniTextResult Normalize(const char* text, size_t length, unsigned variant, char* out,
                                size_t capacity, size_t* neededOut)
{
    return muniNormalize(text, length, (muniNormalForm)(variant % 4), muni_convertReplace, out,
                         capacity, neededOut);
}

static void CheckNormalization(const char* text, size_t length, unsigned variant)
{
    size_t normalizedLength = 0;
    char* normalized = CheckOutput(Normalize, text, length, variant, &normalizedLength);
    if (normalized == nullptr)
    {
        return;
    }
    muniQuickCheck answer = muni_quickCheckNo;
    Require(
        muniCheckNormalization(normalized, normalizedLength, (muniNormalForm)(variant % 4), &answer)
                .status == muni_success &&
        answer != muni_quickCheckNo);
    free(normalized);
}
#endif

#if defined(MUNI_FUZZ_NORMALIZATION) && defined(MUNI_FUZZ_CASE)
static muniTextResult Casefold(const char* text, size_t length, unsigned variant, char* out,
                               size_t capacity, size_t* neededOut)
{
    (void)variant;
    return muniGetNfkcCasefold(text, length, muni_convertReplace, out, capacity, neededOut);
}
#endif

#ifdef MUNI_FUZZ_SECURITY
static uint8_t* s_workspace;
static size_t s_workspaceSize;

static muniTextResult Skeleton(const char* text, size_t length, unsigned variant, char* out,
                               size_t capacity, size_t* neededOut)
{
    return muniGetSkeleton(text, length, (muniBidiDirection)(variant % 3), s_workspace,
                           s_workspaceSize, out, capacity, neededOut);
}

static void CheckSecurity(const char* text, size_t length, unsigned variant)
{
    if (muniValidateUtf8(text, length).status != muni_success)
    {
        return;
    }
    s_workspaceSize = 2 * length;
    s_workspace = Allocate(s_workspaceSize);
    size_t skeletonLength = 0;
    free(CheckOutput(Skeleton, text, length, variant, &skeletonLength));
    free(s_workspace);
    muniRestrictionLevel level = 0;
    Require(muniGetRestrictionLevel(text, length, &level).status == muni_success);
    Require(level >= muni_restrictionAsciiOnly && level <= muni_restrictionUnrestricted);
    muniScript scripts[MUNI_MAX_RESOLVED_SCRIPTS];
    size_t count = 0;
    Require(
        muniGetResolvedScripts(text, length, scripts, MUNI_MAX_RESOLVED_SCRIPTS, &count).status ==
        muni_success);
    bool mixed = false;
    Require(muniCheckMixedNumbers(text, length, &mixed).status == muni_success);
}
#endif

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 3)
    {
        return 0;
    }
    size_t length = (size_t)2048 << data[1] % 7;
    unsigned variant = data[1] / 7u;
    const uint8_t* pattern = data + 2;
    size_t patternLength = size - 2;
    // Exactly the text's length, so AddressSanitizer sees an overread.
    char* text = Allocate(length);
    for (size_t i = 0; i < length; i++)
    {
        text[i] = (char)pattern[i % patternLength];
    }
    size_t outputLength = 0;
    switch (data[0] % 10)
    {
    case 0:
        CheckSegments(muniInitGraphemeIterator, text, length);
        break;
    case 1:
        CheckSegments(muniInitWordIterator, text, length);
        break;
    case 2:
        CheckSegments(muniInitSentenceIterator, text, length);
        break;
    case 3:
        CheckSegments(muniInitLineIterator, text, length);
        break;
    case 4:
        CheckScripts(text, length);
        break;
    case 5:
        CheckEncoding(text, length);
        break;
#ifdef MUNI_FUZZ_CASE
    case 6:
        free(CheckOutput(Case, text, length, variant, &outputLength));
        break;
#endif
#ifdef MUNI_FUZZ_NORMALIZATION
    case 7:
        CheckNormalization(text, length, variant);
        break;
#endif
#if defined(MUNI_FUZZ_NORMALIZATION) && defined(MUNI_FUZZ_CASE)
    case 8:
        free(CheckOutput(Casefold, text, length, variant, &outputLength));
        break;
#endif
#ifdef MUNI_FUZZ_SECURITY
    case 9:
        CheckSecurity(text, length, variant);
        break;
#endif
    default:
        break;
    }
    free(text);
    return 0;
}
