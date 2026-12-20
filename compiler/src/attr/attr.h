// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ast/ast.h"

namespace ulang::attr {

enum class TargetKind : std::uint8_t {
    Function,
    Struct,
    Class,
    Variable,
    Enum,
    Interface
};

struct Attributes {
    bool inlineHint{false};     // @inline / @always_inline
    bool noInline{false};       // @noinline
    bool hot{false};            // @hot
    bool cold{false};           // @cold
    bool packed{false};         // @packed
    bool deprecated{false};     // @deprecated or @deprecated("reason")
    std::uint32_t align{0};     // @align(N) - power of two
    std::string section;        // @section(".text.boot")
    std::string linkName;       // @link_name("kmain")
    std::string deprecatedMsg;
};

struct AttrDiagnostic {
    token::Token token;
    std::string message;
    std::string suggestion;
};

// Parses and validates AST decorators for the given declaration target.
Attributes extractAttributes(
    const std::vector<std::shared_ptr<ast::Decorator>>& decorators,
    TargetKind target,
    std::vector<AttrDiagnostic>& diagnostics);

} // namespace ulang::attr
