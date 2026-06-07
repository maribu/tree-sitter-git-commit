((subject) @injection.content
  (#set! injection.language "markdown.inline"))

((message
  (message_line) @injection.content
    (#set! injection.language "markdown")
    (#set! injection.combined)))
