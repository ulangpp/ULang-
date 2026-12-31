// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "typecheck/typecheck.h"
#include "ast/ast.h"
#include "attr/attr.h"
#include "dunder/dunder.h"
#include "mod/mod.h"
#include <iostream>
#include <limits>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace ulang::typecheck {

namespace {

token::Token tokenOf(const ast::Node* n) {
    if (!n) return {};
    switch (n->kind) {
    case ast::NodeKind::Identifier:          return static_cast<const ast::Identifier*>(n)->token;
    case ast::NodeKind::IntegerLiteral:      return static_cast<const ast::IntegerLiteral*>(n)->token;
    case ast::NodeKind::FloatLiteral:        return static_cast<const ast::FloatLiteral*>(n)->token;
    case ast::NodeKind::StringLiteral:       return static_cast<const ast::StringLiteral*>(n)->token;
    case ast::NodeKind::BooleanLiteral:      return static_cast<const ast::BooleanLiteral*>(n)->token;
    case ast::NodeKind::NullLiteral:         return static_cast<const ast::NullLiteral*>(n)->token;
    case ast::NodeKind::ListLiteral:         return static_cast<const ast::ListLiteral*>(n)->token;
    case ast::NodeKind::MapLiteral:          return static_cast<const ast::MapLiteral*>(n)->token;
    case ast::NodeKind::PrefixExpression:    return static_cast<const ast::PrefixExpression*>(n)->token;
    case ast::NodeKind::InfixExpression:     return static_cast<const ast::InfixExpression*>(n)->token;
    case ast::NodeKind::CallExpression:      return static_cast<const ast::CallExpression*>(n)->token;
    case ast::NodeKind::IndexExpression:     return static_cast<const ast::IndexExpression*>(n)->token;
    case ast::NodeKind::DotExpression:       return static_cast<const ast::DotExpression*>(n)->token;
    case ast::NodeKind::AssignExpression:    return static_cast<const ast::AssignExpression*>(n)->token;
    case ast::NodeKind::StreamExpression:    return static_cast<const ast::StreamExpression*>(n)->token;
    case ast::NodeKind::PipeExpression:      return static_cast<const ast::PipeExpression*>(n)->token;
    case ast::NodeKind::RangeLiteral:        return static_cast<const ast::RangeLiteral*>(n)->token;
    case ast::NodeKind::StructInstantiation: return static_cast<const ast::StructInstantiation*>(n)->token;
    case ast::NodeKind::ErrExpression:       return static_cast<const ast::ErrExpression*>(n)->token;
    case ast::NodeKind::LambdaExpression:    return static_cast<const ast::LambdaExpression*>(n)->token;
    case ast::NodeKind::AwaitExpression:     return static_cast<const ast::AwaitExpression*>(n)->token;
    case ast::NodeKind::TimeoutExpression:   return static_cast<const ast::TimeoutExpression*>(n)->token;
    case ast::NodeKind::ConsoleLiteral:      return static_cast<const ast::ConsoleLiteral*>(n)->token;
    case ast::NodeKind::BreakStatement:      return static_cast<const ast::BreakStatement*>(n)->token;
    case ast::NodeKind::ContinueStatement:   return static_cast<const ast::ContinueStatement*>(n)->token;
    case ast::NodeKind::ReturnStatement:     return static_cast<const ast::ReturnStatement*>(n)->token;
    case ast::NodeKind::ThrowStatement:      return static_cast<const ast::ThrowStatement*>(n)->token;
    case ast::NodeKind::MatchStatement:      return static_cast<const ast::MatchStatement*>(n)->token;
    case ast::NodeKind::ForStatement:        return static_cast<const ast::ForStatement*>(n)->token;
    case ast::NodeKind::ForEachStatement:    return static_cast<const ast::ForEachStatement*>(n)->token;
    default:                                 return token::Token{token::IDENT, n->tokenLiteral(), 1, 1};
    }
}

bool isEscapeHatch(const TypePtr& t) {
    return !t || t == getInvalid() || t == getJSON() || t == getAny();
}

TypePtr unwrapRefType(const TypePtr& t) {
    if (auto* r = dynamic_cast<RefType*>(t.get())) return r->inner();
    return t;
}

bool isUnsignedIntType(const TypePtr& t) {
    return t == getU8() || t == getU16() || t == getU32() || t == getU64();
}

bool literalFitsIntType(int64_t val, const TypePtr& targetT) {
    if (targetT == getU8())  return val >= 0 && val <= 0xFFLL;
    if (targetT == getU16()) return val >= 0 && val <= 0xFFFFLL;
    if (targetT == getU32()) return val >= 0 && val <= 0xFFFFFFFFLL;
    if (targetT == getU64()) return val >= 0;
    if (targetT == getI8())  return val >= -128 && val <= 127;
    if (targetT == getI16()) return val >= -32768 && val <= 32767;
    if (targetT == getI32()) return val >= -2147483648LL && val <= 2147483647LL;
    if (targetT == getI64() || targetT == getInt()) return true;
    return false;
}

bool integerLiteralValue(const ast::ExpressionPtr& expr, int64_t& value) {
    if (auto literal = std::dynamic_pointer_cast<ast::IntegerLiteral>(expr)) {
        value = literal->value;
        return true;
    }
    auto prefix = std::dynamic_pointer_cast<ast::PrefixExpression>(expr);
    if (!prefix || (prefix->op != "+" && prefix->op != "-")) return false;
    auto literal = std::dynamic_pointer_cast<ast::IntegerLiteral>(prefix->right);
    if (!literal) return false;
    value = literal->value;
    if (prefix->op == "-") {
        if (value == std::numeric_limits<int64_t>::min()) return false;
        value = -value;
    }
    return true;
}

bool isMutableLvalueExpr(const ast::ExpressionPtr& e, const std::shared_ptr<Scope>& sc,
                         const Checker* chk, std::string& errOut) {
    if (!e || !sc) {
        errOut = "cannot bind reference to rvalue";
        return false;
    }
    if (auto id = std::dynamic_pointer_cast<ast::Identifier>(e)) {
        auto [sym, t] = sc->lookup(id->value);
        (void)t;
        if (!sym) {
            errOut = "undefined variable '" + id->value + "'";
            return false;
        }
        if (sym->isConst) {
            errOut = "cannot bind mutable reference to const '" + id->value + "'";
            return false;
        }
        if (sym->kind == SymKind::Func || sym->kind == SymKind::Module ||
            sym->kind == SymKind::Struct || sym->kind == SymKind::Class ||
            sym->kind == SymKind::Enum || sym->kind == SymKind::Interface ||
            sym->kind == SymKind::Builtin) {
            errOut = "cannot bind reference to non-variable '" + id->value + "'";
            return false;
        }
        return true;
    }
    if (auto dot = std::dynamic_pointer_cast<ast::DotExpression>(e)) {
        // Сначала проверяем, что сам объект слева — изменяемый lvalue (не rvalue и не const!)
        if (!isMutableLvalueExpr(dot->left, sc, chk, errOut)) {
            return false;
        }
        TypePtr leftT = chk ? unwrapRefType(chk->typeOf(dot->left)) : nullptr;
        if (auto* st = dynamic_cast<StructType*>(leftT.get())) {
            auto f = st->lookupField(dot->field);
            if (f && f->isConst) {
                errOut = "cannot bind mutable reference to const field '" + dot->field + "'";
                return false;
            }
        }
        return true;
    }
    if (auto idx = std::dynamic_pointer_cast<ast::IndexExpression>(e)) {
        TypePtr leftT = chk ? unwrapRefType(chk->typeOf(idx->left)) : nullptr;
        if (leftT == getString()) {
            errOut = "cannot bind reference to string character";
            return false;
        }
        // list[T] передаётся по ссылке на буфер в куче, поэтому xs[i] валиден даже для параметра-списка,
        // но запрещаем индексацию временного литерала `[1, 2, 3][0]` или rvalue-вызова `make_list()[0]`!
        if (std::dynamic_pointer_cast<ast::ListLiteral>(idx->left) ||
            std::dynamic_pointer_cast<ast::MapLiteral>(idx->left)) {
            errOut = "cannot bind reference to element of temporary literal";
            return false;
        }
        if (auto callLeft = std::dynamic_pointer_cast<ast::CallExpression>(idx->left)) {
            TypePtr callRet = chk ? chk->typeOf(idx->left) : nullptr;
            if (!std::dynamic_pointer_cast<RefType>(callRet)) {
                errOut = "cannot bind reference to element of temporary call result";
                return false;
            }
        }
        return isMutableLvalueExpr(idx->left, sc, chk, errOut);
    }
    if (auto call = std::dynamic_pointer_cast<ast::CallExpression>(e)) {
        TypePtr callRet = chk ? chk->typeOf(e) : nullptr;
        if (std::dynamic_pointer_cast<RefType>(callRet)) {
            return true; // вызов функции, возвращающей T&, сам является lvalue!
        }
    }
    errOut = "cannot bind reference to temporary or rvalue";
    return false;
}

// Проверка безопасности возврата ссылки T& из функции (защита от висячих ссылок на локальный стек)
bool isSafeRefReturnExpr(const ast::ExpressionPtr& e, const std::shared_ptr<Scope>& sc,
                         const Checker* chk, std::string& errOut) {
    if (!e || !sc) {
        errOut = "cannot return reference to temporary";
        return false;
    }
    if (auto id = std::dynamic_pointer_cast<ast::Identifier>(e)) {
        auto [sym, t] = sc->lookup(id->value);
        if (!sym) return false;
        if (sym->isGlobal) return true; // глобальная переменная живёт вечно
        if (sym->kind == SymKind::Param) {
            // Параметр можно вернуть по ссылке только если он сам передан как T& (или ссылочный контейнер list/map)
            if (std::dynamic_pointer_cast<RefType>(sym->declared) ||
                std::dynamic_pointer_cast<ListType>(unwrapRefType(sym->declared)) ||
                std::dynamic_pointer_cast<MapType>(unwrapRefType(sym->declared))) {
                return true;
            }
            errOut = "cannot return reference to by-value parameter '" + id->value + "' (would dangle after return)";
            return false;
        }
        // Если это локальная переменная типа T& (например, `r: int& = param.field; return r`), она ссылается наружу — безопасно!
        if (std::dynamic_pointer_cast<RefType>(sym->declared)) {
            return true;
        }
        errOut = "cannot return reference to local variable '" + id->value + "' (dangling stack reference)";
        return false;
    }
    if (auto dot = std::dynamic_pointer_cast<ast::DotExpression>(e)) {
        return isSafeRefReturnExpr(dot->left, sc, chk, errOut);
    }
    if (auto idx = std::dynamic_pointer_cast<ast::IndexExpression>(e)) {
        // Элемент списка/мапы живёт в куче, если сам список пришёл из параметра или глобальной переменной
        return isSafeRefReturnExpr(idx->left, sc, chk, errOut);
    }
    if (auto call = std::dynamic_pointer_cast<ast::CallExpression>(e)) {
        TypePtr callRet = chk ? chk->typeOf(e) : nullptr;
        if (std::dynamic_pointer_cast<RefType>(callRet)) {
            return true;
        }
    }
    errOut = "cannot return reference to temporary expression";
    return false;
}

bool inferTypeParams(const TypePtr& paramT, const TypePtr& argT,
                     const std::unordered_set<std::string>& tpNames,
                     std::unordered_map<std::string, TypePtr>& inferred) {
    if (!paramT || !argT) return true;
    if (auto tp = std::dynamic_pointer_cast<TypeParam>(paramT)) {
        if (tpNames.count(tp->name())) {
            auto it = inferred.find(tp->name());
            if (it == inferred.end()) {
                inferred[tp->name()] = argT;
                return true;
            }
            if (assignable(it->second, argT)) return true;
            if (assignable(argT, it->second)) {
                it->second = argT;
                return true;
            }
            return false;
        }
    }
    if (auto pr = std::dynamic_pointer_cast<RefType>(paramT)) {
        return inferTypeParams(pr->inner(), unwrapRefType(argT), tpNames, inferred);
    }
    if (auto pl = std::dynamic_pointer_cast<ListType>(paramT)) {
        if (auto al = std::dynamic_pointer_cast<ListType>(argT)) {
            return inferTypeParams(pl->elem(), al->elem(), tpNames, inferred);
        }
    }
    if (auto pfut = std::dynamic_pointer_cast<FutureType>(paramT)) {
        if (auto afut = std::dynamic_pointer_cast<FutureType>(argT)) {
            return inferTypeParams(pfut->elem(), afut->elem(), tpNames, inferred);
        }
    }
    if (auto pm = std::dynamic_pointer_cast<MapType>(paramT)) {
        if (auto am = std::dynamic_pointer_cast<MapType>(argT)) {
            return inferTypeParams(pm->key(), am->key(), tpNames, inferred) &&
                   inferTypeParams(pm->val(), am->val(), tpNames, inferred);
        }
    }
    if (auto pf = std::dynamic_pointer_cast<FuncType>(paramT)) {
        if (auto af = std::dynamic_pointer_cast<FuncType>(argT)) {
            if (pf->params.size() == af->params.size()) {
                bool ok = inferTypeParams(pf->ret, af->ret, tpNames, inferred);
                for (size_t i = 0; i < pf->params.size(); ++i) {
                    ok = ok && inferTypeParams(pf->params[i].type, af->params[i].type, tpNames, inferred);
                }
                return ok;
            }
        }
    }
    return true;
}


bool blockReturnsGuaranteed(const std::shared_ptr<ast::BlockStatement>& blk);

bool stmtReturnsGuaranteed(const ast::StatementPtr& s) {
    if (!s) return false;
    if (std::dynamic_pointer_cast<ast::ReturnStatement>(s)) return true;
    if (std::dynamic_pointer_cast<ast::ThrowStatement>(s)) return true;
    if (auto blk = std::dynamic_pointer_cast<ast::BlockStatement>(s)) {
        return blockReturnsGuaranteed(blk);
    }
    if (auto ifs = std::dynamic_pointer_cast<ast::IfStatement>(s)) {
        if (!ifs->elseBlock) return false;
        if (!blockReturnsGuaranteed(ifs->consequence)) return false;
        for (const auto& alt : ifs->alternatives) {
            if (!blockReturnsGuaranteed(alt->body)) return false;
        }
        return blockReturnsGuaranteed(ifs->elseBlock);
    }
    return false;
}

bool blockReturnsGuaranteed(const std::shared_ptr<ast::BlockStatement>& blk) {
    if (!blk) return false;
    for (const auto& st : blk->statements) {
        if (stmtReturnsGuaranteed(st)) return true;
    }
    return false;
}

TypePtr stripNullType(const TypePtr& t) {
    if (auto un = std::dynamic_pointer_cast<UnionType>(t)) {
        std::vector<TypePtr> rem;
        for (const auto& m : un->types) {
            if (m != getNull()) rem.push_back(m);
        }
        return rem.empty() ? t : newUnion(rem);
    }
    return t;
}

void collectNullChecks(const ast::ExpressionPtr& cond,
                       std::vector<std::string>& nonNullVars,
                       std::vector<std::string>& nullVars) {
    auto inf = std::dynamic_pointer_cast<ast::InfixExpression>(cond);
    if (!inf) return;
    if (inf->op == "and") {
        collectNullChecks(inf->left, nonNullVars, nullVars);
        collectNullChecks(inf->right, nonNullVars, nullVars);
        return;
    }
    if (inf->op == "!=" || inf->op == "!==" || inf->op == "==" || inf->op == "===") {
        std::shared_ptr<ast::Identifier> varId;
        if (std::dynamic_pointer_cast<ast::NullLiteral>(inf->right)) {
            varId = std::dynamic_pointer_cast<ast::Identifier>(inf->left);
        } else if (std::dynamic_pointer_cast<ast::NullLiteral>(inf->left)) {
            varId = std::dynamic_pointer_cast<ast::Identifier>(inf->right);
        }
        if (varId) {
            if (inf->op == "!=" || inf->op == "!==") nonNullVars.push_back(varId->value);
            else nullVars.push_back(varId->value);
        }
    }
}

} // namespace

std::pair<std::shared_ptr<Symbol>, TypePtr> Scope::lookup(const std::string& name) {
    for (Scope* sc = this; sc != nullptr; sc = sc->outer_.get()) {
        if (sc->narrowed) {
            auto itNarrow = sc->narrowed->find(name);
            if (itNarrow != sc->narrowed->end()) {
                auto sym = sc->lookupLocalChain(name);
                if (sym) return {sym, itNarrow->second};
            }
        }
        auto itSym = sc->syms.find(name);
        if (itSym != sc->syms.end()) {
            return {itSym->second, itSym->second->typ};
        }
    }
    return {nullptr, nullptr};
}

std::shared_ptr<Symbol> Scope::lookupLocalChain(const std::string& name) {
    for (Scope* sc = this; sc != nullptr; sc = sc->outer_.get()) {
        auto it = sc->syms.find(name);
        if (it != sc->syms.end()) return it->second;
    }
    return nullptr;
}

void Scope::clearNarrow(const std::string& name) {
    for (Scope* sc = this; sc != nullptr; sc = sc->outer_.get()) {
        if (sc->narrowed) sc->narrowed->erase(name);
        if (sc->syms.find(name) != sc->syms.end()) return;
    }
}

std::vector<std::string> Scope::names() const {
    std::vector<std::string> out;
    for (const Scope* sc = this; sc != nullptr; sc = sc->outer_.get()) {
        for (const auto& pair : sc->syms) {
            out.push_back(pair.first);
        }
    }
    return out;
}

Checker::Checker(std::string filename, std::string source)
    : filename_(std::move(filename)), source_(std::move(source)) {
    global_ = std::make_shared<Scope>();
}

TypePtr Checker::typeOf(const ast::ExpressionPtr& e) const {
    if (!e) return nullptr;
    auto it = types_.find(e.get());
    if (it != types_.end()) return it->second;
    return nullptr;
}

void Checker::addError(const token::Token& tok, const std::string& msg, const std::string& suggestion) {
    int length = static_cast<int>(tok.literal.length());
    if (length <= 0) length = 1;
    auto err = std::make_shared<diag::SyntaxError>();
    err->filename = filename_;
    err->line = tok.line;
    err->column = tok.column;
    err->message = msg;
    err->token = tok.literal;
    err->length = length;
    err->suggestion = suggestion;
    errors_.push_back(err);
}

attr::Attributes Checker::validateDeclAttributes(
    const std::vector<std::shared_ptr<ast::Decorator>>& decorators,
    attr::TargetKind target,
    const std::string& symbolName) {
    if (decorators.empty()) return {};
    std::vector<attr::AttrDiagnostic> diags;
    auto attrs = attr::extractAttributes(decorators, target, diags);
    for (const auto& d : diags) {
        addError(d.token, d.message, d.suggestion);
    }
    if (attrs.deprecated && !symbolName.empty()) {
        deprecatedSymbols_[symbolName] = attrs.deprecatedMsg;
    }
    return attrs;
}


void Checker::initGlobal() {
    registerType("int", getInt());
    registerType("float", getFloat());
    registerType("string", getString());
    registerType("bool", getBool());
    registerType("null", getNull());
    registerType("void", getVoid());
    registerType("blob", getBlob());
    registerType("secret", getSecret());
    registerType("json", getJSON());
    registerType("error", getErrorType());
    registerType("FileHandle", getFileHandleType());

    // Register built-in functions
    for (const auto& pair : globalBuiltins()) {
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Builtin;
        sym->typ = pair.second;
        sym->declared = pair.second;
        global_->syms[pair.first] = sym;
    }

    // Register built-in functions that have dynamic/polymorphic signatures
    for (const auto& name : {"len", "keys", "values", "push", "append", "pop", "range", "list"}) {
        auto dynFunc = std::make_shared<FuncType>();
        dynFunc->dynamic = true;
        dynFunc->ret = getJSON();
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Builtin;
        sym->typ = dynFunc;
        sym->declared = dynFunc;
        global_->syms[name] = sym;
    }

    // Register dunder constants
    for (const auto& pair : dunder::registry()) {
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Var;
        sym->typ = parseType(pair.second.type);
        sym->declared = sym->typ;
        sym->isConst = true;
        global_->syms[pair.first] = sym;
    }

    // Register std module
    auto stdMod = stdNamespace();
    auto symStd = std::make_shared<Symbol>();
    symStd->kind = SymKind::Module;
    symStd->typ = stdMod;
    symStd->declared = stdMod;
    global_->syms["std"] = symStd;
}

void Checker::registerType(const std::string& name, const TypePtr& t) {
    userTypes_[name] = t;
    if (auto s = std::dynamic_pointer_cast<StructType>(t)) {
        structs_[name] = s;
    }
}

TypePtr Checker::resolve(const std::shared_ptr<ast::TypeAnnotation>& annot,
                           const std::unordered_map<std::string, TypePtr>* extraTypes) {
    if (!annot) return getInvalid();
    std::unordered_map<std::string, TypePtr> merged;
    const std::unordered_map<std::string, TypePtr>* lookupMap = &userTypes_;
    if (extraTypes && !extraTypes->empty()) {
        merged = userTypes_;
        for (const auto& kv : *extraTypes) {
            merged[kv.first] = kv.second;
        }
        lookupMap = &merged;
    }
    std::vector<TypePtr> ts;
    for (const auto& typeStr : annot->types) {
        ts.push_back(parseType(typeStr, lookupMap));
    }
    return newUnion(ts);
}

void Checker::hoist(const std::vector<ast::StatementPtr>& statements, const std::shared_ptr<Scope>& sc) {
    // Pass 1a: hoist all named type declarations (struct, class, interface, enum)
    // before resolving function signatures so appended/imported types are always visible.
    for (const auto& s : statements) {
        if (!s) continue;
        if (auto sd = std::dynamic_pointer_cast<ast::StructDeclaration>(s)) {
            if (hoistedStructs_.insert(sd.get()).second) {
                auto structType = std::make_shared<StructType>();
                structType->name = sd->name;
                registerType(sd->name, structType);

                auto sym = std::make_shared<Symbol>();
                sym->kind = SymKind::Struct;
                sym->typ = structType;
                sym->declared = structType;
                sc->syms[sd->name] = sym;
            }
        } else if (auto cd = std::dynamic_pointer_cast<ast::ClassDeclaration>(s)) {
            if (hoistedClasses_.insert(cd.get()).second) {
                auto classType = std::make_shared<StructType>();
                classType->name = cd->name;
                classType->isClass = true;
                registerType(cd->name, classType);

                auto sym = std::make_shared<Symbol>();
                sym->kind = SymKind::Class;
                sym->typ = classType;
                sym->declared = classType;
                sc->syms[cd->name] = sym;
            }
        } else if (auto id = std::dynamic_pointer_cast<ast::InterfaceDeclaration>(s)) {
            if (hoistedInterfaces_.insert(id.get()).second) {
                auto ifaceType = std::make_shared<InterfaceType>();
                ifaceType->name = id->name;
                registerType(id->name, ifaceType);

                auto sym = std::make_shared<Symbol>();
                sym->kind = SymKind::Interface;
                sym->typ = ifaceType;
                sym->declared = ifaceType;
                sc->syms[id->name] = sym;
            }
        } else if (auto ed = std::dynamic_pointer_cast<ast::EnumDeclaration>(s)) {
            auto enumType = std::make_shared<EnumType>();
            enumType->name = ed->name;
            for (const auto& v : ed->variants) {
                enumType->variants[v->name] = enumType;
            }
            registerType(ed->name, enumType);
            auto sym = std::make_shared<Symbol>();
            sym->kind = SymKind::Enum;
            sym->typ = enumType;
            sym->declared = enumType;
            sc->syms[ed->name] = sym;
        }
    }

    // Pass 1b: hoist function signatures now that all named types exist
    for (const auto& s : statements) {
        if (!s) continue;
        if (auto fn = std::dynamic_pointer_cast<ast::FuncDeclaration>(s)) {
            if (!hoistedFuncs_.insert(fn.get()).second) continue;
            auto sig = funcSig(fn, sc);
            if (!fn->moduleName.empty() && !fn->isDestructor && !fn->isOperator) {
                std::shared_ptr<ModuleType> modT;
                auto itModSym = sc->syms.find(fn->moduleName);
                if (itModSym != sc->syms.end() && itModSym->second) {
                    modT = std::dynamic_pointer_cast<ModuleType>(itModSym->second->typ);
                }
                if (!modT) {
                    auto modCopy = std::make_shared<ModuleType>();
                    modCopy->name = fn->moduleName;
                    if (auto builtinMod = moduleByName(fn->moduleName)) {
                        modCopy->members = builtinMod->members;
                    }
                    auto modSym = std::make_shared<Symbol>();
                    modSym->kind = SymKind::Module;
                    modSym->typ = modCopy;
                    modSym->declared = modCopy;
                    sc->syms[fn->moduleName] = modSym;
                    modT = modCopy;
                }
                modT->members[fn->name] = sig;
            }
            std::string symName = fn->name;
            if (fn->isDestructor) {
                symName = "~" + fn->name;
            } else if (fn->isOperator) {
                symName = "__op_" + fn->name;
            }
            auto itExisting = sc->syms.find(symName);
            if (itExisting != sc->syms.end() && itExisting->second && itExisting->second->kind == SymKind::Module) {
                continue;
            }
            if (itExisting != sc->syms.end() && itExisting->second && itExisting->second->kind == SymKind::Func) {
                auto fSig = std::dynamic_pointer_cast<FuncType>(sig);
                if (fSig) {
                    if (auto prevOv = std::dynamic_pointer_cast<Overloads>(itExisting->second->typ)) {
                        prevOv->sigs.push_back(fSig);
                    } else if (auto prevFn = std::dynamic_pointer_cast<FuncType>(itExisting->second->typ)) {
                        auto ov = std::make_shared<Overloads>();
                        ov->sigs.push_back(prevFn);
                        ov->sigs.push_back(fSig);
                        itExisting->second->typ = ov;
                        itExisting->second->declared = ov;
                    }
                    continue;
                }
            }
            auto sym = std::make_shared<Symbol>();
            sym->kind = SymKind::Func;
            sym->typ = sig;
            sym->declared = sig;
            sc->syms[symName] = sym;
        }
    }

    // Pass 2: populate fields, parents, interfaces, and class methods
    for (const auto& s : statements) {
        if (!s) continue;
        if (auto sd = std::dynamic_pointer_cast<ast::StructDeclaration>(s)) {
            addTypeFields(sd, sc);
        } else if (auto cd = std::dynamic_pointer_cast<ast::ClassDeclaration>(s)) {
            if (hoistedClassFields_.insert(cd.get()).second) {
                auto classType = structs_[cd->name];
                if (!cd->parent.empty()) {
                    if (cd->parent == cd->name) {
                        addError(cd->parentToken.literal.empty() ? cd->token : cd->parentToken,
                                 "class '" + cd->name + "' cannot inherit from itself",
                                 "specify a different parent class");
                    } else {
                        auto itP = structs_.find(cd->parent);
                        if (itP == structs_.end() || !itP->second->isClass) {
                            addError(cd->parentToken.literal.empty() ? cd->token : cd->parentToken,
                                     "unknown parent class '" + cd->parent + "'",
                                     "declare parent class before or in the same scope");
                        } else {
                            classType->parent = itP->second;
                            if (itP->second->inherits(classType)) {
                                addError(cd->parentToken.literal.empty() ? cd->token : cd->parentToken,
                                         "cyclic inheritance involving '" + cd->name + "'",
                                         "break the inheritance cycle");
                                classType->parent = nullptr;
                            }
                        }
                    }
                }
                classType->fields.clear();
                for (const auto& f : cd->fields) {
                    Field field;
                    field.name = f->name;
                    field.type = f->typeAnnotation ? resolve(f->typeAnnotation) : getAny();
                    field.hasDefault = (f->defaultValue != nullptr);
                    field.visibility = f->visibility;
                    field.isConst = f->isConst;
                    field.owner = classType;
                    classType->fields.push_back(field);
                }
                addClassMethods(cd, sc);
            }
        } else if (auto id = std::dynamic_pointer_cast<ast::InterfaceDeclaration>(s)) {
            auto itIface = userTypes_.find(id->name);
            if (itIface != userTypes_.end()) {
                if (auto iface = std::dynamic_pointer_cast<InterfaceType>(itIface->second)) {
                    iface->methods.clear();
                    for (const auto& ms : id->methods) {
                        if (!ms) continue;
                        auto ft = std::make_shared<FuncType>();
                        ft->ret = ms->returnType ? resolve(ms->returnType) : getVoid();
                        for (const auto& p : ms->params) {
                            Param param;
                            param.name = p->name;
                            param.type = p->typeAnnotation ? resolve(p->typeAnnotation) : getAny();
                            param.optional = (p->defaultValue != nullptr);
                            ft->params.push_back(param);
                        }
                        iface->methods[ms->name] = ft;
                    }
                }
            }
        } else if (auto fn = std::dynamic_pointer_cast<ast::FuncDeclaration>(s)) {
            if (fn->isDestructor && structs_.find(fn->name) == structs_.end()) {
                addError(fn->token, "destructor '~" + fn->name + "' has no matching struct or class",
                         "declare 'struct " + fn->name + "' or 'class " + fn->name + "'");
            }
        }
    }
}

void Checker::addTypeFields(const std::shared_ptr<ast::StructDeclaration>& decl, const std::shared_ptr<Scope>&) {
    auto structType = structs_[decl->name];
    if (!structType) return;
    structType->fields.clear();
    for (const auto& f : decl->fields) {
        Field field;
        field.name = f->name;
        field.type = f->typeAnnotation ? resolve(f->typeAnnotation) : getAny();
        field.hasDefault = (f->defaultValue != nullptr);
        field.visibility = f->visibility;
        field.isConst = f->isConst;
        field.owner = structType;
        structType->fields.push_back(field);
    }
}

void Checker::addClassMethods(const std::shared_ptr<ast::ClassDeclaration>& decl, const std::shared_ptr<Scope>& sc) {
    auto classType = structs_[decl->name];
    if (!classType) return;
    for (const auto& m : decl->methods) {
        if (!m || !m->func) continue;
        auto sig = funcSig(m->func, sc);
        if (auto fSig = std::dynamic_pointer_cast<FuncType>(sig)) {
            auto method = std::make_shared<Method>();
            method->name = m->func->name;
            method->signature = fSig;
            method->visibility = m->visibility;
            method->owner = classType;
            classType->methods[m->func->name] = method;
        }
    }
}

TypePtr Checker::funcSig(const std::shared_ptr<ast::FuncDeclaration>& fn, const std::shared_ptr<Scope>&) {
    std::unordered_map<std::string, TypePtr> tpMap;
    for (const auto& tp : fn->typeParams) {
        tpMap[tp] = std::make_shared<TypeParam>(tp);
    }
    auto f = std::make_shared<FuncType>();
    f->typeParams = fn->typeParams;
    f->isAsync = fn->isAsync;
    f->ret = fn->returnType ? resolve(fn->returnType, &tpMap) : getVoid();
    for (const auto& p : fn->params) {
        Param param;
        param.name = p->name;
        param.type = p->typeAnnotation ? resolve(p->typeAnnotation, &tpMap) : getAny();
        param.optional = (p->defaultValue != nullptr);
        f->params.push_back(param);
    }
    return f;
}

std::vector<std::shared_ptr<diag::SyntaxError>> Checker::check(const std::shared_ptr<ast::Program>& program) {
    if (program) {
        currentProgram_ = program;
        activeExternLibs_.clear();
        for (const auto& s : program->statements) {
            if (auto extDir = std::dynamic_pointer_cast<ast::ExternDirectiveStatement>(s)) {
                if (!extDir->libraryName.empty()) {
                    activeExternLibs_.push_back(extDir->libraryName);
                }
            }
        }
        types_.reserve(program->statements.size() * 8 + 256);
        global_->syms.reserve(program->statements.size() + 128);
    }
    initGlobal();
    hoist(program->statements, global_);
    stmts(program->statements, global_);
    for (auto& d : synthesizedDecls_) {
        program->statements.push_back(std::move(d));
    }
    synthesizedDecls_.clear();
    return errors_;
}

void Checker::stmts(const std::vector<ast::StatementPtr>& statements, const std::shared_ptr<Scope>& sc) {
    for (size_t i = 0; i < statements.size(); ++i) {
        if (auto extDir = std::dynamic_pointer_cast<ast::ExternDirectiveStatement>(statements[i])) {
            if (extDir->singleLine && i + 1 < statements.size()) {
                auto saved = activeExternLibs_;
                if (!extDir->libraryName.empty()) activeExternLibs_.push_back(extDir->libraryName);
                stmt(statements[i + 1], sc);
                activeExternLibs_ = std::move(saved);
                ++i;
                continue;
            }
        }
        stmt(statements[i], sc);
    }
}

void Checker::block(const std::shared_ptr<ast::BlockStatement>& b, const std::shared_ptr<Scope>& sc) {
    if (!b) return;
    auto inner = std::make_shared<Scope>(sc);
    hoist(b->statements, inner);
    stmts(b->statements, inner);
}

void Checker::condition(const ast::ExpressionPtr& cond, const std::shared_ptr<Scope>& sc) {
    if (!cond) return;
    auto t = fit(cond, getBool(), sc);
    if (t != getBool() && !isEscapeHatch(t)) {
        addError(tokenOf(cond.get()),
                 "condition must be bool, got " + t->toString(), "use a boolean expression");
    }
}

void Checker::stmt(const ast::StatementPtr& s, const std::shared_ptr<Scope>& sc) {
    if (!s) return;
    switch (s->kind) {
    case ast::NodeKind::VarDeclaration: {
        auto vd = std::static_pointer_cast<ast::VarDeclaration>(s);
        validateDeclAttributes(vd->decorators, attr::TargetKind::Variable, vd->name ? vd->name->value : "");
        varDecl(vd, sc);
        break;
    }

    case ast::NodeKind::ExpressionStatement: 
        expr(static_cast<const ast::ExpressionStatement*>(s.get())->expression, sc);
        break;

    case ast::NodeKind::IfStatement: {
        auto ifStmt = std::static_pointer_cast<ast::IfStatement>(s);
        condition(ifStmt->condition, sc);
        auto thenScope = std::make_shared<Scope>(sc);
        auto elseScope = std::make_shared<Scope>(sc);

        std::vector<std::string> nonNullVars, nullVars;
        collectNullChecks(ifStmt->condition, nonNullVars, nullVars);
        for (const auto& name : nonNullVars) {
            auto [sym, curT] = sc->lookup(name);
            if (!thenScope->narrowed) thenScope->narrowed = std::make_unique<std::unordered_map<std::string, TypePtr>>();
            (*thenScope->narrowed)[name] = stripNullType(curT);
        }
        for (const auto& name : nullVars) {
            auto [sym, curT] = sc->lookup(name);
            if (!elseScope->narrowed) elseScope->narrowed = std::make_unique<std::unordered_map<std::string, TypePtr>>();
            (*elseScope->narrowed)[name] = stripNullType(curT);
        }

        block(ifStmt->consequence, thenScope);
        for (const auto& alt : ifStmt->alternatives) {
            if (alt) {
                condition(alt->condition, sc);
                auto altScope = std::make_shared<Scope>(sc);
                std::vector<std::string> altNonNull, altNull;
                collectNullChecks(alt->condition, altNonNull, altNull);
                for (const auto& name : altNonNull) {
                    auto [sym, curT] = sc->lookup(name);
                    if (!altScope->narrowed) altScope->narrowed = std::make_unique<std::unordered_map<std::string, TypePtr>>();
                    (*altScope->narrowed)[name] = stripNullType(curT);
                }
                block(alt->body, altScope);
            }
        }
        if (ifStmt->elseBlock) block(ifStmt->elseBlock, elseScope);

        if (!ifStmt->elseBlock && ifStmt->alternatives.empty() && blockReturnsGuaranteed(ifStmt->consequence)) {
            for (const auto& name : nullVars) {
                auto [sym, curT] = sc->lookup(name);
                if (!sc->narrowed) sc->narrowed = std::make_unique<std::unordered_map<std::string, TypePtr>>();
                (*sc->narrowed)[name] = stripNullType(curT);
            }
        }
        break;
    }

    case ast::NodeKind::WhileStatement: {
        auto wh = std::static_pointer_cast<ast::WhileStatement>(s);
        condition(wh->condition, sc);
        loop_++;
        block(wh->body, sc);
        loop_--;
        break;
    }

    case ast::NodeKind::LoopStatement: {
        auto lp = std::static_pointer_cast<ast::LoopStatement>(s);
        loop_++;
        block(lp->body, sc);
        loop_--;
        break;
    }

    case ast::NodeKind::ForStatement: {
        auto fs = std::static_pointer_cast<ast::ForStatement>(s);
        auto iterT = expr(fs->iterable, sc);
        auto inner = std::make_shared<Scope>(sc);
        TypePtr elemT = getAny();
        if (auto lt = std::dynamic_pointer_cast<ListType>(iterT)) {
            elemT = lt->elem();
        } else if (iterT == getString()) {
            elemT = getString();
        } else if (auto mt = std::dynamic_pointer_cast<MapType>(iterT)) {
            elemT = mt->key();
        } else if (!isEscapeHatch(iterT)) {
            addError(tokenOf(fs->iterable.get()),
                     "cannot iterate over non-iterable type " + iterT->toString(),
                     "use a list, range, map, or string");
            elemT = getInvalid();
        }
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Var;
        sym->typ = elemT;
        sym->declared = elemT;
        inner->syms[fs->variable] = sym;
        loop_++;
        block(fs->body, inner);
        loop_--;
        break;
    }

    case ast::NodeKind::ForEachStatement: {
        auto fe = std::static_pointer_cast<ast::ForEachStatement>(s);
        auto iterT = expr(fe->iterable, sc);
        auto inner = std::make_shared<Scope>(sc);
        TypePtr elemT = getAny();
        if (auto lt = std::dynamic_pointer_cast<ListType>(iterT)) {
            elemT = lt->elem();
        } else if (iterT == getString()) {
            elemT = getString();
        } else if (auto mt = std::dynamic_pointer_cast<MapType>(iterT)) {
            elemT = mt->key();
        } else if (!isEscapeHatch(iterT)) {
            addError(tokenOf(fe->iterable.get()),
                     "cannot iterate over non-iterable type " + iterT->toString(),
                     "use a list, range, map, or string");
            elemT = getInvalid();
        }
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Var;
        sym->typ = elemT;
        sym->declared = elemT;
        inner->syms[fe->variable] = sym;
        loop_++;
        block(fe->body, inner);
        loop_--;
        break;
    }

    case ast::NodeKind::BreakStatement: {
        auto br = std::static_pointer_cast<ast::BreakStatement>(s);
        if (loop_ <= 0) {
            addError(br->token, "'break' used outside of a loop", "move 'break' inside a loop");
        }
        break;
    }

    case ast::NodeKind::ContinueStatement: {
        auto ct = std::static_pointer_cast<ast::ContinueStatement>(s);
        if (loop_ <= 0) {
            addError(ct->token, "'continue' used outside of a loop", "move 'continue' inside a loop");
        }
        break;
    }

    case ast::NodeKind::MatchStatement: {
        auto ms = std::static_pointer_cast<ast::MatchStatement>(s);
        auto subjT = expr(ms->subject, sc);
        for (const auto& c : ms->cases) {
            if (!c) continue;
            if (c->pattern) {
                auto idPat = std::dynamic_pointer_cast<ast::Identifier>(c->pattern);
                if (!idPat || idPat->value != "_") {
                    auto patT = expr(c->pattern, sc);
                    if (!comparable(subjT, patT)) {
                        addError(tokenOf(c->pattern.get()),
                                 "match pattern of type " + patT->toString() +
                                 " is incompatible with subject type " + subjT->toString(),
                                 "use a matching pattern type");
                    }
                }
            }
            if (c->body) block(c->body, sc);
        }
        if (ms->defaultCase) block(ms->defaultCase, sc);
        break;
    }

    case ast::NodeKind::AssertStatement: {
        auto as = std::static_pointer_cast<ast::AssertStatement>(s);
        condition(as->condition, sc);
        break;
    }

    case ast::NodeKind::DeferStatement: {
        auto df = std::static_pointer_cast<ast::DeferStatement>(s);
        if (df->expression) expr(df->expression, sc);
        break;
    }

    case ast::NodeKind::ThrowStatement: {
        auto th = std::static_pointer_cast<ast::ThrowStatement>(s);
        if (!th->value) {
            addError(th->token, "'throw' requires a value", "provide an error or value to throw");
        } else {
            auto vt = expr(th->value, sc);
            if (vt == getVoid()) {
                addError(th->token, "cannot throw void expression", "throw a non-void value");
            }
        }
        break;
    }

    case ast::NodeKind::TryStatement: {
        auto tr = std::static_pointer_cast<ast::TryStatement>(s);
        if (tr->tryBody) {
            auto inner = std::make_shared<Scope>(sc);
            block(tr->tryBody, inner);
        }
        if (tr->catchBody) {
            auto inner = std::make_shared<Scope>(sc);
            if (!tr->catchParam.empty()) {
                auto sym = std::make_shared<Symbol>();
                sym->kind = SymKind::Var;
                if (!tr->catchType.empty()) {
                    sym->typ = parseType(tr->catchType, &userTypes_);
                    if (auto b = std::dynamic_pointer_cast<Basic>(sym->typ)) {
                        if (b->name() == tr->catchType &&
                            tr->catchType != "int" && tr->catchType != "float" &&
                            tr->catchType != "string" && tr->catchType != "bool" &&
                            tr->catchType != "blob" && tr->catchType != "secret" &&
                            tr->catchType != "json" && tr->catchType != "any" &&
                            tr->catchType != "null") {
                            addError(tr->token, "unknown catch type '" + tr->catchType + "'",
                                     "declare the type or remove the type annotation");
                            sym->typ = getInvalid();
                        }
                    }
                } else {
                    sym->typ = getAny();
                }
                sym->declared = sym->typ;
                inner->syms[tr->catchParam] = sym;
            }
            block(tr->catchBody, inner);
        }
        if (tr->finallyBody) block(tr->finallyBody, sc);
        break;
    }

    case ast::NodeKind::ReturnStatement: {
        auto ret = std::static_pointer_cast<ast::ReturnStatement>(s);
        if (!fn_) {
            if (ret->value) expr(ret->value, sc);
            addError(ret->token, "'return' outside of a function", "move 'return' inside a function body");
        } else if (fn_->ret == getVoid()) {
            TypePtr valT = ret->value ? expr(ret->value, sc) : getVoid();
            if (ret->value && valT != getVoid() && valT != getInvalid()) {
                addError(ret->token, "void function cannot return a value of type " + valT->toString(),
                         "remove the return value or add '-> " + valT->toString() + "' to the signature");
            }
        } else if (!ret->value) {
            if (!isEscapeHatch(fn_->ret)) {
                addError(ret->token, "missing return value in function returning " + fn_->ret->toString(),
                         "return a value of type " + fn_->ret->toString());
            }
        } else if (auto retRef = std::dynamic_pointer_cast<RefType>(fn_->ret)) {
            TypePtr valT = expr(ret->value, sc);
            std::string lvalErr, lifeErr;
            if (!isMutableLvalueExpr(ret->value, sc, this, lvalErr)) {
                addError(ret->token, lvalErr, "return a mutable lvalue matching " + fn_->ret->toString());
            } else if (!isSafeRefReturnExpr(ret->value, sc, this, lifeErr)) {
                addError(ret->token, lifeErr, "return a reference derived from a T& parameter or global");
            } else if (!assignable(retRef->inner(), valT) && !isEscapeHatch(valT)) {
                addError(ret->token, "cannot return reference of type " + fn_->ret->toString() +
                         " bound to " + valT->toString(), "types must match");
            }
        } else {
            TypePtr valT = fit(ret->value, fn_->ret, sc);
            if (!isEscapeHatch(fn_->ret) && !assignable(fn_->ret, valT) && fn_->ret->toString() != valT->toString()) {
                addError(ret->token, "cannot return " + valT->toString() + " from function returning " + fn_->ret->toString(),
                         "change the return value or the function return type");
            }
        }
        break;
    }

    case ast::NodeKind::UseStatement: {
        auto useStmt = std::static_pointer_cast<ast::UseStatement>(s);
        std::string modPath = useStmt->path;
        if (modPath.front() == '"' && modPath.back() == '"' && modPath.size() >= 2) {
            modPath = modPath.substr(1, modPath.size() - 2);
        }
        if (modPath.rfind("std.", 0) == 0) modPath = modPath.substr(4);
        auto mod = moduleByName(modPath);
        std::string bindAs = useStmt->alias.empty() ? mod::bindingName(useStmt->path) : useStmt->alias;
        auto itExisting = sc->syms.find(bindAs);
        if (itExisting != sc->syms.end() && itExisting->second &&
            std::dynamic_pointer_cast<ModuleType>(itExisting->second->typ)) {
            if (mod) {
                auto existingMod = std::dynamic_pointer_cast<ModuleType>(itExisting->second->typ);
                for (const auto& kv : mod->members) {
                    if (existingMod->members.find(kv.first) == existingMod->members.end()) {
                        existingMod->members[kv.first] = kv.second;
                    }
                }
            }
        } else {
            auto sym = std::make_shared<Symbol>();
            sym->kind = SymKind::Module;
            sym->typ = mod ? std::static_pointer_cast<Type>(mod) : std::static_pointer_cast<Type>(getJSON());
            sym->declared = sym->typ;
            sc->syms[bindAs] = sym;
        }

        if (!useStmt->symbols.empty()) {
            auto itMod = sc->syms.find(bindAs);
            auto modT = itMod != sc->syms.end() && itMod->second
                            ? std::dynamic_pointer_cast<ModuleType>(itMod->second->typ)
                            : nullptr;
            if (!modT && mod) modT = mod;
            for (const auto& memberName : useStmt->symbols) {
                if (!modT) {
                    addError(useStmt->token,
                             "cannot import symbol '" + memberName + "' from unknown module '" +
                                 useStmt->path + "'",
                             "check the module name");
                    continue;
                }
                auto itMember = modT->members.find(memberName);
                if (itMember == modT->members.end()) {
                    addError(useStmt->token,
                             "module \"" + modT->name + "\" has no member \"" + memberName + "\"",
                             "check spelling or import the whole module");
                    continue;
                }
                auto sym = std::make_shared<Symbol>();
                sym->kind = std::dynamic_pointer_cast<ModuleType>(itMember->second)
                                ? SymKind::Module
                                : (std::dynamic_pointer_cast<FuncType>(itMember->second) ||
                                   std::dynamic_pointer_cast<Overloads>(itMember->second))
                                      ? SymKind::Func
                                      : SymKind::Var;
                sym->typ = itMember->second;
                sym->declared = itMember->second;
                sc->syms[memberName] = sym;
            }
        }
        break;
    }

    case ast::NodeKind::StructDeclaration: {
        auto sd = std::static_pointer_cast<ast::StructDeclaration>(s);
        validateDeclAttributes(sd->decorators, attr::TargetKind::Struct, sd->name);
        auto st = structs_[sd->name];
        for (size_t i = 0; i < sd->fields.size(); ++i) {
            const auto& f = sd->fields[i];
            if (f && f->defaultValue) {
                auto dvT = expr(f->defaultValue, sc);
                if (st && i < st->fields.size() && !assignable(st->fields[i].type, dvT)) {
                    addError(f->token, "default value of type " + dvT->toString() +
                             " is not assignable to field '" + f->name + "' of type " +
                             st->fields[i].type->toString(), "fix the default value");
                }
            }
        }
        break;
    }

    case ast::NodeKind::ClassDeclaration: {
        auto cd = std::static_pointer_cast<ast::ClassDeclaration>(s);
        validateDeclAttributes(cd->decorators, attr::TargetKind::Class, cd->name);
        auto ct = structs_[cd->name];
        for (size_t i = 0; i < cd->fields.size(); ++i) {
            const auto& f = cd->fields[i];
            if (f && f->defaultValue) {
                auto dvT = expr(f->defaultValue, sc);
                if (ct && i < ct->fields.size() && !assignable(ct->fields[i].type, dvT)) {
                    addError(f->token, "default value of type " + dvT->toString() +
                             " is not assignable to field '" + f->name + "' of type " +
                             ct->fields[i].type->toString(), "fix the default value");
                }
            }
        }
        for (const auto& m : cd->methods) {
            if (m && m->func) {
                funcBody(m->func, sc, ct);
            }
        }
        break;
    }

    case ast::NodeKind::EnumDeclaration: {
        auto ed = std::static_pointer_cast<ast::EnumDeclaration>(s);
        for (const auto& v : ed->variants) {
            if (v && v->value) {
                auto vt = expr(v->value, sc);
                if (vt != getInt() && !isEscapeHatch(vt)) {
                    addError(v->token, "enum variant value must be int, got " + vt->toString(),
                             "use an integer constant");
                }
            }
        }
        break;
    }

    case ast::NodeKind::FuncDeclaration: {
        auto fn = std::static_pointer_cast<ast::FuncDeclaration>(s);
        validateDeclAttributes(fn->decorators, attr::TargetKind::Function, fn->name);
        funcBody(fn, sc, nullptr);
        break;
    }

    case ast::NodeKind::BlockStatement: {
        auto bs = std::static_pointer_cast<ast::BlockStatement>(s);
        block(bs, sc);
        break;
    }

    case ast::NodeKind::ThreadsStatement: {
        auto ts = std::static_pointer_cast<ast::ThreadsStatement>(s);
        if (ts->body) block(ts->body, sc);
        break;
    }

    case ast::NodeKind::WatchStatement: {
        auto ws = std::static_pointer_cast<ast::WatchStatement>(s);
        if (ws->target) expr(ws->target, sc);
        if (ws->handler) block(ws->handler, sc);
        break;
    }

    case ast::NodeKind::TestStatement: {
        auto testS = std::static_pointer_cast<ast::TestStatement>(s);
        if (testS->body) block(testS->body, sc);
        break;
    }

    case ast::NodeKind::MockStatement: {
        auto mockS = std::static_pointer_cast<ast::MockStatement>(s);
        if (mockS->target) expr(mockS->target, sc);
        if (mockS->body) block(mockS->body, sc);
        break;
    }

    case ast::NodeKind::BaStatement: {
        auto ba = std::static_pointer_cast<ast::BaStatement>(s);
        if (ba->body) block(ba->body, sc);
        break;
    }

    case ast::NodeKind::BaForStatement: {
        auto baf = std::static_pointer_cast<ast::BaForStatement>(s);
        if (baf->iterable) expr(baf->iterable, sc);
        auto inner = std::make_shared<Scope>(sc);
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Var;
        sym->typ = getAny();
        sym->declared = getAny();
        inner->syms[baf->variable] = sym;
        loop_++;
        if (baf->body) block(baf->body, inner);
        loop_--;
        break;
    }

    case ast::NodeKind::TxStatement: {
        auto tx = std::static_pointer_cast<ast::TxStatement>(s);
        if (tx->body) block(tx->body, sc);
        if (tx->rollback) block(tx->rollback, sc);
        break;
    }

    case ast::NodeKind::ExternDirectiveStatement: {
        auto extDir = std::static_pointer_cast<ast::ExternDirectiveStatement>(s);
        if (!extDir->libraryName.empty()) {
            activeExternLibs_.push_back(extDir->libraryName);
        }
        break;
    }

    default:
        break;
    }
}

static bool isCompileTimeExpr(const ast::Expression& e) {
    if (dynamic_cast<const ast::IntegerLiteral*>(&e) ||
        dynamic_cast<const ast::BooleanLiteral*>(&e)) return true;
    if (auto* p = dynamic_cast<const ast::PrefixExpression*>(&e)) {
        return p->right && isCompileTimeExpr(*p->right);
    }
    if (auto* in = dynamic_cast<const ast::InfixExpression*>(&e)) {
        return in->left && in->right &&
               isCompileTimeExpr(*in->left) && isCompileTimeExpr(*in->right);
    }
    if (auto* se = dynamic_cast<const ast::StreamExpression*>(&e)) {
        return se->source && se->target &&
               isCompileTimeExpr(*se->source) && isCompileTimeExpr(*se->target);
    }
    return false;
}

void Checker::varDecl(const std::shared_ptr<ast::VarDeclaration>& vd, const std::shared_ptr<Scope>& sc) {
    if (!vd || !vd->name) return;
    if (vd->isConst && !vd->value) {
        addError(vd->token, "const '" + vd->name->value + "' must be initialized",
                 "provide an initial value");
    }
    if (vd->isConstexpr && vd->value && !isCompileTimeExpr(*vd->value)) {
        addError(vd->token, "constexpr initializer must be a compile-time constant",
                 "use literals and arithmetic only");
    }
    std::string name = vd->name->value;
    if (fn_ && sc->syms.count(name)) {
        addError(vd->token,
                "cannot redeclare '" + name + "' in the same scope",
                "use '=' to reassign an existing variable");
    }

    TypePtr declT;
    if (vd->typeAnnotation) {
        declT = resolve(vd->typeAnnotation, fn_ ? &fn_->typeParams : nullptr);
    }

    TypePtr valT;
    if (auto refDecl = std::dynamic_pointer_cast<RefType>(declT)) {
        if (!vd->value) {
            addError(vd->token, "reference variable '" + name + "' must be initialized",
                     "bind the reference to an existing variable");
            valT = refDecl->inner();
        } else {
            valT = expr(vd->value, sc);
            std::string lvalErr;
            if (!isMutableLvalueExpr(vd->value, sc, this, lvalErr)) {
                addError(tokenOf(vd->value.get()), lvalErr,
                         "references must bind to a mutable variable, field, or list element");
            } else if (!assignable(refDecl->inner(), valT) && !isEscapeHatch(valT)) {
                addError(vd->token,
                         "cannot bind reference of type " + declT->toString() + " to value of type " +
                             valT->toString(),
                         "types must match");
            }
        }
    } else {
        if (vd->value) {
            auto oldHint = expectedReturnHint_;
            if (declT) expectedReturnHint_ = declT;
            valT = declT ? fit(vd->value, declT, sc) : expr(vd->value, sc);
            expectedReturnHint_ = oldHint;
        } else {
            valT = declT ? declT : getInvalid();
        }

        if (declT && vd->value && !assignable(declT, valT)) {
            addError(vd->token, "cannot assign " + valT->toString() + " to " + declT->toString(),
                     "types must match");
        }
    }

    TypePtr finalT = declT ? declT : valT;

    auto sym = std::make_shared<Symbol>();
    sym->kind = SymKind::Var;
    sym->typ = finalT;
    sym->declared = finalT;
    sym->isConst = vd->isConst;
    sym->isGlobal = (fn_ == nullptr);
    sc->syms[name] = sym;
}

void Checker::funcBody(const std::shared_ptr<ast::FuncDeclaration>& fn, const std::shared_ptr<Scope>& sc,
                       const std::shared_ptr<StructType>& ownerClass) {
    std::unordered_map<std::string, TypePtr> tpMap;
    for (const auto& tp : fn->typeParams) {
        tpMap[tp] = std::make_shared<TypeParam>(tp);
    }

    std::shared_ptr<Scope> baseScope = sc;
    if (!fn->moduleName.empty()) {
        auto itMod = sc->syms.find(fn->moduleName);
        if (itMod != sc->syms.end() && itMod->second) {
            if (auto mt = std::dynamic_pointer_cast<ModuleType>(itMod->second->typ)) {
                auto modScope = std::make_shared<Scope>(sc);
                for (const auto& kv : mt->members) {
                    auto mSym = std::make_shared<Symbol>();
                    mSym->kind = SymKind::Func;
                    mSym->typ = kv.second;
                    mSym->declared = kv.second;
                    modScope->syms[kv.first] = mSym;
                }
                baseScope = modScope;
            }
        }
    }
    auto inner = std::make_shared<Scope>(baseScope);
    auto oldFn = fn_;
    auto oldClass = class_;
    auto oldAsync = inAsyncFunc_;
    inAsyncFunc_ = fn->isAsync;
    auto fCtx = std::make_shared<FuncCtx>();
    fCtx->name = fn->name;
    fCtx->ret = fn->returnType ? resolve(fn->returnType, &tpMap) : getVoid();
    fCtx->typeParams = tpMap;
    fn_ = fCtx;
    class_ = ownerClass;

    if (ownerClass) {
        auto selfSym = std::make_shared<Symbol>();
        selfSym->kind = SymKind::Param;
        selfSym->typ = ownerClass;
        selfSym->declared = ownerClass;
        inner->syms["self"] = selfSym;
    }

    for (const auto& p : fn->params) {
        auto pType = p->typeAnnotation ? resolve(p->typeAnnotation, &tpMap) : getAny();
        if (p->defaultValue) {
            auto dvT = expr(p->defaultValue, sc);
            if (!assignable(pType, dvT)) {
                addError(p->token, "default value of type " + dvT->toString() +
                         " is not assignable to parameter '" + p->name + "' of type " + pType->toString(),
                         "fix the default value");
            }
        }
        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Param;
        sym->typ = pType;
        sym->declared = pType;
        inner->syms[p->name] = sym;
    }

    auto savedExterns = activeExternLibs_;
    for (const auto& dec : fn->decorators) {
        if (dec && dec->name == "extern" && dec->arg) {
            if (auto sl = std::dynamic_pointer_cast<ast::StringLiteral>(dec->arg)) {
                if (!sl->value.empty()) activeExternLibs_.push_back(sl->value);
            }
        }
    }

    if (fn->isExternDll || !fn->body) {
        activeExternLibs_ = std::move(savedExterns);
        class_ = oldClass;
        fn_ = oldFn;
        return;
    }
    
    private_++;
    block(fn->body, inner);
    private_--;

    // Missing-return checking: a non-void function whose body can fall off the
    // end without always returning is an error. Extern functions, async
    // functions, void/never/invalid return types, and `main` are skipped.
    TypePtr retT = fn_->ret;
    if (fn->returnType && !fn->isExternDll && !fn->isAsync &&
        retT && retT != getVoid() && retT != getNever() && retT != getInvalid() &&
        !fn_->name.empty() && fn_->name != "main") {
        if (!blockReturnsGuaranteed(fn->body)) {
            addError(fn->token,
                     "missing return in function returning " + retT->toString(),
                     "add a return statement or a throw");
        }
    }

    activeExternLibs_ = std::move(savedExterns);
    class_ = oldClass;
    fn_ = oldFn;
    inAsyncFunc_ = oldAsync;
}

TypePtr Checker::fit(const ast::ExpressionPtr& e, const TypePtr& expected, const std::shared_ptr<Scope>& sc) {
    TypePtr actual = expr(e, sc);
    if (!expected || expected == getInvalid() || actual == getInvalid() || isEscapeHatch(actual) || isEscapeHatch(expected)) {
        return actual;
    }

    if (actual == getInt() && isInteger(expected)) {
        int64_t value = 0;
        if (integerLiteralValue(e, value) && literalFitsIntType(value, expected)) {
            types_[e.get()] = expected;
            return expected;
        }
    }

    if (!assignable(expected, actual)) {
        addError(tokenOf(e.get()),
                 "cannot convert '" + actual->toString() + "' to '" + expected->toString() + "'",
                 "specify an explicit cast or change the initializer");
        return expected;
    }
    return actual;
}

TypePtr Checker::expr(const ast::ExpressionPtr& e, const std::shared_ptr<Scope>& sc) {
    if (!e) return getInvalid();
    auto t = expr0(e, sc);
    types_[e.get()] = t;
    return t;
}

TypePtr Checker::expr0(const ast::ExpressionPtr& e, const std::shared_ptr<Scope>& sc) {
    switch (e->kind) {
    case ast::NodeKind::Identifier:
        return evalIdentifier(std::static_pointer_cast<ast::Identifier>(e), sc);

    case ast::NodeKind::IntegerLiteral:
        return static_cast<const ast::IntegerLiteral*>(e.get())->unsignedOverflow
                   ? getU64() : getInt();

    case ast::NodeKind::FloatLiteral:
        return getFloat();

    case ast::NodeKind::StringLiteral:
        return getString();

    case ast::NodeKind::BooleanLiteral:
        return getBool();

    case ast::NodeKind::NullLiteral:
        return getNull();

    case ast::NodeKind::PrefixExpression: {
        auto pre = std::static_pointer_cast<ast::PrefixExpression>(e);
        auto rightT = expr(pre->right, sc);
        if (pre->op == "not" || pre->op == "!") {
            if (rightT != getBool() && !isEscapeHatch(rightT)) {
                addError(pre->token, "operator '" + pre->op + "' requires bool, got " + rightT->toString(),
                         "use a boolean expression");
            }
            return getBool();
        }
        if (pre->op == "-" || pre->op == "+") {
            if (!isNumeric(rightT) && !isEscapeHatch(rightT)) {
                addError(pre->token, "unary '" + pre->op + "' requires numeric type, got " + rightT->toString(),
                         "use numeric type");
                return getInvalid();
            }
            if (pre->op == "-" && (isUnsignedIntType(rightT))) {
                addError(pre->token, "unary '-' cannot be applied to unsigned type " + rightT->toString(),
                         "cast to signed int first");
                return getInvalid();
            }
            return rightT;
        }
        if (pre->op == "~") {
            if (!isInteger(rightT) && !isEscapeHatch(rightT)) {
                addError(pre->token, "bitwise '~' requires integer type, got " + rightT->toString(),
                         "use an integer expression");
                return getInvalid();
            }
            return rightT;
        }
        return rightT;
    }

    case ast::NodeKind::ListLiteral:
        return evalListLiteral(std::static_pointer_cast<ast::ListLiteral>(e), sc);

    case ast::NodeKind::MapLiteral:
        return evalMapLiteral(std::static_pointer_cast<ast::MapLiteral>(e), sc);

    case ast::NodeKind::InfixExpression:
        return evalInfix(std::static_pointer_cast<ast::InfixExpression>(e), sc);

    case ast::NodeKind::AssignExpression:
        return evalAssign(std::static_pointer_cast<ast::AssignExpression>(e), sc);

    case ast::NodeKind::IndexExpression:
        return evalIndex(std::static_pointer_cast<ast::IndexExpression>(e), sc);

    case ast::NodeKind::DotExpression:
        return evalDot(std::static_pointer_cast<ast::DotExpression>(e), sc);

    case ast::NodeKind::CallExpression:
        return evalCall(std::static_pointer_cast<ast::CallExpression>(e), sc);

    case ast::NodeKind::PipeExpression:
        return evalPipe(std::static_pointer_cast<ast::PipeExpression>(e), sc);

    case ast::NodeKind::LambdaExpression:
        return evalLambda(std::static_pointer_cast<ast::LambdaExpression>(e), sc);

    case ast::NodeKind::StructInstantiation:
        return evalStructInstantiation(std::static_pointer_cast<ast::StructInstantiation>(e), sc);

    case ast::NodeKind::AwaitExpression: {
        auto aw = std::static_pointer_cast<ast::AwaitExpression>(e);
        if (!inAsyncFunc_ && fn_ != nullptr) {
            addError(aw->token, "await can only be used inside async functions or at top level",
                     "mark the function as 'async'");
        }
        auto innerT = expr(aw->expression, sc);
        if (auto fut = std::dynamic_pointer_cast<FutureType>(innerT)) {
            return fut->elem() ? fut->elem() : getVoid();
        }
        if (isEscapeHatch(innerT)) {
            return getAny();
        }
        if (innerT == getVoid() || innerT == getNull()) {
            return innerT;
        }
        if (auto st = std::dynamic_pointer_cast<StructType>(innerT)) {
            if (st->name == "Task") return getInt();
        }
        addError(aw->token, "await requires a Future[T] or Task, got " + innerT->toString(),
                 "await an async function call or Future");
        return innerT;
    }

    case ast::NodeKind::TimeoutExpression: {
        auto to = std::static_pointer_cast<ast::TimeoutExpression>(e);
        if (to->duration) {
            auto dt = expr(to->duration, sc);
            if (!isNumeric(dt) && !isEscapeHatch(dt)) {
                addError(to->token, "timeout duration must be numeric, got " + dt->toString(),
                         "use int or float milliseconds/seconds");
            }
        }
        return to->expression ? expr(to->expression, sc) : getJSON();
    }

    case ast::NodeKind::ConsoleLiteral: {
        auto cl = std::static_pointer_cast<ast::ConsoleLiteral>(e);
        if (cl->prompt) expr(cl->prompt, sc);
        return getString();
    }

    case ast::NodeKind::ErrExpression: {
        auto errExp = std::static_pointer_cast<ast::ErrExpression>(e);
        if (errExp->message) {
            auto mt = expr(errExp->message, sc);
            if (mt != getString() && !isEscapeHatch(mt)) {
                addError(errExp->token, "err() message must be string, got " + mt->toString(),
                         "pass a string message");
            }
        }
        if (errExp->code) {
            auto ct = expr(errExp->code, sc);
            if (ct != getInt() && !isEscapeHatch(ct)) {
                addError(errExp->token, "err() code must be int, got " + ct->toString(),
                         "pass an integer error code");
            }
        }
        return getNever();
    }

    case ast::NodeKind::RangeLiteral: {
        auto range = std::static_pointer_cast<ast::RangeLiteral>(e);
        if (range->start) {
            auto st = expr(range->start, sc);
            if (st != getInt() && !isEscapeHatch(st)) {
                addError(range->token, "range start must be int, got " + st->toString(),
                         "use integer range bounds");
            }
        }
        if (range->end) {
            auto et = expr(range->end, sc);
            if (et != getInt() && !isEscapeHatch(et)) {
                addError(range->token, "range end must be int, got " + et->toString(),
                         "use integer range bounds");
            }
        }
        return std::make_shared<ListType>(getInt());
    }

    case ast::NodeKind::StreamExpression: {
        auto stream = std::static_pointer_cast<ast::StreamExpression>(e);
        auto srcT = expr(stream->source, sc);
        if (stream->op == "?>>>") {
            if (stream->target) {
                expr(stream->target, sc);
            }
            return srcT;
        }
        if (stream->target) expr(stream->target, sc);
        return srcT;
    }

    default:
        addError(tokenOf(e.get()), "unsupported expression in typechecker", "report compiler bug");
        return getInvalid();
    }
}

TypePtr Checker::evalIdentifier(const std::shared_ptr<ast::Identifier>& id, const std::shared_ptr<Scope>& sc) {
    auto [sym, t] = sc->lookup(id->value);
    if (!sym) {
        addError(id->token, "undefined variable \"" + id->value + "\"", "declare it before use");
        return getInvalid();
    }
    return unwrapRefType(t);
}

TypePtr Checker::evalListLiteral(const std::shared_ptr<ast::ListLiteral>& list, const std::shared_ptr<Scope>& sc) {
    if (list->elements.empty()) return std::make_shared<ListType>(getNever());
    std::vector<TypePtr> ts;
    for (const auto& elem : list->elements) {
        ts.push_back(expr(elem, sc));
    }
    return std::make_shared<ListType>(newUnion(ts));
}

TypePtr Checker::evalMapLiteral(const std::shared_ptr<ast::MapLiteral>& map, const std::shared_ptr<Scope>& sc) {
    if (map->pairs.empty()) return std::make_shared<MapType>(getNever(), getNever());
    std::vector<TypePtr> ks, vs;
    for (const auto& p : map->pairs) {
        if (p) {
            ks.push_back(expr(p->key, sc));
            vs.push_back(expr(p->value, sc));
        }
    }
    return std::make_shared<MapType>(newUnion(ks), newUnion(vs));
}

TypePtr Checker::resolveOperator(const std::string& op, const TypePtr& lt, const TypePtr& rt,
                                 const std::shared_ptr<Scope>& sc, bool& matched) {
    matched = false;
    auto [sym, t] = sc->lookup("__op_" + op);
    if (!sym || !t) return getInvalid();

    auto matchesSig = [&](const std::shared_ptr<FuncType>& ft) -> bool {
        if (!ft || ft->params.size() != 2) return false;
        std::unordered_set<std::string> tpNames(ft->typeParams.begin(), ft->typeParams.end());
        std::unordered_map<std::string, TypePtr> inferred;
        if (!inferTypeParams(ft->params[0].type, lt, tpNames, inferred)) return false;
        if (!inferTypeParams(ft->params[1].type, rt, tpNames, inferred)) return false;
        return assignable(substitute(ft->params[0].type, inferred), lt) &&
               assignable(substitute(ft->params[1].type, inferred), rt);
    };

    if (auto ft = std::dynamic_pointer_cast<FuncType>(t)) {
        if (matchesSig(ft)) {
            std::unordered_set<std::string> tpNames(ft->typeParams.begin(), ft->typeParams.end());
            std::unordered_map<std::string, TypePtr> inferred;
            inferTypeParams(ft->params[0].type, lt, tpNames, inferred);
            inferTypeParams(ft->params[1].type, rt, tpNames, inferred);
            matched = true;
            return ft->ret ? substitute(ft->ret, inferred) : getVoid();
        }
    } else if (auto ov = std::dynamic_pointer_cast<Overloads>(t)) {
        for (const auto& sig : ov->sigs) {
            if (matchesSig(sig)) {
                std::unordered_set<std::string> tpNames(sig->typeParams.begin(), sig->typeParams.end());
                std::unordered_map<std::string, TypePtr> inferred;
                inferTypeParams(sig->params[0].type, lt, tpNames, inferred);
                inferTypeParams(sig->params[1].type, rt, tpNames, inferred);
                matched = true;
                return sig->ret ? substitute(sig->ret, inferred) : getVoid();
            }
        }
    }
    return getInvalid();
}

TypePtr Checker::evalInfix(const std::shared_ptr<ast::InfixExpression>& in, const std::shared_ptr<Scope>& sc) {
    const std::string& op = in->op;
    if (op == "and") {
        auto lt = expr(in->left, sc);
        if (lt != getBool() && !isEscapeHatch(lt))
            addError(in->token, "left operand of 'and' must be bool, got " + lt->toString(), "use a boolean expression");

        std::vector<std::string> nonNullVars, nullVars;
        collectNullChecks(in->left, nonNullVars, nullVars);
        auto rhsScope = std::make_shared<Scope>(sc);
        for (const auto& name : nonNullVars) {
            auto [sym, curT] = sc->lookup(name);
            if (!rhsScope->narrowed) rhsScope->narrowed = std::make_unique<std::unordered_map<std::string, TypePtr>>();
            (*rhsScope->narrowed)[name] = stripNullType(curT);
        }

        auto rt = expr(in->right, rhsScope);
        if (rt != getBool() && !isEscapeHatch(rt))
            addError(in->token, "right operand of 'and' must be bool, got " + rt->toString(), "use a boolean expression");
        return getBool();
    }

    auto lt = expr(in->left, sc);
    auto rt = expr(in->right, sc);

    // 1. Overloading of user-defined operators (checked only if at least one operand is of StructType)
    if (std::dynamic_pointer_cast<StructType>(lt) || std::dynamic_pointer_cast<StructType>(rt)) {
        bool opMatched = false;
        TypePtr opRet = resolveOperator(op, lt, rt, sc, opMatched);
        if (opMatched) return opRet;
    }

    // 2. Coerce integer literals to the type of the other integer operand when they fit.
    auto tryPromoteLiteral = [&](const ast::ExpressionPtr& side, TypePtr& sideT, const TypePtr& targetT) {
        if (sideT == getInt() && isInteger(targetT) && targetT != getInt()) {
            int64_t value = 0;
            if (integerLiteralValue(side, value) && literalFitsIntType(value, targetT)) {
                sideT = targetT;
                types_[side.get()] = targetT;
            }
        }
    };
    if (isInteger(lt)) tryPromoteLiteral(in->right, rt, lt);
    if (isInteger(rt)) tryPromoteLiteral(in->left, lt, rt);

    // 3. Equality comparisons (==, !=, ===, !==) — allow comparing any types, but warn if they are not comparable
    if (op == "==" || op == "!=" || op == "===" || op == "!==") {
        if (!comparable(lt, rt)) {
            addError(in->token, "cannot compare " + lt->toString() + " and " + rt->toString() + " with '" + op + "'",
                     "ensure both sides have comparable types");
        }
        return getBool();
    }

    // 4. Ordering (<, <=, >, >=) - no mixing of signed and unsigned types!
    if (op == "<" || op == "<=" || op == ">" || op == ">=") {
        bool sameNum = (isNumeric(lt) && isNumeric(rt)) &&
                       ((!isUnsignedIntType(lt) && !isUnsignedIntType(rt)) || equal(lt, rt));
        bool ok = isEscapeHatch(lt) || isEscapeHatch(rt) || sameNum ||
                  (lt == getString() && rt == getString()) ||
                  std::dynamic_pointer_cast<TypeParam>(lt) ||
                  std::dynamic_pointer_cast<TypeParam>(rt);
        if (!ok) {
            addError(in->token, "cannot order " + lt->toString() + " and " + rt->toString() + " with '" + op + "'",
                     "compare compatible numeric or string values");
        }
        return getBool();
    }

    // 5. Logical operators and `in`
    if (op == "or") {
        if (lt != getBool() && !isEscapeHatch(lt))
            addError(in->token, "left operand of '" + op + "' must be bool, got " + lt->toString(), "use a boolean expression");
        if (rt != getBool() && !isEscapeHatch(rt))
            addError(in->token, "right operand of '" + op + "' must be bool, got " + rt->toString(), "use a boolean expression");
        return getBool();
    }
    if (op == "in") {
        bool ok = isEscapeHatch(rt) || std::dynamic_pointer_cast<ListType>(rt) ||
                  std::dynamic_pointer_cast<MapType>(rt) || rt == getString();
        if (!ok)
            addError(in->token, "right operand of 'in' must be a list, map, or string, got " + rt->toString(), "use an iterable container");
        return getBool();
    }

    // 6. Special cases for '+' (pointer to a function, strings, list concatenation)
    if (op == "+") {
        if (std::dynamic_pointer_cast<FuncType>(lt)) return getInt();
        if (lt == getString() && rt == getString()) return getString();
        if (auto ll = std::dynamic_pointer_cast<ListType>(lt)) {
            if (auto rl = std::dynamic_pointer_cast<ListType>(rt)) {
                return std::make_shared<ListType>(newUnion({ll->elem(), rl->elem()}));
            }
        }
    }

    // 7. General arithmetic (+, -, *, **, /)
    if (op == "+" || op == "-" || op == "*" || op == "**" || op == "/") {
        if (isEscapeHatch(lt)) return isEscapeHatch(rt) ? lt : rt;
        if (isEscapeHatch(rt)) return lt;
        if (std::dynamic_pointer_cast<TypeParam>(lt) && equal(lt, rt)) return lt;

        if (isNumeric(lt) && isNumeric(rt)) {
            if (lt == getFloat() || rt == getFloat()) return getFloat();
            if (equal(lt, rt)) return lt;
            addError(in->token, "cannot mix " + lt->toString() + " and " + rt->toString() + " in '" + op + "'",
                     "cast explicitly to matching integer types");
            return getInvalid();
        }
        addError(in->token, "invalid operands for '" + op + "': " + lt->toString() + " and " + rt->toString(),
                 "use matching numeric types");
        return getInvalid();
    }

    // 8. Remainder and bitwise operations (%, &, |, ^, <<, >>)
    if (op == "%" || op == "&" || op == "|" || op == "^" || op == "<<" || op == ">>") {
        if (isEscapeHatch(lt)) return isEscapeHatch(rt) ? lt : rt;
        if (isEscapeHatch(rt)) return lt;
        if (std::dynamic_pointer_cast<TypeParam>(lt) && equal(lt, rt)) return lt;

        if (isInteger(lt) && isInteger(rt)) {
            if ((op == "<<" || op == ">>") && (equal(lt, rt) || rt == getInt())) return lt;
            if (equal(lt, rt)) return lt;
            addError(in->token, "cannot mix " + lt->toString() + " and " + rt->toString() + " in '" + op + "'",
                     "use matching integer types");
            return getInvalid();
        }
        addError(in->token, "operator '" + op + "' requires integer operands, got " + lt->toString() + " and " + rt->toString(),
                 "use integer values");
        return getInvalid();
    }

    addError(in->token, "unknown binary operator '" + op + "'", "use a valid operator");
    return getInvalid();
}

TypePtr Checker::evalAssign(const std::shared_ptr<ast::AssignExpression>& as, const std::shared_ptr<Scope>& sc) {
    bool isCallRef = false;
    if (auto callTarget = std::dynamic_pointer_cast<ast::CallExpression>(as->target)) {
        auto ct = expr(as->target, sc);
        if (std::dynamic_pointer_cast<RefType>(ct)) isCallRef = true;
    }
    bool isValidTarget = isCallRef ||
                         std::dynamic_pointer_cast<ast::Identifier>(as->target) ||
                         std::dynamic_pointer_cast<ast::DotExpression>(as->target) ||
                         std::dynamic_pointer_cast<ast::IndexExpression>(as->target);
    if (!isValidTarget) {
        addError(as->token, "invalid assignment target", "assign to a variable, field, or index expression");
    }
    if (auto id = std::dynamic_pointer_cast<ast::Identifier>(as->target)) {
        sc->clearNarrow(id->value);
        auto sym = sc->lookupLocalChain(id->value);
        if (sym && sym->isConst) {
            addError(as->token, "cannot assign to const '" + id->value + "'",
                     "remove 'const' or assign a different variable");
        }
    }
    auto lt = unwrapRefType(expr(as->target, sc));
    if (auto dot = std::dynamic_pointer_cast<ast::DotExpression>(as->target)) {
        auto objT = typeOf(dot->left);
        if (auto st = std::dynamic_pointer_cast<StructType>(objT)) {
            auto f = st->lookupField(dot->field);
            if (f && f->isConst) {
                addError(as->token, "cannot assign to const field '" + dot->field + "'",
                         "remove 'const' from the field declaration");
            }
        }
    }
    auto rt = expr(as->value, sc);
    if (auto id = std::dynamic_pointer_cast<ast::Identifier>(as->target)) {
        auto sym = sc->lookupLocalChain(id->value);
        if (sym && sym->typ) {
            bool refineEmpty = false;
            if (auto llt = std::dynamic_pointer_cast<ListType>(sym->typ)) {
                if (llt->elem() == getNever() && std::dynamic_pointer_cast<ListType>(rt)) {
                    refineEmpty = true;
                }
            } else if (auto lmt = std::dynamic_pointer_cast<MapType>(sym->typ)) {
                if (lmt->key() == getNever() && lmt->val() == getNever() &&
                    std::dynamic_pointer_cast<MapType>(rt)) {
                    refineEmpty = true;
                }
            }
            if (refineEmpty) {
                sym->typ = rt;
                sym->declared = rt;
                types_[as->target.get()] = rt;
                return rt;
            }
        }
    }

    if (auto callTarget = std::dynamic_pointer_cast<ast::CallExpression>(as->target)) {
        auto ct = expr(as->target, sc);
        if (std::dynamic_pointer_cast<RefType>(ct)) isCallRef = true;
    }

    if (!assignable(lt, rt)) {
        addError(as->token, "cannot assign " + rt->toString() + " to " + lt->toString(), "types must match");
    }
    return lt;
}

TypePtr Checker::evalIndex(const std::shared_ptr<ast::IndexExpression>& idx, const std::shared_ptr<Scope>& sc) {
    auto lt = expr(idx->left, sc);
    auto it = expr(idx->index, sc);

    if (auto listT = std::dynamic_pointer_cast<ListType>(lt)) {
        if (it != getInt() && !isEscapeHatch(it)) {
            addError(idx->token, "list index must be int, got " + it->toString(), "use an integer index");
        }
        return listT->elem();
    }
    if (auto mapT = std::dynamic_pointer_cast<MapType>(lt)) {
        if (!assignable(mapT->key(), it)) {
            addError(idx->token, "map key must be " + mapT->key()->toString() + ", got " + it->toString(),
                     "use a compatible map key");
        }
        return mapT->val();
    }
    if (lt == getString() || lt == getBlob()) {
        if (it != getInt() && !isEscapeHatch(it)) {
            addError(idx->token, "index must be int, got " + it->toString(), "use an integer index");
        }
        return getInt();
    }
    if (auto fut = std::dynamic_pointer_cast<FutureType>(lt)) {
        std::string methodName;
        if (auto strLit = std::dynamic_pointer_cast<ast::StringLiteral>(idx->index)) {
            methodName = strLit->value;
        } else if (auto idLit = std::dynamic_pointer_cast<ast::Identifier>(idx->index)) {
            methodName = idLit->value;
        } else {
            addError(idx->token, "Future index must be a string literal or identifier",
                    "use fut[\"is_done\"], fut[\"cancel\"], fut[\"is_cancelled\"], or fut[\"await\"]");
            return getInvalid();
        }
        if (methodName == "is_done" || methodName == "is_cancelled" || methodName == "cancel") {
            auto ft = std::make_shared<FuncType>();
            ft->ret = getBool();
            return ft;
        }
        if (methodName == "await") {
            auto ft = std::make_shared<FuncType>();
            ft->ret = fut->elem() ? fut->elem() : getVoid();
            return ft;
        }
        addError(idx->token, "Future has no member \"" + methodName + "\"",
                 "available methods: is_done(), cancel(), is_cancelled(), await()");
        return getInvalid();
    }
    if (isEscapeHatch(lt)) return getJSON();
    addError(idx->token, "type '" + lt->toString() + "' does not support indexing",
             "index a list, map, string, or blob");
    return getInvalid();
}

TypePtr Checker::evalDot(const std::shared_ptr<ast::DotExpression>& dot, const std::shared_ptr<Scope>& sc) {
    auto lt = expr(dot->left, sc);
    if (auto mod = std::dynamic_pointer_cast<ModuleType>(lt)) {
        auto it = mod->members.find(dot->field);
        if (it != mod->members.end()) return it->second;
        addError(dot->token, "module \"" + mod->name + "\" has no member \"" + dot->field + "\"", "check spelling");
        return getInvalid();
    }
    if (auto en = std::dynamic_pointer_cast<EnumType>(lt)) {
        auto it = en->variants.find(dot->field);
        if (it != en->variants.end()) return it->second;
        addError(dot->token, "enum \"" + en->name + "\" has no variant \"" + dot->field + "\"", "check variant name");
        return getInvalid();
    }
    auto lookupStructMember = [&](const std::shared_ptr<StructType>& s) -> TypePtr {
        auto f = s->lookupField(dot->field);
        if (f) {
            if (f->visibility == "private" && class_ != f->owner &&
                (!class_ || !class_->inherits(f->owner))) {
                addError(dot->token, "field '" + dot->field + "' of '" + s->name + "' is private",
                         "make the field public or access it from a method");
            }
            return f->type;
        }
        auto m = s->lookupMethod(dot->field);
        if (m) {
            if (m->visibility == "private" && class_ != m->owner &&
                (!class_ || !class_->inherits(m->owner))) {
                addError(dot->token, "method '" + dot->field + "' of '" + s->name + "' is private",
                         "make the method public or call it from within the class");
            }
            return m->signature;
        }
        addError(dot->token, "type \"" + s->name + "\" has no field \"" + dot->field + "\"", "check field name");
        return getInvalid();
    };
    if (auto s = std::dynamic_pointer_cast<StructType>(lt)) {
        return lookupStructMember(s);
    }
    if (auto un = std::dynamic_pointer_cast<UnionType>(lt)) {
        for (const auto& m : un->types) {
            if (auto s = std::dynamic_pointer_cast<StructType>(m)) {
                return lookupStructMember(s);
            }
        }
    }
    if (isEscapeHatch(lt)) return getJSON();
    addError(dot->token, "type \"" + lt->toString() + "\" has no member \"" + dot->field + "\"",
             "member access requires a struct, class, enum, or module");
    return getInvalid();
}

void Checker::checkStructConstruction(const std::shared_ptr<StructType>& s,
                                      const std::vector<TypePtr>& argTypes,
                                      const token::Token& callTok) {
    auto fields = s->allFields();
    size_t required = 0;
    for (size_t i = 0; i < fields.size(); ++i) {
        if (!fields[i].hasDefault) required = i + 1;
    }
    if (argTypes.size() < required || argTypes.size() > fields.size()) {
        addError(callTok,
                 "constructor '" + s->name + "' expects " + std::to_string(required) + "-" +
                 std::to_string(fields.size()) + " arguments, got " + std::to_string(argTypes.size()),
                 "check constructor arguments");
        return;
    }
    for (size_t i = 0; i < argTypes.size(); ++i) {
        if (!assignable(fields[i].type, argTypes[i])) {
            addError(callTok,
                     "argument " + std::to_string(i + 1) + " of '" + s->name + "' expects " +
                     fields[i].type->toString() + ", got " + argTypes[i]->toString(),
                     "pass a value of type " + fields[i].type->toString());
        }
    }
}

TypePtr Checker::checkCallableInvocation(const TypePtr& calleeT,
                                         const std::vector<TypePtr>& argTypes,
                                         const std::vector<std::pair<std::string, TypePtr>>& kwargTypes,
                                         const token::Token& callTok,
                                         const std::string& calleeName,
                                         const std::vector<ast::ExpressionPtr>* argExprs,
                                         const std::shared_ptr<Scope>& sc) {
    auto checkFunc = [&](const std::shared_ptr<FuncType>& f, bool emitErrors) -> std::pair<bool, TypePtr> {
        if (!f) return {false, getInvalid()};
        if (f->dynamic) {
            return {true, f->ret ? f->ret : getJSON()};
        }

        size_t required = 0;
        for (size_t i = 0; i < f->params.size(); ++i) {
            if (f->variadic && i + 1 == f->params.size()) break;
            if (!f->params[i].optional) required = i + 1;
        }
        size_t given = argTypes.size() + kwargTypes.size();
        if (!f->variadic) {
            if (given < required || given > f->params.size()) {
                if (emitErrors) {
                    addError(callTok,
                             "function expects " + std::to_string(required) + "-" +
                             std::to_string(f->params.size()) + " arguments, got " +
                             std::to_string(given),
                             "check the call arguments");
                }
                return {false, f->ret ? f->ret : getVoid()};
            }
        } else {
            if (given < required) {
                if (emitErrors) {
                    addError(callTok,
                             "function expects at least " + std::to_string(required) +
                             " arguments, got " + std::to_string(given),
                             "provide all required arguments");
                }
                return {false, f->ret ? f->ret : getVoid()};
            }
        }

        std::unordered_set<std::string> tpNames(f->typeParams.begin(), f->typeParams.end());
        std::unordered_map<std::string, TypePtr> inferred;
        bool ok = true;

        for (size_t i = 0; i < argTypes.size(); ++i) {
            size_t pIdx = (f->variadic && i >= f->params.size()) ? (f->params.size() - 1) : i;
            if (pIdx >= f->params.size()) break;
            const auto& pType = f->params[pIdx].type;
            if (!tpNames.empty() && !inferTypeParams(pType, argTypes[i], tpNames, inferred)) {
                ok = false;
                if (emitErrors) {
                    addError(callTok,
                             "conflicting type inference for generic argument " + std::to_string(i + 1) +
                             ": got " + argTypes[i]->toString(),
                             "ensure generic arguments have consistent types");
                }
            }
            TypePtr expected = tpNames.empty() ? pType : substitute(pType, inferred);
            if (auto expRef = std::dynamic_pointer_cast<RefType>(expected)) {
                if (argExprs && i < argExprs->size() && sc) {
                    std::string lvalErr;
                    if (!isMutableLvalueExpr((*argExprs)[i], sc, this, lvalErr)) {
                        ok = false;
                        if (emitErrors) {
                            addError(tokenOf((*argExprs)[i].get()), lvalErr,
                                     "pass a mutable variable, field, or list element for '" +
                                         expected->toString() + "'");
                        }
                    }
                }
                if (!assignable(expRef->inner(), argTypes[i]) && !isEscapeHatch(argTypes[i])) {
                    ok = false;
                    if (emitErrors) {
                        addError(callTok,
                                 "argument " + std::to_string(i + 1) +
                                 (calleeName.empty() ? "" : " to '" + calleeName + "'") +
                                 " expects " + expected->toString() + ", got " + argTypes[i]->toString(),
                                 "pass a mutable lvalue of type " + expRef->inner()->toString());
                    }
                }
            } else {
                bool compatible = assignable(expected, argTypes[i]);
                if (!compatible && tpNames.empty() && argTypes[i] == getInt() &&
                    isInteger(expected) && argExprs && i < argExprs->size()) {
                    int64_t value = 0;
                    if (integerLiteralValue((*argExprs)[i], value) && literalFitsIntType(value, expected)) {
                        types_[(*argExprs)[i].get()] = expected;
                        compatible = true;
                    }
                }
                if (!compatible) {
                    ok = false;
                    if (emitErrors) {
                        addError(callTok,
                                 "argument " + std::to_string(i + 1) +
                                 (calleeName.empty() ? "" : " to '" + calleeName + "'") +
                                 " expects " + expected->toString() + ", got " + argTypes[i]->toString(),
                                 "pass a value of type " + expected->toString());
                    }
                }
            }
        }

        for (const auto& kw : kwargTypes) {
            bool foundParam = false;
            for (size_t i = 0; i < f->params.size(); ++i) {
                if (f->params[i].name == kw.first) {
                    foundParam = true;
                    if (i < argTypes.size()) {
                        ok = false;
                        if (emitErrors) {
                            addError(callTok, "parameter '" + kw.first + "' specified both positionally and by name",
                                     "remove the duplicate argument");
                        }
                    } else {
                        TypePtr expected = tpNames.empty() ? f->params[i].type : substitute(f->params[i].type, inferred);
                        if (!assignable(expected, kw.second)) {
                            ok = false;
                            if (emitErrors) {
                                addError(callTok,
                                         "keyword argument '" + kw.first + "' expects " + expected->toString() +
                                         ", got " + kw.second->toString(),
                                         "pass a value of type " + expected->toString());
                            }
                        }
                    }
                    break;
                }
            }
            if (!foundParam && !f->params.empty() && !f->params[0].name.empty()) {
                ok = false;
                if (emitErrors) {
                    addError(callTok, "unknown keyword argument '" + kw.first + "'",
                             "check the parameter name");
                }
            }
        }

        TypePtr retT = f->ret ? f->ret : getVoid();
        if (!tpNames.empty()) retT = substitute(retT, inferred);
        if (f->isAsync) retT = std::make_shared<FutureType>(retT);
        return {ok, retT};
    };

    if (auto f = std::dynamic_pointer_cast<FuncType>(calleeT)) {
        auto [ok, retT] = checkFunc(f, true);
        (void)ok;
        return retT;
    }
    if (auto s = std::dynamic_pointer_cast<StructType>(calleeT)) {
        checkStructConstruction(s, argTypes, callTok);
        return s;
    }
    if (auto ov = std::dynamic_pointer_cast<Overloads>(calleeT)) {
        for (const auto& sig : ov->sigs) {
            auto [ok, retT] = checkFunc(sig, false);
            if (ok) return retT;
        }
        std::string gotStr;
        for (size_t i = 0; i < argTypes.size(); ++i) {
            if (i > 0) gotStr += ", ";
            gotStr += argTypes[i]->toString();
        }
        addError(callTok,
                 "no matching overload" + (calleeName.empty() ? "" : " for '" + calleeName + "'") +
                 " with argument types (" + gotStr + ")",
                 "check argument count and types");
        return (!ov->sigs.empty() && ov->sigs[0]->ret) ? ov->sigs[0]->ret : getInvalid();
    }
    if (auto fp = std::dynamic_pointer_cast<FuncPtrType>(calleeT)) {
        // Raw FFI function pointer call (from __native_dlsym)
        (void)fp;
        return getInt();
    }
    if (isEscapeHatch(calleeT)) return getJSON();
    addError(callTok, "cannot call non-function type '" + calleeT->toString() + "'",
             "call a function, method, or struct constructor");
    return getInvalid();
}

TypePtr Checker::evalCall(const std::shared_ptr<ast::CallExpression>& call, const std::shared_ptr<Scope>& sc) {
    // Handle polymorphic container builtins accurately before falling back to generic signatures
    if (auto id = std::dynamic_pointer_cast<ast::Identifier>(call->function)) {
        std::vector<TypePtr> argTypes;
        argTypes.reserve(call->arguments.size());
        for (const auto& arg : call->arguments) argTypes.push_back(expr(arg, sc));

        if (id->value == "len") {
            expr(call->function, sc);
            if (argTypes.size() != 1) {
                addError(call->token, "len() expects 1 argument, got " + std::to_string(argTypes.size()),
                         "pass a single list, map, string, or blob");
            } else if (!isEscapeHatch(argTypes[0]) &&
                       !std::dynamic_pointer_cast<ListType>(argTypes[0]) &&
                       !std::dynamic_pointer_cast<MapType>(argTypes[0]) &&
                       argTypes[0] != getString() && argTypes[0] != getBlob()) {
                addError(call->token, "len() requires list, map, string, or blob, got " + argTypes[0]->toString(),
                         "pass a collection or string");
            }
            return getInt();
        }
        if (id->value == "push" || id->value == "append") {
            expr(call->function, sc);
            if (argTypes.size() != 2) {
                addError(call->token, id->value + "() expects 2 arguments, got " + std::to_string(argTypes.size()),
                         "pass (list, element)");
                return std::make_shared<ListType>(getAny());
            }
            if (auto lt = std::dynamic_pointer_cast<ListType>(argTypes[0])) {
                if (lt->elem() == getNever()) {
                    auto refined = std::make_shared<ListType>(argTypes[1]);
                    if (auto targetId = std::dynamic_pointer_cast<ast::Identifier>(call->arguments[0])) {
                        if (auto sym = sc->lookupLocalChain(targetId->value)) {
                            sym->typ = refined;
                            sym->declared = refined;
                            types_[call->arguments[0].get()] = refined;
                        }
                    }
                    return refined;
                }
                if (!assignable(lt->elem(), argTypes[1])) {
                    addError(call->token, "cannot push " + argTypes[1]->toString() + " into " + lt->toString(),
                             "element type must match list type");
                }
                return lt;
            }
            if (!isEscapeHatch(argTypes[0])) {
                addError(call->token, id->value + "() first argument must be list, got " + argTypes[0]->toString(),
                         "pass a list");
            }
            return std::make_shared<ListType>(getAny());
        }
        if (id->value == "pop") {
            expr(call->function, sc);
            if (argTypes.size() != 1) {
                addError(call->token, "pop() expects 1 argument, got " + std::to_string(argTypes.size()),
                         "pass a list");
                return getAny();
            }
            if (auto lt = std::dynamic_pointer_cast<ListType>(argTypes[0])) {
                return lt->elem();
            }
            if (!isEscapeHatch(argTypes[0])) {
                addError(call->token, "pop() requires a list, got " + argTypes[0]->toString(), "pass a list");
            }
            return getAny();
        }
        if (id->value == "keys" || id->value == "values") {
            expr(call->function, sc);
            if (argTypes.size() != 1) {
                addError(call->token, id->value + "() expects 1 argument, got " + std::to_string(argTypes.size()),
                         "pass a map or list");
                return std::make_shared<ListType>(getAny());
            }
            if (auto mt = std::dynamic_pointer_cast<MapType>(argTypes[0])) {
                return std::make_shared<ListType>(id->value == "keys" ? mt->key() : mt->val());
            }
            if (auto lt = std::dynamic_pointer_cast<ListType>(argTypes[0])) {
                return std::make_shared<ListType>(id->value == "keys" ? getInt() : lt->elem());
            }
            return std::make_shared<ListType>(getAny());
        }
        if (id->value == "range") {
            expr(call->function, sc);
            if (argTypes.empty() || argTypes.size() > 3) {
                addError(call->token, "range() expects 1-3 int arguments, got " + std::to_string(argTypes.size()),
                         "use range(end), range(start, end), or range(start, end, step)");
            }
            for (size_t i = 0; i < argTypes.size(); ++i) {
                if (argTypes[i] != getInt() && !isEscapeHatch(argTypes[i])) {
                    addError(call->token, "range() argument " + std::to_string(i + 1) +
                             " must be int, got " + argTypes[i]->toString(), "use integers");
                }
            }
            return std::make_shared<ListType>(getInt());
        }
        if ((id->value == "__bit_and" || id->value == "__bit_or" || id->value == "__bit_xor") && argTypes.size() == 2) {
            expr(call->function, sc);
            TypePtr t0 = argTypes[0];
            TypePtr t1 = fit(call->arguments[1], t0, sc);
            if (!isInteger(t0) && !isEscapeHatch(t0)) {
                addError(call->token, "argument 1 to '" + id->value + "' expects integer, got " + t0->toString(),
                         "pass int, u32, or u64");
                return getInvalid();
            }
            if (!equal(t0, t1) && !isEscapeHatch(t0) && !isEscapeHatch(t1)) {
                addError(call->token, "cannot mix " + t0->toString() + " and " + t1->toString() + " in '" + id->value + "'",
                         "use matching integer types");
                return getInvalid();
            }
            return t0;
        }
        if (id->value == "__bit_not" && argTypes.size() == 1) {
            expr(call->function, sc);
            TypePtr t0 = argTypes[0];
            if (!isInteger(t0) && !isEscapeHatch(t0)) {
                addError(call->token, "argument 1 to '__bit_not' expects integer, got " + t0->toString(),
                         "pass int, u32, or u64");
                return getInvalid();
            }
            return t0;
        }

        auto depIt = deprecatedSymbols_.find(id->value);
        if (depIt != deprecatedSymbols_.end()) {
            std::cerr << filename_ << ":" << call->token.line << ":" << call->token.column
                      << ": warning: '" << id->value << "' is deprecated";
            if (!depIt->second.empty()) {
                std::cerr << ": " << depIt->second;
            }
            std::cerr << "\n";
        }

        auto [existingSym, _] = sc->lookup(id->value);
        if (!existingSym && !activeExternLibs_.empty()) {
            std::string resolvedLib = activeExternLibs_.back();
            for (auto it = activeExternLibs_.rbegin(); it != activeExternLibs_.rend(); ++it) {
#ifdef _WIN32
                HMODULE h = LoadLibraryA(it->c_str());
                if (h) {
                    bool found = (GetProcAddress(h, id->value.c_str()) != nullptr);
                    FreeLibrary(h);
                    if (found) { resolvedLib = *it; break; }
                }
#else
                void* h = dlopen(it->c_str(), RTLD_LAZY | RTLD_LOCAL);
                if (h) {
                    dlerror();
                    void* sym = dlsym(h, id->value.c_str());
                    const char* err = dlerror();
                    dlclose(h);
                    if (sym != nullptr && err == nullptr) {
                        resolvedLib = *it;
                        break;
                    }
                }
#endif
            }

            auto extFn = std::make_shared<ast::FuncDeclaration>();
            extFn->token = call->token;
            extFn->name = id->value;
            extFn->isExternDll = true;
            extFn->isAutoExtern = true;
            extFn->externDllName = resolvedLib;

            std::vector<Param> paramInfos;
            for (size_t i = 0; i < call->arguments.size(); ++i) {
                TypePtr actualT = expr(call->arguments[i], sc);
                TypePtr paramT = actualT;
                auto pDecl = std::make_shared<ast::FuncParam>();
                pDecl->token = call->token;
                pDecl->name = "arg" + std::to_string(i);

                if (i < call->argTypes.size() && call->argTypes[i] != nullptr) {
                    TypePtr targetT = resolve(call->argTypes[i], fn_ ? &fn_->typeParams : nullptr);
                    if (targetT && targetT != getInvalid()) {
                        if (!equal(actualT, targetT) && !isEscapeHatch(actualT)) {
                            std::cerr << filename_ << ":" << call->token.line << ":" << call->token.column
                                      << ": warning: implicit FFI conversion of argument " << (i + 1)
                                      << " in call to '" << id->value << "' from "
                                      << actualT->toString() << " to " << targetT->toString() << "\n";
                        }
                        paramT = targetT;
                        pDecl->typeAnnotation = call->argTypes[i];
                    }
                }
                if (!pDecl->typeAnnotation) {
                    synthesizedTypeNames_.push_back(paramT->toString());
                    auto ta = std::make_shared<ast::TypeAnnotation>();
                    ta->token = call->token;
                    ta->token.literal = synthesizedTypeNames_.back();
                    ta->types = { synthesizedTypeNames_.back() };
                    pDecl->typeAnnotation = ta;
                }
                extFn->params.push_back(pDecl);
                Param pi;
                pi.name = pDecl->name;
                pi.type = paramT;
                paramInfos.push_back(pi);
            }

            TypePtr retT = expectedReturnHint_ ? expectedReturnHint_ : getInt();
            synthesizedTypeNames_.push_back(retT->toString());
            auto retTa = std::make_shared<ast::TypeAnnotation>();
            retTa->token = call->token;
            retTa->token.literal = synthesizedTypeNames_.back();
            retTa->types = { synthesizedTypeNames_.back() };
            extFn->returnType = retTa;

            synthesizedDecls_.push_back(extFn);

            auto fType = std::make_shared<FuncType>();
            fType->params = std::move(paramInfos);
            fType->ret = retT;

            auto newSym = std::make_shared<Symbol>();
            newSym->kind = SymKind::Func;
            newSym->typ = fType;
            newSym->declared = fType;
            global_->syms[id->value] = newSym;

            types_[call.get()] = retT;
            return retT;
        }

        auto fnT = expr(call->function, sc);
        if (std::dynamic_pointer_cast<ModuleType>(fnT)) {
            const auto& gb = globalBuiltins();
            auto itGlob = gb.find(id->value);
            if (itGlob != gb.end() && itGlob->second) {
                fnT = itGlob->second;
            }
        }
        std::vector<std::pair<std::string, TypePtr>> kwTypes;
        for (const auto& pair : call->kwargs) {
            kwTypes.emplace_back(pair.first, expr(pair.second, sc));
        }
        return checkCallableInvocation(fnT, argTypes, kwTypes, call->token, id->value,
                                       &call->arguments, sc);
    }

    auto fnT = expr(call->function, sc);
    std::vector<TypePtr> argTypes;
    argTypes.reserve(call->arguments.size());
    for (const auto& arg : call->arguments) {
        argTypes.push_back(expr(arg, sc));
    }
    std::vector<std::pair<std::string, TypePtr>> kwTypes;
    for (const auto& pair : call->kwargs) {
        kwTypes.emplace_back(pair.first, expr(pair.second, sc));
    }
    return checkCallableInvocation(fnT, argTypes, kwTypes, call->token, "",
                                   &call->arguments, sc);
}

TypePtr Checker::evalPipe(const std::shared_ptr<ast::PipeExpression>& pipe, const std::shared_ptr<Scope>& sc) {
    auto leftT = expr(pipe->left, sc);
    if (!pipe->right) return getInvalid();
    if (auto call = std::dynamic_pointer_cast<ast::CallExpression>(pipe->right)) {
        auto fnT = expr(call->function, sc);
        std::vector<TypePtr> argTypes;
        argTypes.push_back(leftT);
        for (const auto& arg : call->arguments) {
            argTypes.push_back(expr(arg, sc));
        }
        std::vector<std::pair<std::string, TypePtr>> kwTypes;
        for (const auto& pair : call->kwargs) {
            kwTypes.emplace_back(pair.first, expr(pair.second, sc));
        }
        auto resT = checkCallableInvocation(fnT, argTypes, kwTypes, pipe->token,
                                          call->function ? call->function->tokenLiteral() : "");
        types_[pipe->right.get()] = resT;
        return resT;
    }
    auto fnT = expr(pipe->right, sc);
    return checkCallableInvocation(fnT, {leftT}, {}, pipe->token, pipe->right->tokenLiteral());
}

TypePtr Checker::evalLambda(const std::shared_ptr<ast::LambdaExpression>& lam, const std::shared_ptr<Scope>& sc) {
    auto inner = std::make_shared<Scope>(sc);
    auto ft = std::make_shared<FuncType>();
    for (const auto& p : lam->params) {
        auto pType = p->typeAnnotation ? resolve(p->typeAnnotation) : getAny();
        Param param;
        param.name = p->name;
        param.type = pType;
        param.optional = (p->defaultValue != nullptr);
        ft->params.push_back(param);

        auto sym = std::make_shared<Symbol>();
        sym->kind = SymKind::Param;
        sym->typ = pType;
        sym->declared = pType;
        inner->syms[p->name] = sym;
    }
    ft->ret = lam->body ? expr(lam->body, inner) : getVoid();
    return ft;
}

TypePtr Checker::evalStructInstantiation(const std::shared_ptr<ast::StructInstantiation>& si,
                                         const std::shared_ptr<Scope>& sc) {
    std::vector<TypePtr> argTypes;
    argTypes.reserve(si->args.size());
    for (const auto& a : si->args) {
        argTypes.push_back(expr(a, sc));
    }
    auto it = structs_.find(si->name);
    if (it == structs_.end()) {
        addError(si->token, "unknown struct or class '" + si->name + "'", "declare it before instantiating");
        return getInvalid();
    }
    checkStructConstruction(it->second, argTypes, si->token);
    return it->second;
}

} // namespace ulang::typecheck
