// SPDX-License-Identifier: MIT AND Unicode-3.0
// Copyright (c) 2026 Sirac Ozmen
// Copyright (c) 2016 and later: Unicode, Inc. and others (ICU)
// Copyright (c) 2001-2015 International Business Machines Corporation and
// others. All Rights Reserved. (ICU)
//
// The case data: simple mappings from UnicodeData.txt, simple foldings
// (statuses C and S) and full foldings (F) from CaseFolding.txt, the
// unconditional full mappings of SpecialCasing.txt, and Cased and
// Case_Ignorable from DerivedCoreProperties.txt. Soft_Dotted, which the
// Lithuanian rules ask about, is a short list of ranges of its own.
//
// Each code point gets a record: the indexes of its upper, lower, title
// and fold distances among the distinct distances, and flags. The table
// stores the record's index. Code points with a full mapping that
// differs from the simple one ("special") list their four full mappings
// in a sorted table. The conditional mappings (Final_Sigma and the
// Turkic and Lithuanian rules) are left to the library's code.
//
// Theirs (ICU4C, ucasemap_imp.h and ustrcase.cpp): the layout of a Greek
// letter's entry, the GREEK_ flags, and which marks count as an accent.
// Ours: working the entries out from the Unicode data, and the rest of the
// file. Their license is in LICENSES/Unicode-3.0.txt.

#include "munigen.h"

#define MAX_RECORDS    255
#define MAX_DELTAS     255
#define MAX_SPECIALS   256
#define MAX_SEQUENCE   3
#define MAX_POOL       2048
#define FLAG_CASED     1
#define FLAG_IGNORABLE 2
#define FLAG_SPECIAL   4
// Shifted left by a kind: the mapping of that kind changes the code point,
// a full mapping or a nonzero distance.
#define FLAG_CHANGES 8

enum
{
    Upper = 0,
    Lower = 1,
    Title = 2,
    Fold = 3,
};

typedef struct Special
{
    uint32_t codePoint;
    uint8_t lengths[4];
    uint32_t sequences[4][MAX_SEQUENCE];
} Special;

typedef struct CaseData
{
    uint32_t* simple[4]; // per code point, the simple mapping
    uint8_t* flags;
    int32_t deltas[MAX_DELTAS];
    int deltaCount;
    uint8_t records[MAX_RECORDS][5]; // upper, lower, title, fold, flags
    int recordCount;
    Special specials[MAX_SPECIALS];
    int specialCount;
} CaseData;

static void LoadSimple(CaseData* data)
{
    FILE* file = OpenUcd("UnicodeData.txt");
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        char* fields[15];
        if (SplitFields(line, fields, 15) < 15)
        {
            continue;
        }
        uint32_t codePoint = ParseCodePoint(fields[0], "UnicodeData.txt");
        if (fields[12][0] != '\0')
        {
            data->simple[Upper][codePoint] = ParseCodePoint(fields[12], "UnicodeData.txt");
        }
        if (fields[13][0] != '\0')
        {
            data->simple[Lower][codePoint] = ParseCodePoint(fields[13], "UnicodeData.txt");
        }
        // An empty titlecase field means the uppercase mapping.
        data->simple[Title][codePoint] = fields[14][0] != '\0'
                                             ? ParseCodePoint(fields[14], "UnicodeData.txt")
                                             : data->simple[Upper][codePoint];
    }
    fclose(file);
}

static Special* FindSpecial(CaseData* data, uint32_t codePoint)
{
    for (int i = 0; i < data->specialCount; i++)
    {
        if (data->specials[i].codePoint == codePoint)
        {
            return &data->specials[i];
        }
    }
    if (data->specialCount == MAX_SPECIALS)
    {
        Fail("more than %d special case mappings", MAX_SPECIALS);
    }
    Special* special = &data->specials[data->specialCount++];
    memset(special, 0, sizeof(*special));
    special->codePoint = codePoint;
    return special;
}

static void ParseSequence(char* text, Special* special, int kind, const char* context)
{
    special->lengths[kind] = 0;
    for (char* item = strtok(text, " "); item != nullptr; item = strtok(nullptr, " "))
    {
        if (special->lengths[kind] == MAX_SEQUENCE)
        {
            Fail("%s: a mapping longer than %d", context, MAX_SEQUENCE);
        }
        special->sequences[kind][special->lengths[kind]++] = ParseCodePoint(item, context);
    }
    special->lengths[kind] |= 0x80; // given by the file
}

static void LoadFolding(CaseData* data)
{
    FILE* file = OpenUcd("CaseFolding.txt");
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        char* fields[4];
        if (line[0] == '#' || SplitFields(line, fields, 4) < 3)
        {
            continue;
        }
        uint32_t codePoint = ParseCodePoint(fields[0], "CaseFolding.txt");
        if (strcmp(fields[1], "C") == 0 || strcmp(fields[1], "S") == 0)
        {
            data->simple[Fold][codePoint] = ParseCodePoint(fields[2], "CaseFolding.txt");
        }
        else if (strcmp(fields[1], "F") == 0)
        {
            ParseSequence(fields[2], FindSpecial(data, codePoint), Fold, "CaseFolding.txt");
        }
    }
    fclose(file);
}

// The unconditional lines of SpecialCasing.txt: code; lower; title; upper.
static void LoadSpecialCasing(CaseData* data)
{
    FILE* file = OpenUcd("SpecialCasing.txt");
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        char* fields[6];
        int count = SplitFields(line, fields, 6);
        if (line[0] == '#' || count < 4 || fields[0][0] == '\0' ||
            (count > 4 && fields[4][0] != '\0'))
        {
            continue;
        }
        Special* special = FindSpecial(data, ParseCodePoint(fields[0], "SpecialCasing.txt"));
        ParseSequence(fields[1], special, Lower, "SpecialCasing.txt");
        ParseSequence(fields[2], special, Title, "SpecialCasing.txt");
        ParseSequence(fields[3], special, Upper, "SpecialCasing.txt");
    }
    fclose(file);
}

static int DeltaIndex(CaseData* data, int32_t delta)
{
    for (int i = 0; i < data->deltaCount; i++)
    {
        if (data->deltas[i] == delta)
        {
            return i;
        }
    }
    if (data->deltaCount == MAX_DELTAS)
    {
        Fail("more than %d distinct case distances", MAX_DELTAS);
    }
    data->deltas[data->deltaCount] = delta;
    return data->deltaCount++;
}

static int RecordIndex(CaseData* data, const uint8_t* record)
{
    for (int i = 0; i < data->recordCount; i++)
    {
        if (memcmp(data->records[i], record, 5) == 0)
        {
            return i;
        }
    }
    if (data->recordCount == MAX_RECORDS)
    {
        Fail("more than %d distinct case records", MAX_RECORDS);
    }
    memcpy(data->records[data->recordCount], record, 5);
    return data->recordCount++;
}

static int CompareSpecials(const void* a, const void* b)
{
    uint32_t x = ((const Special*)a)->codePoint;
    uint32_t y = ((const Special*)b)->codePoint;
    return x < y ? -1 : x > y ? 1 : 0;
}

// Fills the full mappings a special code point's files left out with its
// simple ones.
static void CompleteSpecials(CaseData* data)
{
    qsort(data->specials, (size_t)data->specialCount, sizeof(Special), CompareSpecials);
    for (int i = 0; i < data->specialCount; i++)
    {
        Special* special = &data->specials[i];
        for (int kind = 0; kind < 4; kind++)
        {
            if ((special->lengths[kind] & 0x80) != 0)
            {
                special->lengths[kind] &= 0x7F;
                continue;
            }
            special->lengths[kind] = 1;
            special->sequences[kind][0] = data->simple[kind][special->codePoint];
        }
    }
}

// Appends a code point to the pool in UTF-16.
static void AddUnits(uint16_t* pool, int* count, uint32_t codePoint)
{
    if (*count + 2 > MAX_POOL)
    {
        Fail("the special case pool is full");
    }
    if (codePoint >= 0x10000)
    {
        pool[(*count)++] = (uint16_t)(0xD800 + ((codePoint - 0x10000) >> 10));
        pool[(*count)++] = (uint16_t)(0xDC00 + ((codePoint - 0x10000) & 0x3FF));
    }
    else
    {
        pool[(*count)++] = (uint16_t)codePoint;
    }
}

// One bit per block of 64 code points in U+0800 to U+FFFF, the three-byte
// sequences of UTF-8, set when every code point of the block has record 0:
// no mapping changes it and it is neither cased nor case-ignorable. The
// blocks of surrogates stay clear, and so do those below U+0800, which a
// three-byte sequence only reaches overlong.
static void CaselessBlocks(const uint8_t* values, uint8_t bits[128])
{
    memset(bits, 0, 128);
    for (uint32_t block = 0x800u >> 6; block < 0x10000u >> 6; block++)
    {
        uint32_t first = block << 6;
        bool caseless = first < 0xD800u || first > 0xDFFFu;
        for (uint32_t c = first; caseless && c < first + 64; c++)
        {
            caseless = values[c] == 0;
        }
        bits[block >> 3] |= caseless ? (uint8_t)(1u << (block & 7u)) : 0;
    }
}

static void WriteCaseData(const CaseData* data, const uint8_t* values)
{
    FILE* file = CreateOutput("case_data.c");
    WriteHead(file, "");
    fprintf(file, "// Case records, distances and full mappings: see src/tables.h. Generated\n");
    fprintf(file, "// by tools/munigen from UnicodeData.txt, CaseFolding.txt,\n");
    fprintf(file, "// SpecialCasing.txt and DerivedCoreProperties.txt in tools/ucd/\n");
    fprintf(file, "// (Unicode 18.0.0); do not edit.\n// clang-format off\n\n");
    fprintf(file, "#include \"../tables.h\"\n\n");
    fprintf(file, "const int32_t muniCaseDeltas[%d] = {", data->deltaCount);
    for (int i = 0; i < data->deltaCount; i++)
    {
        fprintf(file, "%s%d,", i % 10 == 0 ? "\n    " : " ", data->deltas[i]);
    }
    fprintf(file, "\n};\n\nconst uint8_t muniCaseRecords[%d][5] = {", data->recordCount);
    for (int i = 0; i < data->recordCount; i++)
    {
        const uint8_t* record = data->records[i];
        fprintf(file, "%s{%u, %u, %u, %u, %u},", i % 4 == 0 ? "\n    " : " ", record[0], record[1],
                record[2], record[3], record[4]);
    }
    static uint16_t pool[MAX_POOL];
    int poolCount = 0;
    fprintf(file, "\n};\n\nconst uint32_t muniCaseSpecials[%d] = {", data->specialCount);
    for (int i = 0; i < data->specialCount; i++)
    {
        const Special* special = &data->specials[i];
        uint32_t lengths = 0;
        for (int kind = 0; kind < 4; kind++)
        {
            lengths |= (uint32_t)special->lengths[kind] << (2 * kind);
        }
        fprintf(file, "%s0x%08Xu,", i % 6 == 0 ? "\n    " : " ", special->codePoint << 8 | lengths);
    }
    fprintf(file, "\n};\n\nconst uint16_t muniCaseSpecialOffsets[%d] = {", data->specialCount);
    for (int i = 0; i < data->specialCount; i++)
    {
        fprintf(file, "%s%d,", i % 12 == 0 ? "\n    " : " ", poolCount);
        const Special* special = &data->specials[i];
        for (int kind = 0; kind < 4; kind++)
        {
            for (int k = 0; k < special->lengths[kind]; k++)
            {
                AddUnits(pool, &poolCount, special->sequences[kind][k]);
            }
        }
    }
    fprintf(file, "\n};\n\nconst uint16_t muniCaseSpecialPool[%d] = {", poolCount);
    for (int i = 0; i < poolCount; i++)
    {
        fprintf(file, "%s0x%04X,", i % 8 == 0 ? "\n    " : " ", pool[i]);
    }
    fprintf(file, "\n};\n\nconst uint16_t muniCaseSpecialCount = %d;\n", data->specialCount);
    uint8_t bits[128];
    CaselessBlocks(values, bits);
    fprintf(file, "\nconst uint8_t muniCaseTwoByte[0x780] = {");
    for (uint32_t c = 0x80; c < 0x800; c++)
    {
        fprintf(file, "%s%u,", (c - 0x80) % 16 == 0 ? "\n    " : " ", values[c]);
    }
    fprintf(file, "\n};\n");
    fprintf(file, "\nconst uint8_t muniCaselessBlocks[128] = {");
    for (int i = 0; i < 128; i++)
    {
        fprintf(file, "%s0x%02X,", i % 12 == 0 ? "\n    " : " ", bits[i]);
    }
    fprintf(file, "\n};\n");
    fclose(file);
    printf("%-24s %7d bytes  %d records, %d distances, %d specials\n", "CaseData",
           data->deltaCount * 4 + data->recordCount * 5 + data->specialCount * 6 + poolCount * 2 +
               2 + 128 + 0x780,
           data->recordCount, data->deltaCount, data->specialCount);
}

// Soft_Dotted as sorted ranges, each the first code point in the low 21
// bits and the number of code points after it above them: 36 ranges take
// 146 bytes, where a flag in the case records costs a kilobyte of table.
static void WriteSoftDotted(void)
{
    uint8_t* values = Allocate(CODE_POINTS);
    LoadBinary("PropList.txt", "Soft_Dotted", values);
    uint32_t ranges[64];
    int count = 0;
    for (uint32_t c = 0; c < CODE_POINTS; c++)
    {
        if (values[c] == 0)
        {
            continue;
        }
        if (count > 0 && (ranges[count - 1] & 0x1FFFFF) + (ranges[count - 1] >> 21) + 1 == c &&
            ranges[count - 1] >> 21 < 0x7FF)
        {
            ranges[count - 1] += 1u << 21;
            continue;
        }
        if (count == COUNT_OF(ranges))
        {
            Fail("more than %d Soft_Dotted ranges", COUNT_OF(ranges));
        }
        ranges[count++] = c;
    }
    for (uint32_t c = 0, i = 0; c < CODE_POINTS; c++)
    {
        while ((int)i < count && (ranges[i] & 0x1FFFFF) + (ranges[i] >> 21) < c)
        {
            i += 1;
        }
        bool listed = (int)i < count && (ranges[i] & 0x1FFFFF) <= c;
        if (listed != (values[c] != 0))
        {
            Fail("U+%04X: the Soft_Dotted ranges disagree with PropList.txt", c);
        }
    }
    free(values);
    FILE* file = CreateOutput("soft_dotted.c");
    WriteHead(file, "");
    WriteComment(file, "Soft_Dotted: see src/tables.h. Generated by tools/munigen from "
                       "PropList.txt in tools/ucd/ (Unicode 18.0.0); do not edit.");
    fprintf(file, "// clang-format off\n\n#include \"../tables.h\"\n\n");
    fprintf(file, "const uint32_t muniSoftDotted[%d] = {", count);
    for (int i = 0; i < count; i++)
    {
        fprintf(file, "%s0x%08X,", i % 6 == 0 ? "\n    " : " ", ranges[i]);
    }
    fprintf(file, "\n};\n\nconst uint16_t muniSoftDottedCount = %d;\n", count);
    fclose(file);
    printf("%-24s %7d bytes  %d ranges\n", "SoftDotted", count * 4 + 2, count);
}

// Greek uppercasing (muni_caseGreek) drops accents but keeps a dialytika,
// so it asks of each Greek letter its base's uppercase and which marks
// its canonical decomposition puts on it. A letter of the Greek script
// in U+0370..U+03FF, U+1F00..U+1FFF or U+2126 whose decomposition starts
// with a code point of U+0370..U+03FF gets an entry: that uppercase in
// the low 10 bits and the GREEK_ flags above (src/tables.h names them);
// anything else gets 0. The table holds each letter's index among the
// distinct entries, which take 529 bytes together where the entries
// alone take 802.
#define GREEK_VOWEL         0x1000
#define GREEK_YPOGEGRAMMENI 0x2000
#define GREEK_ACCENT        0x4000
#define GREEK_DIALYTIKA     0x8000
#define GREEK_ENTRIES       401
#define GREEK_VALUES        255
#define GREEK_LIMIT         0x2200

// What UnicodeData.txt and Scripts.txt say of the code points below
// GREEK_LIMIT.
typedef struct GreekSource
{
    uint32_t decompositions[GREEK_LIMIT][2]; // canonical; 0 for none
    bool letters[GREEK_LIMIT];
    uint8_t* greek; // Script=Greek, for every code point
} GreekSource;

static void LoadGreekSource(GreekSource* source)
{
    FILE* file = OpenUcd("UnicodeData.txt");
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), file) != nullptr)
    {
        char* fields[15];
        if (SplitFields(line, fields, 15) < 15)
        {
            continue;
        }
        uint32_t codePoint = ParseCodePoint(fields[0], "UnicodeData.txt");
        if (codePoint >= GREEK_LIMIT)
        {
            continue;
        }
        source->letters[codePoint] = fields[2][0] == 'L';
        if (fields[5][0] == '\0' || fields[5][0] == '<')
        {
            continue;
        }
        int count = 0;
        for (char* item = strtok(fields[5], " "); item != nullptr; item = strtok(nullptr, " "))
        {
            if (count == 2)
            {
                Fail("U+%04X: a canonical decomposition longer than 2", codePoint);
            }
            source->decompositions[codePoint][count++] = ParseCodePoint(item, "UnicodeData.txt");
        }
    }
    fclose(file);
    source->greek = Allocate(CODE_POINTS);
    LoadBinary("Scripts.txt", "Greek", source->greek);
}

static uint32_t GreekCodePoint(int entry)
{
    return entry < 0x90    ? 0x370u + (uint32_t)entry
           : entry < 0x190 ? 0x1F00u + (uint32_t)(entry - 0x90)
                           : 0x2126u;
}

// The flags a mark of a Greek letter's decomposition gives it, or fails
// for a mark Greek uppercasing does not know.
static uint32_t GreekMark(uint32_t mark, uint32_t letter)
{
    switch (mark)
    {
    case 0x0300: // varia
    case 0x0301: // tonos, oxia
    case 0x0342: // perispomeni
        return GREEK_ACCENT;
    case 0x0308: // dialytika
        return GREEK_DIALYTIKA;
    case 0x0345: // ypogegrammeni
        return GREEK_YPOGEGRAMMENI;
    case 0x0304: // macron
    case 0x0306: // vrachy
    case 0x0313: // psili
    case 0x0314: // dasia
        return 0;
    default:
        Fail("U+%04X: an unknown mark U+%04X in its decomposition", letter, mark);
    }
}

// The entry of a code point, or 0 for no Greek letter.
static uint16_t GreekEntry(const CaseData* data, const GreekSource* source, uint32_t letter)
{
    if (!source->letters[letter] || source->greek[letter] == 0)
    {
        return 0;
    }
    uint32_t base = letter;
    uint32_t flags = 0;
    while (base < GREEK_LIMIT && source->decompositions[base][0] != 0)
    {
        if (source->decompositions[base][1] != 0)
        {
            flags |= GreekMark(source->decompositions[base][1], letter);
        }
        base = source->decompositions[base][0];
    }
    if (base < 0x370 || base > 0x3FF)
    {
        return 0;
    }
    uint32_t upper = data->simple[Upper][base];
    if (upper > 0x3FF)
    {
        Fail("U+%04X: an uppercase past U+03FF", letter);
    }
    bool vowel = upper == 0x391 || upper == 0x395 || upper == 0x397 || upper == 0x399 ||
                 upper == 0x39F || upper == 0x3A5 || upper == 0x3A9;
    return (uint16_t)(upper | flags | (vowel ? GREEK_VOWEL : 0));
}

// The index of a value among values, which it joins when new.
static uint8_t GreekValueIndex(uint16_t* values, int* count, uint16_t value)
{
    for (int i = 0; i < *count; i++)
    {
        if (values[i] == value)
        {
            return (uint8_t)i;
        }
    }
    if (*count == GREEK_VALUES)
    {
        Fail("more than %d distinct Greek letter entries", GREEK_VALUES);
    }
    values[*count] = value;
    return (uint8_t)(*count)++;
}

static void WriteGreekLetters(const CaseData* data)
{
    static GreekSource source;
    LoadGreekSource(&source);
    uint8_t indexes[GREEK_ENTRIES];
    uint16_t values[GREEK_VALUES] = {0};
    int valueCount = 1; // value 0 is no letter
    int filled = 0;
    for (int i = 0; i < GREEK_ENTRIES; i++)
    {
        uint16_t entry = GreekEntry(data, &source, GreekCodePoint(i));
        indexes[i] = GreekValueIndex(values, &valueCount, entry);
        filled += entry != 0 ? 1 : 0;
    }
    free(source.greek);
    FILE* file = CreateOutput("greek_letters.c");
    WriteHead(file, "// Copyright (c) 2016 and later: Unicode, Inc. and others (ICU)\n"
                    "// Copyright (c) 2001-2015 International Business Machines Corporation and\n"
                    "// others. All Rights Reserved. (ICU)\n");
    WriteComment(file, "The Greek letters: see src/tables.h. Generated by tools/munigen from "
                       "UnicodeData.txt and Scripts.txt in tools/ucd/ (Unicode 18.0.0); do not "
                       "edit.");
    fprintf(file, "// clang-format off\n\n#include \"../tables.h\"\n\n");
    fprintf(file, "const uint8_t muniGreekLetters[%d] = {", GREEK_ENTRIES);
    for (int i = 0; i < GREEK_ENTRIES; i++)
    {
        fprintf(file, "%s%u,", i % 16 == 0 ? "\n    " : " ", indexes[i]);
    }
    fprintf(file, "\n};\n\nconst uint16_t muniGreekLetterValues[%d] = {", valueCount);
    for (int i = 0; i < valueCount; i++)
    {
        fprintf(file, "%s0x%04X,", i % 8 == 0 ? "\n    " : " ", values[i]);
    }
    fprintf(file, "\n};\n");
    fclose(file);
    printf("%-24s %7d bytes  %d letters, %d entries\n", "GreekLetters",
           GREEK_ENTRIES + valueCount * 2, filled, valueCount);
}

void WriteCase(void)
{
    static CaseData data;
    for (int kind = 0; kind < 4; kind++)
    {
        data.simple[kind] = Allocate(sizeof(uint32_t) * CODE_POINTS);
        for (uint32_t c = 0; c < CODE_POINTS; c++)
        {
            data.simple[kind][c] = c;
        }
    }
    data.flags = Allocate(CODE_POINTS);
    LoadSimple(&data);
    LoadFolding(&data);
    LoadSpecialCasing(&data);
    CompleteSpecials(&data);
    uint8_t* values = Allocate(CODE_POINTS);
    uint8_t* flags = Allocate(CODE_POINTS);
    LoadBinary("DerivedCoreProperties.txt", "Cased", flags);
    for (uint32_t c = 0; c < CODE_POINTS; c++)
    {
        data.flags[c] = flags[c] ? FLAG_CASED : 0;
    }
    LoadBinary("DerivedCoreProperties.txt", "Case_Ignorable", flags);
    for (uint32_t c = 0; c < CODE_POINTS; c++)
    {
        data.flags[c] |= flags[c] ? FLAG_IGNORABLE : 0;
    }
    for (int i = 0; i < data.specialCount; i++)
    {
        data.flags[data.specials[i].codePoint] |= FLAG_SPECIAL;
    }
    uint8_t identity[5] = {0};
    identity[0] = (uint8_t)DeltaIndex(&data, 0);
    RecordIndex(&data, identity); // record 0 maps everything to itself
    for (uint32_t c = 0; c < CODE_POINTS; c++)
    {
        uint8_t record[5];
        for (int kind = 0; kind < 4; kind++)
        {
            record[kind] = (uint8_t)DeltaIndex(&data, (int32_t)data.simple[kind][c] - (int32_t)c);
        }
        record[4] = data.flags[c];
        for (int kind = 0; kind < 4; kind++)
        {
            bool changes = (data.flags[c] & FLAG_SPECIAL) != 0 || data.simple[kind][c] != c;
            record[4] |= changes ? (uint8_t)(FLAG_CHANGES << kind) : 0;
        }
        values[c] = (uint8_t)RecordIndex(&data, record);
    }
    WriteShallowTable(values, 3, "case", "Case", "Case records",
                      "UnicodeData.txt, CaseFolding.txt and DerivedCoreProperties.txt");
    if (data.records[0][4] != 0 || data.deltas[data.records[0][0]] != 0)
    {
        Fail("case record 0 must map every code point to itself, with no flags");
    }
    WriteCaseData(&data, values);
    WriteSoftDotted();
    WriteGreekLetters(&data);
    for (int kind = 0; kind < 4; kind++)
    {
        free(data.simple[kind]);
    }
    free(data.flags);
    free(values);
    free(flags);
}
