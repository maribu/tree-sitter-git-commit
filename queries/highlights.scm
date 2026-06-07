(comment) @comment

(subject) @markup.heading
(subject
  (prefix) @function)
(subject
  (conv_commit_type) @keyword)
(subject
  (conv_commit_scope) @variable.parameter)
(subject
  (conv_commit_breaking) @punctuation.special)
(subject
  ":" @punctuation.delimiter)
(subject
  (conv_commit_scope
    ["(" ")"] @punctuation.delimiter))

(trailer
  (trailer_key) @variable.other.member)
(trailer
  (trailer_value) @string)
(trailer
  ":" @punctuation.delimiter)
