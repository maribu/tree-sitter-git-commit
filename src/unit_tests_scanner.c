/* SPDX-License-Identifier: 0BSD */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "tree_sitter/parser.h"

/* The scanner is tested by including it */
#include "scanner.c"

/**
 * Mock `TSLexer` scanning over a fixed input string.
 */
typedef struct {
    TSLexer base;       ///< Lexer interface running over `input`.
    const char *input;  ///< Scanned input, terminated by a NUL byte.
    size_t pos;         ///< Offset of the lookahead within `input`.
    size_t marked_end;  ///< Offset of the latest token end mark in `input`.
    size_t token_start; ///< Offset of the current token start in `input`.
    size_t column;      ///< The current column
} MockLexer;

/**
 * Advance to the next input character.
 *
 * @param[in,out]   l       Lexer to advance.
 * @param[in]       skip    `true` to dismiss codepoint as whitespace ahead of
 *                          the actual token
 */
static void mock_advance(TSLexer *l, bool skip)
{
    MockLexer *m = (MockLexer *)l;

    if (m->input[m->pos] != '\0') {
        if (m->input[m->pos] == '\n') {
            m->column = 0;
        }
        else {
            m->column++;
        }
        m->pos++;
        if (skip) {
            m->token_start = m->pos;
        }
    }
    l->lookahead = (unsigned char)m->input[m->pos];
}

/**
 * Record the current position as the token end.
 *
 * @param[in,out]   l   Lexer to record the token end of.
 */
static void mock_mark_end(TSLexer *l)
{
    MockLexer *m = (MockLexer *)l;
    m->marked_end = m->pos;
}

/**
 * Check if the input is exhausted.
 *
 * @param[in]   l       Lexer to inspect.
 * @retval      true    at the NUL terminator of `input`
 * @retval      false   otherwise
 */
static bool mock_eof(const TSLexer *l)
{
    const MockLexer *m = (const MockLexer *)l;
    return m->input[m->pos] == '\0';
}

/**
 * Provide the column, i.e. the count of codepoints behind the last line
 * break.
 *
 * The real lexer counts likewise, restarting the count after a line break;
 * the mock derives it from `input` on demand.
 *
 * @param[in]   l   Lexer to report the column of.
 * @return          The current column
 */
static uint32_t mock_column(TSLexer *l)
{
    const MockLexer *m = (const MockLexer *)l;
    return m->column;
}

/**
 * Check for included ranges, which the mock does not provide.
 *
 * @param[in]   l       Ignored.
 * @retval      false   always
 */
static bool mock_is_at_included_range_start(const TSLexer *l)
{
    (void)l;
    return false;
}

/**
 * Point a mock lexer at an input string.
 *
 * @param[out]  m       Mock lexer to initialize.
 * @param[in]   input   NUL terminated string to scan.
 */
static void mock_init(MockLexer *m, const char *input)
{
    memset(m, 0, sizeof(*m));
    m->input = input;
    m->base.lookahead = (unsigned char)input[0];
    m->base.advance = mock_advance;
    m->base.mark_end = mock_mark_end;
    m->base.eof = mock_eof;
    m->base.get_column = mock_column;
    m->base.is_at_included_range_start = mock_is_at_included_range_start;
}

static int failures; ///< Number of failed checks.

/**
 * Run the scanner once and compare the result with the expectation.
 *
 * Mismatches increment `failures` and print a message.
 *
 * @param[in]   type            Token type to scan for, the only valid one
 *                              during the run.
 * @param[in]   lineno          Line number of the check
 * @param[in]   input           NUL terminated string to scan.
 * @param[in]   expect          Whether the scanner must produce `type`.
 * @param[in]   expected_len    Expected length of the consumed token.
 * @param[in]   expected_start  Expected offset of the token start; differs
 *                              from zero only if the scanner skips characters
 *                              ahead of the token.
 */
static void check(unsigned lineno, enum TokenType type, const char *input,
                  bool expect, size_t expected_len, size_t expected_start)
{
    bool valid[TOKEN_COUNT] = { false };
    MockLexer m;

    valid[type] = true;
    mock_init(&m, input);
    bool got = scan(&m.base, valid);
    bool ok = got == expect && (!expect || (m.base.result_symbol == type &&
                                            m.marked_end == expected_len &&
                                            m.token_start == expected_start));
    if (!ok) {
        failures++;
        printf(__FILE__
               ":%u:  token %d on \"%s\": got %d (start %zu, end %zu), "
               "expected %d (start %zu, end %zu)\n",
               lineno, type, input, got, m.token_start, m.marked_end, expect,
               expected_start, expected_len);
    }
}
/**
 * Wrapper for @ref check that supplies the line number
 *
 * @see check
 */
#define CHECK(type, input, expect, expected_len, expected_start) \
    check(__LINE__, type, input, expect, expected_len, expected_start)

/**
 * Run all checks for the external scanner.
 *
 * @retval  EXIT_SUCCESS    all checks passed
 * @retval  EXIT_FAILURE    at least one check failed
 */
int main(void)
{
    /* Conventional type: token ends after the type word */
    CHECK(CONVENTIONAL_TYPE, "feat: x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat!: x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a, b/c): x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a)!: x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat:  x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat:\tx", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat/fix: x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "Feat: x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat2: x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat:x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat:", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat: ", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat:  ", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "fix(scope):", true, 3, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a)!:", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(): ", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(): x", true, 4, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a: x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a(b)): x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat(a)\n: x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat!(a): x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "feat : x", false, 0, 0);
    CHECK(CONVENTIONAL_TYPE, "fixup! x", false, 0, 0);

    /* Change kind: token ends before the colon */
    CHECK(CHANGE_KIND, "modified:   a.c\n", true, 8, 0);
    CHECK(CHANGE_KIND, "new file: a.c\n", true, 8, 0);
    CHECK(CHANGE_KIND, "C:\\a b\n", false, 0, 0);
    CHECK(CHANGE_KIND, "a/b.c\n", false, 0, 0);
    CHECK(CHANGE_KIND, ": a\n", false, 0, 0);

    /* Trailer start is zero width */
    CHECK(TRAILER_START, "Fixes: #1\n", true, 0, 0);
    CHECK(TRAILER_START, "Fixes: #1", true, 0, 0);
    CHECK(TRAILER_START, "A-b: x\nC: y\n  more\n", true, 0, 0);
    CHECK(TRAILER_START, "A-b: x\n\n\n# comment\n", true, 0, 0);
    CHECK(TRAILER_START, "A-b: x\n# comment\n", true, 0, 0);
    CHECK(TRAILER_START, "BREAKING CHANGE: x\n", false, 0, 0);
    CHECK(TRAILER_START, "BREAKING-CHANGE: x\n", true, 0, 0);
    CHECK(TRAILER_START, "BREAKING WRONG: x\n", false, 0, 0);
    CHECK(TRAILER_START, "Fixes: #1\n\nbody\n", false, 0, 0);
    CHECK(TRAILER_START, "Fixes: #1\n\nB: y\n", false, 0, 0);
    CHECK(TRAILER_START, "Fixes: #1\nprose\n", false, 0, 0);
    CHECK(TRAILER_START, "Fixes:\n", false, 0, 0);
    CHECK(TRAILER_START, "Fixes:x\n", false, 0, 0);
    CHECK(TRAILER_START, "prose: x\nprose\n", false, 0, 0);
    CHECK(TRAILER_START, "  Fixes: #1\n", false, 0, 0);
    CHECK(TRAILER_START, "# Fixes: #1\n", false, 0, 0);
    CHECK(TRAILER_START, "foo bar: x\n", false, 0, 0);

    if (failures) {
        printf("%d failures\n", failures);
        return EXIT_FAILURE;
    }
    printf("all scanner tests passed\n");
    return EXIT_SUCCESS;
}
