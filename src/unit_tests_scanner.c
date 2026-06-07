#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "tree_sitter/parser.h"

/* HACK: We just include the scanner code */
#include "scanner.c"

/**
 * @name    Mockup TSLexer Implementation
 * @{
 */
/**
 * @brief   Special value to mark an invalid symbol
 */
static const TSSymbol SYMBOL_INVALID = (TSSymbol)-1;
/**
 * @brief   Mockup TSLexer type
 */
typedef struct {
    TSLexer base;       ///< Inherit from TSLexer
    const char *input;  ///< Mock input
    size_t pos;         ///< Position within input
    size_t column;      ///< Current column
    ssize_t marked_end; ///< Marked end of token
    char marks[64];     ///< 'x' for consumed, ' ' for skipped
} MockTSLexer;

static void _mock_advance(TSLexer *_lexer, bool skip)
{
    MockTSLexer *lexer = (MockTSLexer *)_lexer;

    if (lexer->input[lexer->pos] == '\0') {
        return;
    }

    if (lexer->input[lexer->pos] == '\n') {
        lexer->column = 0;
    }
    else {
        lexer->column++;
    }

    lexer->marks[lexer->pos] = skip ? ' ' : 'x';

    lexer->pos++;
    _lexer->lookahead = lexer->input[lexer->pos];
}

static uint32_t _mock_get_column(TSLexer *_lexer)
{
    MockTSLexer *lexer = (MockTSLexer *)_lexer;
    return lexer->column;
}

static bool _mock_eof(const TSLexer *_lexer)
{
    MockTSLexer *lexer = (MockTSLexer *)_lexer;
    return lexer->input[lexer->pos] == '\0';
}

static void _mock_mark_end(TSLexer *_lexer)
{
    MockTSLexer *lexer = (MockTSLexer *)_lexer;
    lexer->marked_end = lexer->pos;
}

/**
 * @brief   Initialize the given TSLexer
 * @param[out]  lexer           The tree-sitter lexer to initialize
 * @param[in]   input           The test text
 * @param[in]   initial_column  The column to start at
 * @pre         @p _lexer actually is a MockTSLexer
 */
static void test_lexer_init(MockTSLexer *lexer, const char *input,
                            size_t initial_column)
{
    *lexer = (MockTSLexer){
        .base = {
            .advance = _mock_advance,
            .get_column = _mock_get_column,
            .eof = _mock_eof,
            .mark_end = _mock_mark_end,
            .lookahead = input[initial_column],
            .result_symbol = SYMBOL_INVALID,
        },
        .input = input,
        .column = initial_column,
        .pos = initial_column,
        .marked_end = -1,
    };

    for (size_t i = 0; i < initial_column; i++) {
        lexer->marks[i] = ' ';
    }
}
/** @} */

/**
 * @name    Impromptu test "framework"
 * @{
 */
/**
 * @brief   Backbone of the @ref TEST_ASSERT macro
 *
 * @param[in]   line        Line number of the failed test
 * @param[in]   expr        The failed expression
 */
static bool _assert_fail(unsigned line, const char *expr)
{
    printf("FAIL: %s:%u: %s\n", __FILE__, line, expr);
    return false;
}

/**
 * @brief   Backbone of the @ref TEST_ASSERT_EQ macro
 *
 * @param[in]   line        Line number of the failed test
 * @param[in]   x        The failed expression
 */
static bool _assert_eq(unsigned line, const char *x_str, int64_t x,
                       const char *y_str, int64_t y)
{
    if (x == y)
        return true;

    printf("FAIL: %s:%u: %s != %s (%" PRId64 " != %" PRId64 ")\n", __FILE__,
           line, x_str, y_str, x, y);
    return false;
}

/**
 * @brief   Backbone of the @ref QUOTE macro
 * @param[in]   x           Expression to quote
 */
#define _QUOTE(x) #x
/**
 * @brief   Quote the given expression
 * @param[in]   x           Expression to quote
 */
#define QUOTE(x)  _QUOTE(x)
/**
 * @brief   If @p x evaluates to `false`, print a failure and return `false`
 * @param[in]   x           Expression that should be true
 */
#define TEST_ASSERT(x) \
    if (!(x))          \
    return _assert_fail(__LINE__, QUOTE(x))
#define TEST_ASSERT_EQ(x, y)                                                   \
    if (!_assert_eq(__LINE__, QUOTE(x), (int64_t)(x), QUOTE(y), (int64_t)(y))) \
    return false

/**
 * @brief   Run the given test suite
 * @param[in]   x           Test function to run
 *
 * @warning     There needs to be a variable `total` and `passed` in the current
 *              scope that are updated by this macro
 */
#define RUN_TEST(x)                                       \
    do {                                                  \
        printf("Run test %02u: %s\n", ++total, QUOTE(x)); \
        if (!x(state)) {                                  \
            failed++;                                     \
        }                                                 \
    } while (0)
/** @} */

/**
 * @name    The actual test cases
 * @{
 */

/**
 * @brief   Parameters describing a test to run with @ref _test_help
 */
struct test_params {
    const char *input;     ///< text to scan
    size_t token_end;      ///< expected end of the token (bytes after `input`)
    enum TokenType symbol; ///< expected symbol
    const char *marks;     ///< positions to be accepted by the scanner
    size_t column;         ///< initial column position
    bool valid_symbols[3]; ///< symbols valid at input state
};

/**
 * @brief   Perform a scan with the given state and input and compare the
 *          result with the expectation
 * @param[in,out]   state       The internal state as allocated by the scanner
 * @param[in]       params      The test parameters
 */
static bool _test_helper(void *state, const struct test_params *params)
{
    MockTSLexer _lexer;
    TSLexer *lexer = &_lexer.base;

    test_lexer_init(&_lexer, params->input, params->column);
    size_t actual_end = 0;

    bool actual_result = tree_sitter_git_commit_external_scanner_scan(
        state, lexer, params->valid_symbols);
    TEST_ASSERT_EQ(params->symbol != SYMBOL_INVALID, actual_result);
    if (params->symbol == SYMBOL_INVALID) {
        return true;
    }

    actual_end = (_lexer.marked_end != -1) ? (size_t)_lexer.marked_end :
                                             _lexer.pos;

    TEST_ASSERT_EQ(params->token_end, actual_end);
    TEST_ASSERT_EQ(params->symbol, lexer->result_symbol);

    if (params->marks) {
        bool marks_match =
            (0 == memcmp(_lexer.marks, params->marks, params->token_end));
        if (!marks_match) {
            printf("Input         : ");
            for (const char *i = params->input; *i != '\0'; i++) {
                switch (*i) {
                case '\n':
                    printf("␤");
                    break;
                case '\r':
                    printf("␍");
                    break;
                case '\t':
                    printf("␉");
                    break;
                default:
                    printf("%c", *i);
                }
            }
            puts("");
            printf("Marks expected: %s\n", params->marks);
            printf("Marks got     : %s\n", _lexer.marks);
            TEST_ASSERT(marks_match);
        }
    }

    return true;
}

static bool test_conv_commit_no_scope_not_breaking(void *state)
{
    const struct test_params params = {
        .input = "docs: add API doc for foo module",
        .marks = "xxxx",
        .token_end = strlen("feat"),
        .symbol = CONV_COMMIT_TYPE,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_conv_commit_no_scope_breaking(void *state)
{
    const struct test_params params = {
        .input = "feat!: something",
        .marks = "xxxx",
        .token_end = strlen("feat"),
        .symbol = CONV_COMMIT_TYPE,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_conv_commit_with_scope_not_breaking(void *state)
{
    const struct test_params params = {
        .input = "feat(foobar): something",
        .marks = "xxxx",
        .token_end = strlen("feat"),
        .symbol = CONV_COMMIT_TYPE,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_conv_commit_with_scope_breaking(void *state)
{
    const struct test_params params = {
        .input = "feat(foobar)!: something",
        .marks = "xxxx",
        .token_end = strlen("feat"),
        .symbol = CONV_COMMIT_TYPE,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_invalid_scope_breaking(void *state)
{
    const struct test_params params = {
        .input = "feat(foobar!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_invalid_scope_non_breaking(void *state)
{
    const struct test_params params = {
        .input = "feat(foobar: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_type_invalid_upper_case(void *state)
{
    const struct test_params params = {
        .input = "Feat(foobar)!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_type_invalid_space(void *state)
{
    const struct test_params params = {
        .input = "feat docs(foobar)!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_type_invalid_char_comma(void *state)
{
    const struct test_params params = {
        .input = "feat,docs(foobar)!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_conv_commit_type_invalid_char_slash(void *state)
{
    const struct test_params params = {
        .input = "some/path: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_prefix_fixup(void *state)
{
    const struct test_params params = {
        .input = "fixup! feat!: something",
        .marks = "xxxxxx",
        .token_end = strlen("fixup!"),
        .symbol = PREFIX,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_prefix_squash(void *state)
{
    const struct test_params params = {
        .input = "squash! feat!: something",
        .marks = "xxxxxxx",
        .token_end = strlen("squash!"),
        .symbol = PREFIX,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_prefix_fixup(void *state)
{
    const struct test_params params = {
        .input = "fixup!feat!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_prefix_squash(void *state)
{
    const struct test_params params = {
        .input = "squash feat!: something",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = true,
            [PREFIX] = true,
            [TRAILER_KEY] = false,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_single_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_single_newline_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\n",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_single_newline_comment(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\n# blah",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_single_newline_newline_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\n\n",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_single_newline_newline_comment(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\n\n#blah",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_multiple_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nReviewed-by: otto",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_multiple_newline_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nReviewed-by: otto\n",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_multiple_newline_comment(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nReviewed-by: otto\n# blah",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_multiple_newline_newline_eof(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nReviewed-by: otto\n\n",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_trailer_multiple_newline_newline_comment(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nReviewed-by: otto\n\n#blah",
        .marks = "xxxxxxxxxxxx",
        .token_end = strlen("Signed-of-by"),
        .symbol = TRAILER_KEY,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}

static bool test_no_trailer(void *state)
{
    const struct test_params params = {
        .input = "Signed-of-by: maribu\nnot-a-trailer",
        .symbol = SYMBOL_INVALID,
        .valid_symbols = {
            [CONV_COMMIT_TYPE] = false,
            [PREFIX] = false,
            [TRAILER_KEY] = true,
        },
    };

    return _test_helper(state, &params);
}
/** @} */

int main(void)
{
    unsigned failed = 0;
    unsigned total = 0;
    void *state = tree_sitter_git_commit_external_scanner_create();

    RUN_TEST(test_conv_commit_no_scope_not_breaking);
    RUN_TEST(test_conv_commit_no_scope_breaking);
    RUN_TEST(test_conv_commit_with_scope_not_breaking);
    RUN_TEST(test_conv_commit_with_scope_breaking);
    RUN_TEST(test_no_conv_commit_invalid_scope_breaking);
    RUN_TEST(test_no_conv_commit_invalid_scope_non_breaking);
    RUN_TEST(test_no_conv_commit_type_invalid_upper_case);
    RUN_TEST(test_no_conv_commit_type_invalid_space);
    RUN_TEST(test_no_conv_commit_type_invalid_char_comma);
    RUN_TEST(test_no_conv_commit_type_invalid_char_slash);

    RUN_TEST(test_prefix_fixup);
    RUN_TEST(test_prefix_squash);
    RUN_TEST(test_no_prefix_fixup);
    RUN_TEST(test_no_prefix_squash);

    RUN_TEST(test_trailer_single_eof);
    RUN_TEST(test_trailer_single_newline_eof);
    RUN_TEST(test_trailer_single_newline_comment);
    RUN_TEST(test_trailer_single_newline_newline_eof);
    RUN_TEST(test_trailer_single_newline_newline_comment);
    RUN_TEST(test_trailer_multiple_eof);
    RUN_TEST(test_trailer_multiple_newline_eof);
    RUN_TEST(test_trailer_multiple_newline_comment);
    RUN_TEST(test_trailer_multiple_newline_newline_eof);
    RUN_TEST(test_trailer_multiple_newline_newline_comment);
    RUN_TEST(test_no_trailer);

    tree_sitter_git_commit_external_scanner_destroy(state);

    if (!failed) {
        printf("\nSUCCESS: All %u tests passed\n", total);
        return EXIT_SUCCESS;
    }

    printf("\nFAILURE: %u out of %u failed\n", failed, total);

    return EXIT_FAILURE;
}
