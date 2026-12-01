((title_text) @injection.content
  (#set! injection.language "markdown_inline"))

; Paragraphs include their leading blank lines, so combining them yields the
; contiguous body text
((paragraph) @injection.content
  (#set! injection.language "markdown")
  (#set! injection.combined)
  (#set! injection.include-children))

((diff) @injection.content
  (#set! injection.language "diff"))
