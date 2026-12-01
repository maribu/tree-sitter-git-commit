/* SPDX-License-Identifier: 0BSD */

#include <stdbool.h>

#include "tree_sitter/parser.h"

/**
 * Enumeration of the external token types supported by this scanner
 */
enum TokenType {
    CONVENTIONAL_TYPE, ///< Type word of a conventional commit, e.g. `feat`.
    TRAILER_START,     ///< Zero-width marker for the start of a trailer block.
    CHANGE_KIND,       ///< Status label of a change, e.g. `modified`.
    TOKEN_COUNT,       ///< Number of external token types.
};

/**
 * Advance the lexer to the next character.
 *
 * @param[in,out]   lexer   Lexer to advance.
 */
static inline void advance(TSLexer *lexer)
{
    lexer->advance(lexer, false);
}

/**
 * Check if the lexer reached the end of input.
 *
 * @param[in]   lexer   Lexer to inspect.
 * @retval      true    at EOF
 * @retval      false   otherwise
 *
 * @details This is faster than lexer->eof(lexer), as it avoids an indirect
 *          function in the common case.
 */
static inline bool is_eof(TSLexer *lexer)
{
    return (lexer->lookahead == 0) && lexer->eof(lexer);
}

/**
 * Check if the lexer reached the end of the line or of the input.
 *
 * @param[in]   lexer   Lexer to inspect.
 * @retval      true    line break or at EOF
 * @retval      false   otherwise
 */
static inline bool at_eol(TSLexer *lexer)
{
    return is_eof(lexer) || lexer->lookahead == '\n' ||
           lexer->lookahead == '\r';
}

/**
 * Check if a character is horizontal whitespace.
 *
 * @param[in]   c       Character to check.
 * @retval      true    space or tab
 * @retval      false   otherwise
 */
static inline bool is_ws(int32_t c)
{
    return c == ' ' || c == '\t';
}

/**
 * Check if a character is a lowercase ASCII letter.
 *
 * @param[in]   c       Character to check.
 * @retval      true    `[a-z]`
 * @retval      false   otherwise
 */
static inline bool is_lower(int32_t c)
{
    return c >= 'a' && c <= 'z';
}

/**
 * Check if a character is an ASCII letter or digit.
 *
 * @param[in]   c       Character to check.
 * @retval      true    `[A-Za-z0-9]`
 * @retval      false   otherwise
 */
static inline bool is_alphanumeric(int32_t c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9');
}

/**
 * Consume a trailer key, i.e. an alphanumeric word with internal hyphens.
 *
 * @param[in,out]   lexer   Lexer to consume from.
 * @retval          true    a key was consumed
 * @retval          false   the next character cannot start a key
 */
static bool consume_trailer_key(TSLexer *lexer)
{
    if (!is_alphanumeric(lexer->lookahead)) {
        return false;
    }
    while (is_alphanumeric(lexer->lookahead) || lexer->lookahead == '-') {
        advance(lexer);
    }
    return true;
}

/**
 * Consume `\r?\n`.
 *
 * @param[in,out]   lexer   Lexer to consume from.
 * @retval          true    a line break was consumed
 * @retval          false   otherwise
 *
 * @post   If `true` is returned an `\r?\n` has been consumed
 * @post   If `false` is returned, `\r?` has been consumed, but no `\n` was there
 */
static bool consume_newline(TSLexer *lexer)
{
    if (lexer->lookahead == '\r') {
        advance(lexer);
    }
    if (lexer->lookahead == '\n') {
        advance(lexer);
        return true;
    }
    return false;
}

/**
 * Consume the remainder of the line, including the line break.
 *
 * @param[in,out]   lexer   Lexer to consume from.
 */
static void consume_rest_of_line(TSLexer *lexer)
{
    while (!at_eol(lexer)) {
        advance(lexer);
    }
    consume_newline(lexer);
}

/**
 * Consumes a conventional commit type (e.g. the `feat` in `feat(scope)!: foo`)
 * while looking ahead to validate that the format indeed matches a conventional
 * commit structure.
 *
 * @param[in,out]   lexer   Lexer to scan; token end marked after the type word.
 * @retval          true    a complete conventional commit prefix was matched
 * @retval          false   otherwise
 */
static bool scan_conventional_type(TSLexer *lexer)
{
    if (!is_lower(lexer->lookahead)) {
        return false;
    }
    while (is_lower(lexer->lookahead)) {
        advance(lexer);
    }
    lexer->mark_end(lexer);
    lexer->result_symbol = CONVENTIONAL_TYPE;

    if (lexer->lookahead == '(') {
        advance(lexer);
        while (lexer->lookahead != ')') {
            if (at_eol(lexer)) {
                return false;
            }
            advance(lexer);
        }
        advance(lexer);
    }

    if (lexer->lookahead == '!') {
        advance(lexer);
    }

    if (lexer->lookahead != ':') {
        return false;
    }
    advance(lexer);

    if (at_eol(lexer)) {
        return true;
    }

    if (!is_ws(lexer->lookahead)) {
        return false;
    }

    do {
        advance(lexer);
    } while (is_ws(lexer->lookahead));

    return true;
}

/**
 * Scan `[^:\n]+` followed by `:` and a space. The token ends before the colon.
 *
 * @param[in,out]   lexer   Lexer to scan.
 * @retval          true    a change kind was matched
 * @retval          false   otherwise
 */
static bool scan_change_kind(TSLexer *lexer)
{
    size_t len = 0;
    while (!at_eol(lexer) && lexer->lookahead != ':') {
        advance(lexer);
        len++;
    }
    if (len == 0 || lexer->lookahead != ':') {
        return false;
    }
    lexer->mark_end(lexer);
    advance(lexer);
    lexer->result_symbol = CHANGE_KIND;
    return is_ws(lexer->lookahead);
}

/**
 * Kind of one line read by read_line().
 */
typedef enum {
    LINE_BLANK,        ///< Whitespace only or empty line.
    LINE_CONTINUATION, ///< Indented line, continuation of a trailer value.
    LINE_TRAILER,      ///< Line with `key: value` trailer syntax.
    LINE_COMMENT,      ///< Comment line starting with `#`.
    LINE_OTHER,        ///< Prose or anything else.
} line_kind_t;

/**
 * Consume a line's trailer syntax `key: value` to help classify the line.
 *
 * Consumes the key, the colon and the whitespace behind it during the
 * classification lookahead, which is discarded afterwards: the zero-width
 * TRAILER_START token ends at the position of the first mark_end() call, and
 * the grammar parses the trailer line itself.
 *
 * @param[in,out]   lexer   Lexer to scan.
 * @retval          true    a trailer key with non-empty value was found
 * @retval          false   otherwise
 */
static bool scan_trailer_syntax(TSLexer *lexer)
{
    if (!consume_trailer_key(lexer)) {
        return false;
    }
    if (lexer->lookahead != ':') {
        return false;
    }
    advance(lexer);
    if (!is_ws(lexer->lookahead)) {
        return false;
    }
    while (is_ws(lexer->lookahead)) {
        advance(lexer);
    }
    return !at_eol(lexer);
}

/**
 * Read one line and classify it.
 *
 * The lexer is left at the next line or at EOF.
 *
 * @param[in,out]   lexer               Lexer positioned at the start of a line.
 * @retval          LINE_BLANK          whitespace only or empty line
 * @retval          LINE_CONTINUATION   indented line with further content
 * @retval          LINE_TRAILER        `key: value` trailer syntax
 * @retval          LINE_COMMENT        comment line
 * @retval          LINE_OTHER          prose or anything else
 */
static line_kind_t read_line(TSLexer *lexer)
{
    line_kind_t kind;

    if (is_ws(lexer->lookahead)) {
        kind = LINE_BLANK;
        while (!at_eol(lexer)) {
            if (!is_ws(lexer->lookahead)) {
                kind = LINE_CONTINUATION;
            }
            advance(lexer);
        }
        consume_newline(lexer);
        return kind;
    }
    if (at_eol(lexer)) {
        kind = LINE_BLANK;
    }
    else if (lexer->lookahead == '#') {
        kind = LINE_COMMENT;
    }
    else {
        kind = scan_trailer_syntax(lexer) ? LINE_TRAILER : LINE_OTHER;
    }
    consume_rest_of_line(lexer);
    return kind;
}

/**
 * Check if the paragraph starting at the current line consists only of
 * trailers and is the last one before comments / the end of the input.
 *
 * @param[in,out]   lexer   Lexer to scan; produces the zero-width token.
 * @retval          true    a trailer block starts at the current position
 * @retval          false   otherwise
 */
static bool scan_trailer_start(TSLexer *lexer)
{
    lexer->mark_end(lexer);
    lexer->result_symbol = TRAILER_START;

    if (read_line(lexer) != LINE_TRAILER) {
        return false;
    }

    bool saw_blank = false;
    while (!is_eof(lexer)) {
        switch (read_line(lexer)) {
        case LINE_BLANK:
            saw_blank = true;
            break;
        case LINE_TRAILER:
        case LINE_CONTINUATION:
            /* Once a blank line ended the block, only comments may follow. */
            if (saw_blank) {
                return false;
            }
            break;
        case LINE_COMMENT:
            return true;
        case LINE_OTHER:
            return false;
        }
    }
    return true;
}

/**
 * Scan the token the parser expects next.
 *
 * @param[in,out]   lexer           Lexer to scan.
 * @param[in]       valid_symbols   Tokens the parser accepts at the current
 *                                  position.
 * @retval          true            one of them was matched
 * @retval          false           otherwise
 */
static bool scan(TSLexer *lexer, const bool *valid_symbols)
{
    if (valid_symbols[CONVENTIONAL_TYPE]) {
        return scan_conventional_type(lexer);
    }
    if (valid_symbols[TRAILER_START]) {
        return scan_trailer_start(lexer);
    }
    if (valid_symbols[CHANGE_KIND]) {
        return scan_change_kind(lexer);
    }
    return false;
}

/**
 * Create the external scanner state.
 *
 * @retval  NULL    nothing needs persisting
 */
void *tree_sitter_git_commit_external_scanner_create(void)
{
    return NULL;
}

/**
 * Destroy the external scanner state.
 *
 * @param[in]   payload State to destroy, ignored.
 */
void tree_sitter_git_commit_external_scanner_destroy(void *payload)
{
    (void)payload;
}

/**
 * Serialize the external scanner state.
 *
 * @param[in]   payload State to serialize, ignored.
 * @param[out]  buffer  Buffer to store the state in, unused.
 * @retval      0       Always. (Nothing needs persisting)
 */
unsigned tree_sitter_git_commit_external_scanner_serialize(void *payload,
                                                           char *buffer)
{
    (void)payload;
    (void)buffer;
    return 0;
}

/**
 * Restore the external scanner state.
 *
 * @param[out]  payload State to restore, ignored.
 * @param[in]   buffer  Serialized state, ignored.
 * @param[in]   length  Length of `buffer`, ignored.
 */
void tree_sitter_git_commit_external_scanner_deserialize(void *payload,
                                                         const char *buffer,
                                                         unsigned length)
{
    (void)payload;
    (void)buffer;
    (void)length;
}

/**
 * Scan the token the parser expects next.
 *
 * @param[in,out]   payload         Scanner state, ignored.
 * @param[in,out]   lexer           Lexer to scan.
 * @param[in]       valid_symbols   Tokens the parser accepts at the current
 *                                  position.
 * @retval          true            one of them was matched
 * @retval          false           otherwise
 */
bool tree_sitter_git_commit_external_scanner_scan(void *payload, TSLexer *lexer,
                                                  const bool *valid_symbols)
{
    (void)payload;
    return scan(lexer, valid_symbols);
}
