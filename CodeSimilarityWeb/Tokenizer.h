#pragma once
/*
 * Tokenizer.h
 * Lexes a C++ source file into a flat list of tokens.
 *
 * Handles:
 *   - Single-line comments   //
 *   - Block comments
 *   - String literals        "..."
 *   - Character literals     '...'
 *   - Preprocessor lines     #...
 *   - Identifiers / keywords
 *   - Brace depth tracking   { }  (for structural analysis)
 *
 * Numeric literals are OTHER tokens; other punctuation is skipped.
 */
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

class Tokenizer {
public:
    enum class TokenType { KEYWORD, IDENTIFIER, OTHER, OPEN_BRACE, CLOSE_BRACE };

    struct Token {
        TokenType   type;
        std::string value;
    };

    // Tokenize an in-memory source string.
    static std::vector<Token> tokenize(const std::string& source);

    // Read the whole file; an empty file is distinct from a read failure.
    static std::optional<std::string> readFile(const std::filesystem::path& filepath);

    // Returns true if word is a C++ keyword.
    static bool isKeyword(const std::string& word);

    // All C++ keywords (C++20).
    static const std::vector<std::string>& allKeywords();

private:
    static bool isIdentStart(char c);
    static bool isIdentChar(char c);
};
