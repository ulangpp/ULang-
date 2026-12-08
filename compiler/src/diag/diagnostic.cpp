// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "diag/diagnostic.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_set>

namespace ulang::diag {

namespace {

const char* colorReset     = "\033[0m";
const char* colorBold      = "\033[1m";
const char* colorBoldRed   = "\033[1;31m";
const char* colorBoldCyan  = "\033[1;36m";
const char* colorGray      = "\033[90m";

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    for (char c : text) {
        if (c == '\r') continue;
        if (c == '\n') {
            lines.push_back(line);
            line.clear();
        } else {
            line.push_back(c);
        }
    }
    lines.push_back(line);
    return lines;
}

std::string diagnosticCode(const SyntaxError& err) {
    if (!err.code.empty()) return err.code;
    const std::string msg = toLower(err.message);
    if (msg.find("undefined variable") != std::string::npos ||
        msg.find("undefined identifier") != std::string::npos) return "E001";
    if (msg.find("expected next token to be ;") != std::string::npos ||
        msg.find("expected ';'") != std::string::npos) return "E003";
    if (msg.find("type mismatch") != std::string::npos ||
        msg.find("cannot assign") != std::string::npos ||
        msg.find("cannot convert") != std::string::npos ||
        msg.find("expects ") != std::string::npos) return "E014";
    return err.isWarning ? "W001" : "E000";
}

std::string displayMessage(const SyntaxError& err) {
    std::string msg = err.message;
    const std::string prefix = "undefined variable \"";
    if (msg.rfind(prefix, 0) == 0 && msg.size() > prefix.size() && msg.back() == '"') {
        return "undefined identifier '" + msg.substr(prefix.size(), msg.size() - prefix.size() - 1) + "'";
    }
    return msg;
}

std::string formatSingleError(const std::string& filename, const std::vector<std::string>& lines,
                              const std::shared_ptr<SyntaxError>& err, bool useColor) {
    const char* cRed   = useColor ? colorBoldRed   : "";
    const char* cYellow= useColor ? "\033[1;33m" : "";
    const char* cCyan  = useColor ? colorBoldCyan  : "";
    const char* cGray  = useColor ? colorGray      : "";
    const char* cReset = useColor ? colorReset     : "";
    const char* cBold  = useColor ? colorBold      : "";

    std::ostringstream b;

    const std::string code = diagnosticCode(*err);
    const bool warning = err->isWarning;
    b << (warning ? cYellow : cRed) << (warning ? "warning[" : "error[") << code << "]: "
      << cReset << cBold << displayMessage(*err) << cReset << "\n";
    b << " --> " << cGray << (err->filename.empty() ? filename : err->filename)
      << ":" << err->line << ":" << err->column << cReset << "\n";

    int lineIdx = err->line - 1;
    if (lineIdx >= 0 && lineIdx < static_cast<int>(lines.size())) {
        std::string lineStr = std::to_string(err->line);
        std::string sourceLine = lines[lineIdx];
        b << "  " << cCyan << lineStr << "|" << cReset << " " << sourceLine << "\n";
        b << "  " << std::string(lineStr.length(), ' ') << "  ";

        int col = err->column;
        if (col < 1) col = 1;
        int spaces = col - 1;
        if (spaces > static_cast<int>(sourceLine.length())) {
            spaces = static_cast<int>(sourceLine.length());
        }
        b << std::string(spaces, ' ');

        int length = err->length;
        if (length < 1) length = 1;
        b << (warning ? cYellow : cRed) << std::string(length, '^') << cReset << "\n";
    }
    return b.str();
}

} // namespace

std::string SyntaxError::error() const {
    return filename + ":" + std::to_string(line) + ":" + std::to_string(column) + ": " + message;
}

std::string generateSuggestion(const std::string& msg, const std::string&) {
    std::string msgLower = toLower(msg);

    if (msgLower.find("no prefix parse function for :") != std::string::npos) {
        return "Unexpected ':' delimiter. In ULang++, use ':' only to end block headers (e.g. 'if cond:', 'func name():') or for variable type annotations ('x: int = 5').";
    }
    if (msgLower.find("no prefix parse function for =") != std::string::npos) {
        return "Unexpected '=' token. Check if you have an extra assignment operator or incomplete statement.";
    }
    if (msgLower.find("expected next token to be :") != std::string::npos) {
        return "Block statements ('if', 'while', 'for', 'func', 'struct', 'ba', 'threads') require a trailing ':' before the indented body.";
    }
    if (msgLower.find("no prefix parse function for indent") != std::string::npos) {
        return "Unexpected indentation. Ensure statements are aligned with 4 spaces or 1 tab per nesting level.";
    }
    if (msgLower.find("no prefix parse function for dedent") != std::string::npos) {
        return "Check block alignment. Indentation level decreased to a level that does not match any outer block.";
    }
    if (msgLower.find("expected next token to be )") != std::string::npos) {
        return "Unclosed parenthesis. Did you forget a closing ')'?";
    }
    if (msgLower.find("expected next token to be ]") != std::string::npos) {
        return "Unclosed bracket. Did you forget a closing ']'?";
    }
    if (msgLower.find("expected next token to be }") != std::string::npos) {
        return "Unclosed brace. Did you forget a closing '}'?";
    }
    if (msgLower.find("no prefix parse function for +") != std::string::npos ||
        msgLower.find("no prefix parse function for *") != std::string::npos) {
        return "Expression missing left-hand operand. Check for stray arithmetic operators.";
    }
    if (msgLower.find("unknown") != std::string::npos) {
        return "Verify the keyword spelling and variable names.";
    }
    return "";
}

std::string formatReport(const std::string& filename, const std::string& source,
                         const std::vector<std::shared_ptr<SyntaxError>>& errors,
                         bool useColor) {
    if (errors.empty()) return "";

    std::vector<std::shared_ptr<SyntaxError>> unique;
    std::unordered_set<std::string> seen;
    for (const auto& e : errors) {
        std::string key = std::to_string(e->line) + ":" + std::to_string(e->column) + ":" + e->message;
        if (seen.find(key) == seen.end()) {
            seen.insert(key);
            unique.push_back(e);
        }
    }

    if (unique.size() > 100) unique.resize(100);

    auto lines = splitLines(source);
    std::ostringstream b;
    if (unique.size() > 1) {
        const char* title = useColor ? colorBoldCyan : "";
        const char* reset = useColor ? colorReset : "";
        b << title << "U++ Compiler" << reset << "\n\n";
    }
    for (size_t i = 0; i < unique.size(); ++i) {
        b << formatSingleError(filename, lines, unique[i], useColor);
        if (i + 1 < unique.size()) b << "\n";
    }
    size_t errorCount = 0, warningCount = 0;
    std::unordered_set<std::string> files;
    for (const auto& e : unique) {
        if (e->isWarning) ++warningCount; else ++errorCount;
        files.insert(e->filename.empty() ? filename : e->filename);
    }
    const char* red = useColor ? colorBoldRed : "";
    const char* cyan = useColor ? colorBoldCyan : "";
    const char* reset = useColor ? colorReset : "";
    b << "\n" << red << (errorCount ? "Compilation failed" : "Compilation finished") << reset << "\n";
    b << cyan << "────────────────────────────────" << reset << "\n  "
      << errorCount << (errorCount == 1 ? " error" : " errors") << ", "
      << warningCount << (warningCount == 1 ? " warning" : " warnings") << "\n  "
      << files.size() << (files.size() == 1 ? " file affected" : " files affected")
      << "\n" << cyan << "────────────────────────────────" << reset << "\n";
    return b.str();
}

} // namespace ulang::diag
