/**
 * @file tree-sitter grammar for git commit messages
 * @author Marian Buschsieweke <marian.buschsieweke@posteo.net>
 * @license 0BSD
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

export default grammar({
  name: "git_commit",

  // Everything is line based, whitespace is significant.
  extras: () => [],

  externals: ($) => [
    $.conventional_type,
    $._trailer_start,
    $.change_kind,
  ],

  rules: {
    // A message is separated from further messages by comment lines, as it is
    // the case in squash/fixup buffers of an interactive rebase.
    source: ($) =>
      seq(
        optional($._head),
        repeat(seq($.comment, optional($._head))),
        optional($.scissors),
      ),

    _head: ($) =>
      choice(
        repeat1($._blank),
        seq(repeat($._blank), $.message),
      ),

    _blank: () => /[ \t]*\r?\n/,
    _eol: () => token(prec(1, /\r?\n/)),
    _ws: () => /[ \t]+/,

    // Blank lines following a message belong to it, which keeps the grammar
    // free of conflicts: the token after the blank lines decides if they are
    // a paragraph separator or the end of the message.
    message: ($) =>
      seq(
        $.title,
        repeat($.paragraph),
        optional($.trailers),
        repeat($._blank),
      ),

    title: ($) =>
      seq(
        optional(seq($.autosquash, $._ws)),
        choice(
          seq($.prefix, optional(alias($._prefixed_text, $.title_text))),
          alias($._plain_text, $.title_text),
        ),
        optional($._eol),
      ),

    autosquash: () => token(prec(1, /(fixup|squash|amend)!/)),

    // Conventional commit prefix; `type` is only produced by the external
    // scanner after verifying that the full prefix structure follows.
    prefix: ($) =>
      seq(
        $.conventional_type,
        optional(seq("(", optional($.scope), ")")),
        optional(alias("!", $.breaking)),
        ":",
        optional($._ws),
      ),
    scope: () => /[^()\r\n]+/,

    _plain_text: () => /[^#\s][^\r\n]*/,
    _prefixed_text: () => /[^\s][^\r\n]*/,

    // Leading blank lines are part of the paragraph so that the ranges of
    // all paragraphs are contiguous for combined injections.
    paragraph: ($) =>
      seq(repeat1($._blank), repeat1(seq($.body_text, optional($._eol)))),
    body_text: () => /[^#\r\n][^\r\n]*/,

    // Only emitted by the scanner for a final paragraph of trailer lines.
    trailers: ($) => seq(repeat1($._blank), $._trailer_start, repeat1($.trailer)),
    // The scanner only marks the start of a trailer block; the grammar parses
    // the lines so the colon stays a token of its own for highlight queries.
    trailer: ($) =>
      choice(
        seq(
          $.trailer_key,
          ":",
          $._ws,
          $.trailer_value,
          optional($._eol),
        ),
        seq(
          alias($._person_trailer_key, $.trailer_key),
          ":",
          $._ws,
          $._person_value,
          optional($._eol),
        ),
      ),
    trailer_key: () => /[A-Za-z0-9][A-Za-z0-9-]*/,
    trailer_value: () => /[^\r\n]+([ \t]*\r?\n[ \t]+[^\r\n]+)*/,

    // Person trailers conventionally end with an e-mail address in angle
    // brackets, which is exposed as separate tokens for highlighting.
    _person_trailer_key: () =>
      token(
        prec(
          1,
          choice("Co-authored-by", "Signed-off-by", "Reviewed-by", "Tested-by"),
        ),
      ),
    _person_value: ($) =>
      repeat1(
        choice(
          alias($._person_text, $.trailer_value),
          seq(
            $._eol,
            $._ws,
            optional(alias($._person_text, $.trailer_value)),
          ),
          seq("<", $.email, ">", optional($._ws)),
        ),
      ),
    _person_text: () => /[^<\r\n]+/,
    email: () => /[^\s<>@]+@[^\s<>@]+\.[^\s<>@]+/,

    comment: ($) =>
      seq(
        "#",
        optional(
          choice($.comment_text, $.comment_heading, $.change),
        ),
        optional($._eol),
      ),
    comment_text: () => token(prec(0, /[^\t\r\n][^\r\n]*/)),
    // Any comment line ending with a colon introduces a list of things
    comment_heading: () => token(prec(1, /[^\t\r\n][^\r\n]*[:\uff1a]/)),

    // `#<TAB>label:   path`, `#<TAB>label:   old -> new` or `#<TAB>path`
    change: ($) =>
      seq(
        "\t",
        optional(seq($.change_kind, ":", $._ws)),
        $.path,
        optional(seq($._ws, "->", $._ws, $.path)),
      ),
    path: () => /([^ \r\n]|[ ]+[^ \-\r\n]|[ ]+-[^>\r\n]|[ ]+->[^ \r\n])+/,

    scissors: ($) =>
      seq(
        $.scissors_marker,
        optional($._eol),
        repeat($.comment),
        repeat($._blank),
        optional($.diff),
      ),
    scissors_marker: () => token(prec(2, /#[ ]-+[ ]>8[ ]-+[ \t]*/)),
    diff: () => token(prec(-1, /[^#\r\n](.|\r?\n)*/)),
  },
});
