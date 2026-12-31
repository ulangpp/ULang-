// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "ir.h"
#include "ast/ast.h"
#include "typecheck/typecheck.h"
#include "../diag/diagnostic.h"
#include <string>

namespace ulang::ir {

struct LowerResult {
    std::unique_ptr<Program> program;
    std::string error;
    std::vector<std::shared_ptr<diag::SyntaxError>> diagnostics;

    bool ok() const { return error.empty() && program != nullptr; }
};

struct LowerOptions {
    std::string targetOs;
    std::string targetArch;
    std::string exePath;
    std::string version = "2.4.4";
};

LowerResult lower(const std::shared_ptr<ast::Program>& prog,
                  const typecheck::Checker& checker,
                  const LowerOptions& opts = {});

} // namespace ulang::ir
