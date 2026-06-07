package tree_sitter_git_commit_test

import (
	"testing"

	tree_sitter "github.com/tree-sitter/go-tree-sitter"
	tree_sitter_git_commit "codeberg.org/maribu/tree-sitter-git-commit/bindings/go"
)

func TestCanLoadGrammar(t *testing.T) {
	language := tree_sitter.NewLanguage(tree_sitter_git_commit.Language())
	if language == nil {
		t.Errorf("Error loading git-commit grammar")
	}
}
