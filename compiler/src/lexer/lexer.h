// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Full lexical scanner for ULang++.

#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "token/token.h"

namespace ulang::lexer {

class Lexer {
public:
    // Takes shared ownership of the source buffer so that Token::literal
    // (std::string_view) remains valid for the lifetime of the Lexer and any
    // AST that references its tokens.
    explicit Lexer(std::shared_ptr<std::string> input);

    // Convenience constructor: copies input into a shared buffer.
    explicit Lexer(std::string input);

    // Reads every token up to and including EOF.
    [[nodiscard]] std::vector<token::Token> tokenize();

    // Scans and returns the next token.
    [[nodiscard]] token::Token nextToken();

    // Accessors for the Parser / Program to retain ownership of the source
    // buffer and decoded-string arena beyond the lifetime of this Lexer.
    [[nodiscard]] std::shared_ptr<const std::string> sourceBuffer() const { return input_; }
    [[nodiscard]] std::shared_ptr<std::deque<std::string>> stringPool() const { return stringPool_; }

private:
    void readChar();
    [[nodiscard]] char peekChar() const;
    [[nodiscard]] char peekCharN(int n) const;
    void skipWhitespace();
    void skipNewline();
    void skipSingleLineComment();
    void skipBlockComment();

    // Zero-allocation scans: return a view into the cached source buffer.
    [[nodiscard]] std::string_view readIdentifier();
    [[nodiscard]] std::pair<std::string_view, token::Kind> readNumber();
    [[nodiscard]] std::pair<std::string_view, token::Kind> readFloatStartingWithDot();

    // Decoding transformations: these cannot be a plain view into the source
    // because escapes (\n, \t, ...) and raw-string normalization change bytes.
    // Results are stored in stringPool_ and returned as a non-owning view.
    [[nodiscard]] std::string_view readString(char quote);
    [[nodiscard]] std::string_view readTripleString(char quote, bool isRaw);
    [[nodiscard]] std::string_view readRawStringQuote(char quote);
    [[nodiscard]] std::string_view readRawString();

    std::shared_ptr<std::string> input_;   // shared owner of the source buffer
    std::string_view view_;                 // cached view of *input_ (zero-copy substr)
    std::shared_ptr<std::deque<std::string>> stringPool_;  // arena for decoded strings (STRING/FSTRING/etc.)
    std::size_t pos_ = 0;      // current position (points at ch_)
    std::size_t readPos_ = 0;  // next position to read
    char ch_ = 0;              // current byte under examination
    int line_ = 1;
    int column_ = 0;
    std::vector<int> indentStack_{0};
    std::deque<token::Token> pendingTokens_;
    bool atLineStart_ = true;
    bool pendingIllegalAmp_ = false;

    // Allocates a decoded string in the pool and returns a non-owning view.
    [[nodiscard]] std::string_view poolString(std::string s);
};

[[nodiscard]] bool isLetter(char ch);
[[nodiscard]] bool isDigit(char ch);
[[nodiscard]] bool isLetterOrDigit(char ch);

} // namespace ulang::lexer
