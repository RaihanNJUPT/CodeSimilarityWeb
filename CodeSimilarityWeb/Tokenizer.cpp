/*
 * Tokenizer.cpp
 * Implementation of the C++ source tokenizer.
 */
#include "Tokenizer.h"
#include "HashTable.h"
#include <cctype>
#include <fstream>

// ---- Character helpers ------------------------------------------------
bool Tokenizer::isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}
bool Tokenizer::isIdentChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

// ---- Keyword table -----------------------------------------------------
const std::vector<std::string>& Tokenizer::allKeywords() {
    static const std::vector<std::string> kw = {
        "alignas","alignof","and","and_eq","asm","auto","bitand","bitor",
        "bool","break","case","catch","char","char8_t","char16_t","char32_t",
        "class","compl","concept","const","consteval","constexpr","constinit",
        "const_cast","continue","co_await","co_return","co_yield","decltype",
        "default","delete","do","double","dynamic_cast","else","enum",
        "explicit","export","extern","false","float","for","friend","goto",
        "if","inline","int","long","mutable","namespace","new","noexcept",
        "not","not_eq","nullptr","operator","or","or_eq","private",
        "protected","public","register","reinterpret_cast","requires",
        "return","short","signed","sizeof","static","static_assert",
        "static_cast","struct","switch","template","this","thread_local",
        "throw","true","try","typedef","typeid","typename","union",
        "unsigned","using","virtual","void","volatile","wchar_t","while",
        "xor","xor_eq"
    };
    return kw;
}

// Keyword membership test using a hash table built once.
bool Tokenizer::isKeyword(const std::string& word) {
    static const std::vector<std::string>& kw = allKeywords();
    static const HashTable table = [] {
        HashTable t;
        for (const auto& k : kw) t.insert(k);
        return t;
    }();
    return table.contains(word);
}

// ---- File reading ------------------------------------------------------
std::optional<std::string> Tokenizer::readFile(const std::filesystem::path& filepath) {
    std::ifstream in(filepath, std::ios::binary);
    if (!in) return std::nullopt;
    std::string source;
    char buffer[4096];
    while (in.read(buffer, sizeof buffer)) source.append(buffer, sizeof buffer);
    if (in.bad() || !in.eof()) return std::nullopt;
    source.append(buffer, static_cast<size_t>(in.gcount()));
    return source;
}

// ---- Tokenizer ---------------------------------------------------------
std::vector<Tokenizer::Token> Tokenizer::tokenize(const std::string& input) {
    // Join continued lines before scanning comments, directives and tokens.
    std::string source;
    source.reserve(input.size());
    for (size_t i = input.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; i < input.size(); ++i) {
        if (input[i] == '\\' && i + 1 < input.size()) {
            if (input[i + 1] == '\n') { ++i; continue; }
            if (input.compare(i + 1, 2, "\r\n") == 0) { i += 2; continue; }
        }
        source += input[i];
    }
    std::vector<Token> tokens;
    const size_t n = source.size();
    size_t i = 0;
    bool atLineStart = true;

    while (i < n) {
        char c = source[i];

        if (std::isspace(static_cast<unsigned char>(c))) {
            if (c == '\n' || c == '\r') atLineStart = true;
            ++i;
            continue;
        }

        // ---- Comments -----------------------------------------------
        if (c == '/' && i + 1 < n) {
            if (source[i + 1] == '/') {           // line comment
                i = source.find_first_of("\r\n", i + 2);
                if (i == std::string::npos) i = n;
                continue;
            }
            if (source[i + 1] == '*') {            // block comment
                i += 2;
                while (i + 1 < n && !(source[i] == '*' && source[i + 1] == '/')) {
                    if (source[i] == '\n' || source[i] == '\r') atLineStart = true;
                    ++i;
                }
                i = (i + 1 < n) ? i + 2 : n;
                continue;
            }
        }

        // ---- Preprocessor directives --------------------------------
        if (atLineStart && (c == '#' || source.compare(i, 2, "%:") == 0)) {
            i = source.find_first_of("\r\n", i);
            if (i == std::string::npos) i = n;
            continue;
        }
        atLineStart = false;

        // ---- String / char literals (including prefixes and suffixes) --
        size_t quote = i;
        if (source.compare(i, 2, "u8") == 0) quote += 2;
        else if (c == 'u' || c == 'U' || c == 'L') ++quote;
        bool raw = source.compare(quote, 2, "R\"") == 0;
        if (raw) ++quote;
        if (quote < n && (source[quote] == '"' || source[quote] == '\'')) {
            if (raw) {
                size_t open = source.find('(', quote + 1);
                if (open == std::string::npos || open - quote - 1 > 16) break;
                std::string close = ")" + source.substr(quote + 1, open - quote - 1) + '"';
                size_t end = source.find(close, open + 1);
                i = end == std::string::npos ? n : end + close.size();
            } else {
                char delimiter = source[quote];
                i = quote + 1;
                while (i < n && source[i] != delimiter) {
                    if (source[i] == '\\' && i + 1 < n) ++i;
                    ++i;
                }
                if (i < n) ++i;
            }
            if (i < n && isIdentStart(source[i])) {
                do { ++i; } while (i < n && isIdentChar(source[i]));
            }
            continue;
        }

        // ---- Identifiers / keywords -----------------------------------
        if (isIdentStart(c)) {
            size_t j = i + 1;
            while (j < n && isIdentChar(source[j])) ++j;
            std::string word = source.substr(i, j - i);
            tokens.push_back({ isKeyword(word) ? TokenType::KEYWORD
                                               : TokenType::IDENTIFIER, word });
            i = j;
            continue;
        }

        // ---- Numeric literals ------------------------------------------
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && i + 1 < n && std::isdigit(static_cast<unsigned char>(source[i + 1])))) {
            size_t j = i + 1;
            while (j < n) {
                char next = source[j], prev = source[j - 1];
                if (!isIdentChar(next) && next != '.' &&
                    !(next == '\'' && j + 1 < n && isIdentChar(source[j + 1])) &&
                    !((next == '+' || next == '-') &&
                      (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P'))) break;
                ++j;
            }
            tokens.push_back({ TokenType::OTHER, source.substr(i, j - i) });
            i = j;
            continue;
        }

        // ---- Braces (tracked for structural depth) ------------------------
        if (c == '{') {
            tokens.push_back({ TokenType::OPEN_BRACE, "{" });
            ++i; continue;
        }
        if (c == '}') {
            tokens.push_back({ TokenType::CLOSE_BRACE, "}" });
            ++i; continue;
        }

        // ---- Everything else: operators / punctuation ------------------
        ++i;
    }

    return tokens;
}
