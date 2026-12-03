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
    "berkas baru" "comhad nua" "fitxer nou" "neue Datei" "new file"
    "nouveau fichier " "novo ficheiro" "nowy plik" "nuevo archivo"
    "nuevos archivos" "nuovo file" "ny fil" "tập tin mới" "yeni dosya"
    "νέο αρχείο" "нов файл" "новий файл" "новый файл" "새 파일" "added"
    "nouveau fichier" "both added" "added by us" "added by them"))
((change_kind) @diff.minus
  (#any-of? @diff.minus
    "borrado" "borrados" "borttagen" "deleted" "eliminado" "eliminato"
    "gelöscht" "scriosta" "silindi" "supprimé " "suprimit" "terhapus"
    "usunięto" "đã xóa" "διαγραφή" "видалено" "изтрит" "удалено" "삭제함"
    "supprimé" "both deleted" "deleted by us" "deleted by them"))
((change_kind) @diff.delta
  (#any-of? @diff.delta
    "Typänderung" "cambio de tipo" "cambios de tipo" "canviat de tipus"
    "cineál cineál" "modif. type " "modifica tipo" "tipe perubahan"
    "tipo alterado" "typbyte" "typechange" "türü değiştirildi" "zmiana typu"
    "đổi kiểu" "đổi-kiểu" "αλλαγή τύπου" "змінено тип" "изменен тип"
    "смяна на вида" "종류 바뀜" "modified" "copied" "both modified" "geändert"
    "modifié"))
((change_kind) @diff.delta.moved
  (#any-of? @diff.delta.moved
    "athainmnithe" "canviat de nom" "namnbytt" "nome mudado" "renamed"
    "renombrado" "renombrados" "renomeado" "renommé " "rinominato"
    "terganti nama" "umbenannt" "yeniden adlandırıldı" "zmieniono nazwę"
    "đã đổi tên" "μετονομασία" "переименовано" "перейменовано" "преименуван"
    "이름 바꿈" "renommé"))
