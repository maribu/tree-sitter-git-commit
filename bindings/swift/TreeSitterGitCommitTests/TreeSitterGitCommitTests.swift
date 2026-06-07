import XCTest
import SwiftTreeSitter
import TreeSitterGitCommit

final class TreeSitterGitCommitTests: XCTestCase {
    func testCanLoadGrammar() throws {
        let parser = Parser()
        let language = Language(language: tree_sitter_git_commit())
        XCTAssertNoThrow(try parser.setLanguage(language),
                         "Error loading git-commit grammar")
    }
}
