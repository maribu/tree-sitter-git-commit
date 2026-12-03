# AGENTS.md

Tree-sitter grammar for git commit messages (grammar name: `git_commit`, file
type `COMMIT_EDITMSG`, scope `source.git_commit`, license 0BSD). The design
goal, as stated in the README, is to stay *tiny*: avoid feature-heavy approaches
that bloat `src/parser.c`; structure-oriented parsing (not parsing against
git's localized boilerplate phrases), and keep the WASM build working (it powers
`tree-sitter playground`).

## Hand-written vs generated files

This is the most important thing to know: almost everything except the
grammar logic is **generated**. `.gitattributes` marks the generated files as
`linguist-generated`.

### Hand-written (edit these)
- `grammar.js`: the grammar definition
- `src/scanner.c`: external scanner
- `src/unit_tests_scanner.c`: standalone C unit tests for the scanner
- `queries/*.scm`: highlight and injection queries
- `test/corpus/*.txt`: corpus tests
- `test/highlight/COMMIT_EDITMSG`: highlight query assertions
- `justfile`: frontend to run commands quickly
- `README.md`: description of the project
- `AGENTS.md`: context for LLMs

### Generated (never hand-edit; regenerate with `tree-sitter generate`)

Everything else. Check `.gitattributes` if unsure, generated files are marked
as `linguist-generated`.

## Commands

- `just` / `just test`: full test suite: `test-scanner` then `test-grammar`
- `just test-scanner`: Compiles and runs`src/unit_tests_scanner.c`. Runs
  `just generate` as dependency.
- `just test-grammar`: Runs `tree-sitter test` on the corpus and the highlight
  assertions. Runs `just generate` as dependency.
- `just test-update`: Runs `tree-sitter test -u`. Updates the expected
  S-expression trees in `test/corpus/*.txt`. Review of the diff needed.
- `just generate`: Runs `tree-sitter generate`.
- `just playground`: Builds grammar as WASM and opens the interactive playground
  in the browser.
- `just build-so`: Builds `git-commit.so` into the repo root

Build artifacts (`git-commit.so`, `unit_tests_scanner`) end up in the repo root;
they are gitignored.

## Testing approach

Three independent layers:

1. **Scanner unit tests** (`src/unit_tests_scanner.c`)
  - `#include`s `scanner.c` directly and drives it through a `MockLexer`
    implementing the `TSLexer` interface with plain C-string input.
  - Tests are `check(TOKEN_TYPE, input_string, should_match, expected_token_length)`
    where the length is the byte offset of `mark_end` from the input start
    (`0` = token must not match; `TRAILER_START` is a zero-width token so match
    length is `0`).
  - Both positive *and* negative cases live here. When changing scanner
    behavior, add the rejection cases too.
2. **Corpus tests** (`test/corpus/*.txt`)
  - one file per structural concern (`title`, `body`, `comments`, `trailers`,
    `scissors`, `squash`).
  - Format per case: `====` header line, test input, `----` separator line,
    expected tree as S-expression.
  - Update expectations with `just test-update`, never by hand.
3. **Highlight tests** (`test/highlight/COMMIT_EDITMSG`)
  - Tree-sitter's built-in highlight assertions: a `^` or `<-` comment on the
    line below a source line asserts the scope at that column.
  - Covers the capture names in `queries/highlights.scm`, including all
    localized status labels mapped to `diff.plus`, `diff.minus`, `diff.delta`
    and `diff.delta.moved`.


## Conventions

- Use SPDX license identifiers
- Use `clang-format` on C code
- No external dependencies in the scanner/hand-written C
- Commit messages follow conventional commits (`feat:`, `fix:`, `chore:`)
- Split out updates of generated code (`tree-sitter generate`) in its own
  `chore: tree-sitter generate` commit, so that actual changes can trivially be
  reviewed without the clutter
