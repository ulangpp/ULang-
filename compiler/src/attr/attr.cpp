// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "attr/attr.h"

namespace ulang::attr {

namespace {

bool isPowerOfTwo(std::uint32_t x) {
    return x > 0 && (x & (x - 1)) == 0;
}

std::string extractStringArg(const ast::ExpressionPtr& arg, bool& ok) {
    ok = false;
    if (!arg) return "";
    if (arg->kind == ast::NodeKind::StringLiteral) {
        ok = true;
        return static_cast<const ast::StringLiteral*>(arg.get())->value;
    }
    return "";
}

std::int64_t extractIntArg(const ast::ExpressionPtr& arg, bool& ok) {
    ok = false;
    if (!arg) return 0;
    if (arg->kind == ast::NodeKind::IntegerLiteral) {
        ok = true;
        return static_cast<const ast::IntegerLiteral*>(arg.get())->value;
    }
    return 0;
}

} // namespace

Attributes extractAttributes(
    const std::vector<std::shared_ptr<ast::Decorator>>& decorators,
    TargetKind target,
    std::vector<AttrDiagnostic>& diagnostics) {
    Attributes out;

    for (const auto& dec : decorators) {
        if (!dec) continue;
        const std::string& name = dec->name;

        if (name == "inline" || name == "always_inline") {
            if (target != TargetKind::Function) {
                diagnostics.push_back({dec->token, "'@" + name + "' is only valid on functions", "remove '@" + name + "' or move it above a 'func' declaration"});
                continue;
            }
            if (dec->arg) {
                diagnostics.push_back({dec->token, "'@" + name + "' does not take arguments", "write '@" + name + "' without parentheses"});
            }
            out.inlineHint = true;
        } else if (name == "noinline") {
            if (target != TargetKind::Function) {
                diagnostics.push_back({dec->token, "'@noinline' is only valid on functions", "remove '@noinline' or move it above a 'func' declaration"});
                continue;
            }
            if (dec->arg) {
                diagnostics.push_back({dec->token, "'@noinline' does not take arguments", "write '@noinline' without parentheses"});
            }
            out.noInline = true;
        } else if (name == "hot") {
            if (target != TargetKind::Function) {
                diagnostics.push_back({dec->token, "'@hot' is only valid on functions", "move '@hot' above a 'func' declaration"});
                continue;
            }
            out.hot = true;
        } else if (name == "cold") {
            if (target != TargetKind::Function) {
                diagnostics.push_back({dec->token, "'@cold' is only valid on functions", "move '@cold' above a 'func' declaration"});
                continue;
            }
            out.cold = true;
            out.noInline = true;
        } else if (name == "packed") {
            if (target != TargetKind::Struct && target != TargetKind::Class) {
                diagnostics.push_back({dec->token, "'@packed' is only valid on structs and classes", "apply '@packed' to a 'struct' or 'class'"});
                continue;
            }
            if (dec->arg) {
                diagnostics.push_back({dec->token, "'@packed' does not take arguments", "write '@packed'"});
            }
            out.packed = true;
        } else if (name == "align") {
            if (target != TargetKind::Function && target != TargetKind::Struct &&
                target != TargetKind::Class && target != TargetKind::Variable) {
                diagnostics.push_back({dec->token, "'@align' cannot be applied to this declaration", "use '@align(N)' on a function, struct, class, or variable"});
                continue;
            }
            bool ok = false;
            std::int64_t val = extractIntArg(dec->arg, ok);
            if (!ok || val <= 0 || val > 65536 || !isPowerOfTwo(static_cast<std::uint32_t>(val))) {
                diagnostics.push_back({dec->token, "'@align' requires a positive power-of-two integer argument (e.g. '@align(16)')", "provide a power of two such as 8, 16, 64, or 4096"});
                continue;
            }
            out.align = static_cast<std::uint32_t>(val);
        } else if (name == "section") {
            if (target != TargetKind::Function && target != TargetKind::Variable) {
                diagnostics.push_back({dec->token, "'@section' is only valid on functions and variables", "use '@section(\".name\")' on a 'func' or variable"});
                continue;
            }
            bool ok = false;
            std::string sec = extractStringArg(dec->arg, ok);
            if (!ok || sec.empty()) {
                diagnostics.push_back({dec->token, "'@section' requires a non-empty string literal argument", "write '@section(\".text.boot\")'"});
                continue;
            }
            out.section = std::move(sec);
        } else if (name == "link_name") {
            if (target != TargetKind::Function && target != TargetKind::Variable) {
                diagnostics.push_back({dec->token, "'@link_name' is only valid on functions and variables", "use '@link_name(\"symbol\")' on a 'func' or variable"});
                continue;
            }
            bool ok = false;
            std::string sym = extractStringArg(dec->arg, ok);
            if (!ok || sym.empty()) {
                diagnostics.push_back({dec->token, "'@link_name' requires a non-empty string literal argument", "write '@link_name(\"kmain\")'"});
                continue;
            }
            out.linkName = std::move(sym);
        } else if (name == "deprecated") {
            out.deprecated = true;
            if (dec->arg) {
                bool ok = false;
                std::string msg = extractStringArg(dec->arg, ok);
                if (!ok) {
                    diagnostics.push_back({dec->token, "'@deprecated' expects an optional string literal message", "write '@deprecated' or '@deprecated(\"use new_func instead\")'"});
                } else {
                    out.deprecatedMsg = std::move(msg);
                }
            }
        }
        // Unknown decorators are preserved for existing runtime/language features (e.g. @memoize, @timeout, @interrupt)
    }

    if (out.inlineHint && out.noInline) {
        diagnostics.push_back({decorators.front()->token, "conflicting '@inline' and '@noinline' attributes on the same function", "remove either '@inline' or '@noinline'"});
    }

    return out;
}

} // namespace ulang::attr
