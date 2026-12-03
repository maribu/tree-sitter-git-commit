Tree-Sitter Grammar to Parse Git Commit Messages
================================================

This repository contains a [tree-sitter][] grammar to parse the git commit
message. It detects the basic structure (subject, message, trailers, comments)
as well as special keywords (such as `fixup!` and `squash!`) and conventional
commit syntax.

See Also
--------

- [tree-sitter-gitcommit by @gbprod][tree-sitter-gitcommit] is a more feature
  rich grammar to parse git commit messages
- [tree-sitter-git-rebase by @the-mikedavis][tree-sitter-git-rebase] is a
  grammar to parse git's interactive rebase file

Motivation
----------

Since there already is [tree-sitter-gitcommit][], why bother writing a competing
grammar?

1. The parser in [tree-sitter-gitcommit][] is **huge**
  - Its source is over 3 MiB or 88,000 lines of code and the compiled library is
    larger than the one of the rust grammar
  - Building for WASM reliably triggers the OOM reaper, even with 64 GiB RAM
  - This grammar is tiny by comparison
2. Maintainability
  - [tree-sitter-gitcommit][] is parsing against long known phrases instead of
    the structure
  - each localization needs to be added by hand
  - if git fixes a typo in a message, the grammar needs to change
  - the inability to build WASM makes debugging using the playground impossible
3. Features
  - Many git forges markdown in commit messages and adding injection queries for
    that helps me a lot

[tree-sitter]: https://tree-sitter.github.io
[tree-sitter-gitcommit]: https://github.com/gbprod/tree-sitter-gitcommit
[tree-sitter-git-rebase]: https://github.com/the-mikedavis/tree-sitter-git-rebase
