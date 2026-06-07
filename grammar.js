/**
 * @file tree-sitter gramer for git commit messages
 * @author Marian Buschsieweke <marian.buschsieweke@posteo.net>
 * @license 0BSD
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

export default grammar({
  name: "git_commit",

  externals: $ => [
    $.conv_commit_type,
    $.prefix,
    $.trailer_key,
  ],

  extras: _ => [],

  rules: {
    commit_message: $ => prec(3, seq(
      $.subject,
      optional(seq(
        $._linebreak,
        optional(seq(
          $._linebreak,
          optional($.message),
        )),
        optional($.comments),
      )),
    )),

    _linebreak: _ => /\r?\n/,
    _line: _ => /[^\r\n]*/,

    subject: $ => seq(
      repeat(seq($.prefix, ' ')),
      choice(
        $._conventional_commit,
        $._regular_commit,
    )),

    _conventional_commit: $ => seq(
      $.conv_commit_type,
      optional($.conv_commit_scope),
      optional($.conv_commit_breaking),
      ':',
      field('text', $._line)
    ),

    _regular_commit: $ => seq(
      field('text', $._line)
    ),

    type: _ => /[a-z]+/,

    conv_commit_scope: _ => seq(
      '(', field('text', /[^\r\n:()]*/), ')',
    ),

    conv_commit_breaking: _ => '!',

    message: $ => $._message_parser,

    _message_parser: $ => choice(
      prec(2, $.trailers),
      prec(1, seq(alias(/[^#\n][^\n]*\n/, $.message_line), $._message_parser)),
      prec(1, seq(alias($._linebreak, $.message_line), $._message_parser)),
      alias(/[^#\n][^\n]*\n?/, $.message_line),
      alias($._linebreak, $.message_line),
    ),

    trailers: $ => repeat1($.trailer),

    trailer: $ => seq(
      $.trailer_key, ':', choice(
        $._linebreak,
        seq(' ', alias($._line, $.trailer_value), optional($._linebreak)),
      )
    ),

    comments: $ => seq(
      $.comment,
      repeat(seq($._linebreak, $.comment)),
      optional($._linebreak),
    ),

    comment: _ => /#[^\n]*/,
  }
});
