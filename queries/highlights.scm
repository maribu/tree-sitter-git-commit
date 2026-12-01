(autosquash) @keyword.directive

(prefix (conventional_type) @type)
(prefix (scope) @variable.parameter)
(prefix (breaking) @punctuation.special)
(prefix ":" @punctuation.delimiter)
(prefix "(" @punctuation.bracket ")" @punctuation.bracket)

(title (title_text) @markup.heading)

(trailer_key) @variable.other.member
(trailer_value) @string
(trailer ":" @punctuation.delimiter)
(trailer "<" @punctuation.bracket ">" @punctuation.bracket)
(email) @markup.link.url

(comment "#" @comment)
(comment_text) @comment
(comment_heading) @comment.line.documentation
(scissors_marker) @comment
(path) @string.special.path
(change "->" @operator)

; Status labels are locale dependent and therefore matched here only.
((change_kind) @diff.plus
  (#any-of? @diff.plus
    "new file" "added" "neue Datei" "nouveau fichier"
    "both added" "added by us" "added by them"))
((change_kind) @diff.minus
  (#any-of? @diff.minus
    "deleted" "gelöscht" "supprimé"
    "both deleted" "deleted by us" "deleted by them"))
((change_kind) @diff.delta
  (#any-of? @diff.delta
    "modified" "renamed" "copied" "typechange" "both modified"
    "geändert" "umbenannt" "modifié" "renommé"))
