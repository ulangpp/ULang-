// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// libulang.cpp - Implementation of ULang++ Core Compiler DLL

#define BUILDING_ULANG_DLL
#include "libulang.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_set>

#include "ast/ast.h"
#include "codegen/x64/codegen.h"
#include "diag/diagnostic.h"
#include "ir/ir.h"
#include "ir/lower.h"
#include "lexer/lexer.h"
#include "link/elf/elf_writer.h"
#include "link/pe/pe_writer.h"
#include "link/pe/pe_arm64_writer.h"
#include "link/pe/efi_writer.h"
#include "link/pe/efi_arm64_writer.h"
#include "codegen/x86/codegen.h"
#include "codegen/arm64/codegen.h"
#include "link/elf/elf32_writer.h"
#include "link/elf/elf64_arm64_writer.h"
#include "parser/parser.h"
#include "token/token.h"
#include "typecheck/typecheck.h"
#include "mod/mod.h"
#include "mod/dll_mod.h"
#include "cli/colors.h"
#include <filesystem>
#include <cstdlib>

namespace {

constexpr std::string_view kVersion = "ULang++ 2.4.4";
static std::string gExeName = "ulang++";

std::string extractProgramName(const char* argv0) {
    if (!argv0 || !*argv0) return "ulang++";
    std::string s(argv0);
    size_t lastSlash = s.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        s = s.substr(lastSlash + 1);
    }
#ifdef _WIN32
    if (s.size() >= 4 && (s.substr(s.size() - 4) == ".exe" || s.substr(s.size() - 4) == ".EXE")) {
        s = s.substr(0, s.size() - 4);
    }
#endif
    return s.empty() ? "ulang++" : s;
}

int usage() {
    std::cerr
        << "usage: " << gExeName << " <command> [options]\n"
        << "\n"
        << "commands:\n"
        << "  build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] <file>  compile a .upp file\n"
        << "  run <file>                            compile and run a .upp file\n"
        << "  lex [--dump] <file>                   tokenize a .upp file\n"
        << "  parse <file>                          parse and print AST of a .upp file\n"
        << "  check <file>                          typecheck a .upp file\n"
        << "  ir <file>                             emit ULang++ IR for a .upp file\n"
        << "  version                               print compiler version\n";
    return 2;
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return true;
}

std::string hexEncode(std::string_view s) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        out.push_back(kDigits[(c >> 4) & 0x0f]);
        out.push_back(kDigits[c & 0x0f]);
    }
    return out;
}

bool loadImportedModules(std::shared_ptr<ulang::ast::Program> prog,
                         const std::string& currentFilePath,
                         std::unordered_set<std::string>& loaded,
                         bool dllOnlyStd,
                         bool isWinTarget,
                         std::string& errorOut) {
    if (!prog) return true;
    const std::string sharedExt = isWinTarget ? ".dll" : ".so";
    std::vector<std::pair<std::string, std::string>> uses;
    for (const auto& stmt : prog->statements) {
        if (auto* u = dynamic_cast<ulang::ast::UseStatement*>(stmt.get())) {
            std::string modBind = u->alias.empty() ? ulang::mod::bindingName(u->path) : u->alias;
            uses.emplace_back(u->path, std::move(modBind));
        }
    }
    std::vector<std::pair<std::string, std::string>> toLoad;
    for (const auto& [usePath, modBind] : uses) {
        bool isStd = (usePath.rfind("std.", 0) == 0 || usePath.rfind("std/", 0) == 0);
        if (isStd && dllOnlyStd) {
            auto dllPath = ulang::mod::resolveDll(usePath, currentFilePath, sharedExt);
            if (dllPath) {
                std::string key = *dllPath + "|" + modBind;
                if (loaded.insert(key).second) {
                    if (!ulang::mod::loadDllModule(prog, *dllPath, modBind)) {
                        errorOut = "failed to load stdlib shared library '" + *dllPath + "'";
                        return false;
                    }
                }
                continue;
            }
            // No shared library: prefer a source implementation if one exists,
            // otherwise fall back to a compiler-provided builtin module.
            if (auto res = ulang::mod::resolve(usePath, currentFilePath)) {
                const std::string key = res->sourcePath + "|" + modBind;
                if (loaded.insert(key).second) {
                    toLoad.emplace_back(res->sourcePath, modBind);
                }
                continue;
            }
            if (ulang::mod::isPureBuiltinStdModule(usePath) ||
                ulang::mod::isBuiltinStdModule(usePath)) {
                continue;
            }
            errorOut = "stdlib module '" + usePath + "' is not available (no DLL, source, or builtin implementation)";
            return false;
        }
        if ((usePath.size() >= 4 && usePath.compare(usePath.size() - 4, 4, ".dll") == 0) ||
            (usePath.size() >= 3 && usePath.compare(usePath.size() - 3, 3, ".so") == 0)) {
            auto dllPath = ulang::mod::resolveDll(usePath, currentFilePath, sharedExt);
            if (!dllPath) {
                errorOut = "cannot find shared library module '" + usePath + "'";
                return false;
            }
            std::string key = *dllPath + "|" + modBind;
            if (loaded.insert(key).second) {
                if (!ulang::mod::loadDllModule(prog, *dllPath, modBind)) {
                    errorOut = "failed to load shared library module '" + *dllPath + "'";
                    return false;
                }
            }
            continue;
        }
        auto res = ulang::mod::resolve(usePath, currentFilePath);
        if (res) {
            const std::string key = res->sourcePath + "|" + modBind;
            if (loaded.insert(key).second) {
                toLoad.emplace_back(res->sourcePath, modBind);
            }
        } else if (!isStd) {
            auto dllPath = ulang::mod::resolveDll(usePath, currentFilePath, sharedExt);
            if (dllPath) {
                std::string key = *dllPath + "|" + modBind;
                if (loaded.insert(key).second) {
                    if (!ulang::mod::loadDllModule(prog, *dllPath, modBind)) {
                        errorOut = "failed to load shared library module '" + *dllPath + "'";
                        return false;
                    }
                }
            }
        }
    }
    for (const auto& [modFile, modBind] : toLoad) {
        std::ifstream f(modFile);
        if (!f.is_open()) continue;
        std::string modSrc((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        auto modLex = std::make_unique<ulang::lexer::Lexer>(modSrc);
        ulang::parser::Parser modP(std::move(modLex));
        auto modProg = modP.parseProgram();
        if (modProg && modP.syntaxErrors().empty()) {
            // Retain the module's source buffer and string pool so that
            // Token::literal (string_view) views from its tokens remain valid.
            modP.attachToProgram(modProg);
            if (!loadImportedModules(modProg, modFile, loaded, dllOnlyStd, isWinTarget, errorOut)) {
                return false;
            }
            // Move the module's retained buffers into the parent program.
            for (auto& b : modProg->sourceBuffers) {
                prog->sourceBuffers.push_back(std::move(b));
            }
            for (auto& p : modProg->stringPools) {
                prog->stringPools.push_back(std::move(p));
            }
            for (auto& s : modProg->statements) {
                if (auto* fn = dynamic_cast<ulang::ast::FuncDeclaration*>(s.get())) {
                    if (fn->moduleName.empty()) fn->moduleName = modBind;
                }
                prog->statements.push_back(std::move(s));
            }
        }
    }
    return true;
}

int handleLex(const std::vector<std::string>& args) {
    bool dump = false;
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--dump") {
            dump = true;
        } else if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
            std::cerr << "ulang++ lex: unknown option '" << args[i] << "'\n";
            return 2;
        } else if (path.empty()) {
            path = args[i];
        } else {
            std::cerr << "ulang++ lex: expected exactly one input file\n";
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << "ulang++ lex: missing input file\n";
        return 2;
    }
    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ lex: cannot read '" << path << "'\n";
        return 1;
    }
    ulang::lexer::Lexer lexer(source);
    const auto tokens = lexer.tokenize();
    for (const auto& tok : tokens) {
        if (dump) {
            std::cout << ulang::token::kindName(tok.type) << '\t' << tok.line << '\t'
                      << tok.column << '\t' << hexEncode(tok.literal) << '\n';
        } else {
            std::cout << tok.line << ':' << tok.column << " ["
                      << ulang::token::kindName(tok.type) << "] "
                      << tok.literal << '\n';
        }
    }
    return 0;
}

int handleParse(const std::vector<std::string>& args) {
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
            std::cerr << "ulang++ parse: unknown option '" << args[i] << "'\n";
            return 2;
        } else if (path.empty()) {
            path = args[i];
        } else {
            std::cerr << "ulang++ parse: expected exactly one input file\n";
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << "ulang++ parse: missing input file\n";
        return 2;
    }
    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ parse: cannot read '" << path << "'\n";
        return 1;
    }
    auto lex = std::make_unique<ulang::lexer::Lexer>(source);
    ulang::parser::Parser p(std::move(lex));
    auto prog = p.parseProgram();
    if (!p.syntaxErrors().empty()) {
        std::cerr << p.diagnosticReport(path, *source, true);
        return 1;
    }
    if (prog) {
        std::cout << prog->toString();
    }
    return 0;
}

int handleCheck(const std::vector<std::string>& args) {
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
            std::cerr << "ulang++ check: unknown option '" << args[i] << "'\n";
            return 2;
        } else if (path.empty()) {
            path = args[i];
        } else {
            std::cerr << "ulang++ check: expected exactly one input file\n";
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << "ulang++ check: missing input file\n";
        return 2;
    }
    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ check: cannot read '" << path << "'\n";
        return 1;
    }
    auto lex = std::make_unique<ulang::lexer::Lexer>(source);
    ulang::parser::Parser p(std::move(lex));
    auto prog = p.parseProgram();
    if (!p.syntaxErrors().empty()) {
        std::cerr << p.diagnosticReport(path, *source, true);
        return 1;
    }

    std::unordered_set<std::string> loadedFiles;
    loadedFiles.insert(path);
    std::string modErr;
#ifdef _WIN32
    bool checkIsWin = true;
    bool checkDllStd = ulang::mod::findStdDllDir(path, ".dll").has_value();
#else
    bool checkIsWin = false;
    bool checkDllStd = ulang::mod::findStdDllDir(path, ".so").has_value();
#endif
    if (!loadImportedModules(prog, path, loadedFiles, checkDllStd, checkIsWin, modErr)) {
        std::cerr << "ulang++ check error: " << modErr << '\n';
        return 1;
    }

    ulang::typecheck::Checker c(path, *source);
    auto errs = c.check(prog);
    if (!errs.empty()) {
        std::cerr << ulang::diag::formatReport(path, *source, errs, true);
        return 1;
    }
    std::cout << "OK: " << path << " passed typecheck\n";
    return 0;
}

int handleIR(const std::vector<std::string>& args) {
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
            std::cerr << "ulang++ ir: unknown option '" << args[i] << "'\n";
            return 2;
        } else if (path.empty()) {
            path = args[i];
        } else {
            std::cerr << "ulang++ ir: expected exactly one input file\n";
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << "ulang++ ir: missing input file\n";
        return 2;
    }
    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ ir: cannot read '" << path << "'\n";
        return 1;
    }
    auto lex = std::make_unique<ulang::lexer::Lexer>(source);
    ulang::parser::Parser p(std::move(lex));
    auto prog = p.parseProgram();
    if (!p.syntaxErrors().empty()) {
        std::cerr << p.diagnosticReport(path, *source, true);
        return 1;
    }

    std::unordered_set<std::string> loadedFiles;
    loadedFiles.insert(path);
    std::string modErr;
    if (!loadImportedModules(prog, path, loadedFiles, false, true, modErr)) {
        std::cerr << "ulang++ ir error: " << modErr << '\n';
        return 1;
    }

    ulang::typecheck::Checker c(path, *source);
    auto errs = c.check(prog);
    if (!errs.empty()) {
        std::cerr << ulang::diag::formatReport(path, *source, errs, true);
        return 1;
    }
    auto irRes = ulang::ir::lower(prog, c);
    if (!irRes.ok()) {
        std::cerr << "ulang++ ir error: " << irRes.error << '\n';
        return 1;
    }
    if (irRes.program) {
        std::cout << irRes.program->toString();
    }
    return 0;
}

int handleBuild(const std::vector<std::string>& args) {
    std::string path;
    std::string outPath;
    std::string target = "windows/amd64";
    std::string arch = "x86_64";
    bool noConsole = false;
    bool buildDll = false;
#ifndef _WIN32
    target = "linux/amd64";
#endif

    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "-h" || args[i] == "--help") {
            usage();
            return 0;
        } else if (args[i] == "-o" && i + 1 < args.size()) {
            outPath = args[++i];
        } else if (args[i] == "--target" && i + 1 < args.size()) {
            target = args[++i];
        } else if (args[i] == "--arch" && i + 1 < args.size()) {
            arch = args[++i];
        } else if (args[i] == "--gui" || args[i] == "--no-console") {
            noConsole = true;
        } else if (args[i] == "--dll" || args[i] == "--shared") {
            buildDll = true;
        } else if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
            std::cerr << "ulang++ build: unknown option '" << args[i] << "'\n";
            return 2;
        } else if (path.empty()) {
            path = args[i];
        } else {
            std::cerr << "ulang++ build: expected exactly one input file\n";
            return 2;
        }
    }
    if (path.empty()) {
        std::cerr << "ulang++ build: missing input file\n";
        return 2;
    }

    if (target.find("dll") != std::string::npos || target == "so") {
        buildDll = true;
        if (target == "dll") target = "windows/amd64";
        if (target == "so") target = "linux/amd64";
    }
    if (!outPath.empty()) {
        if (outPath.size() >= 4 && outPath.compare(outPath.size() - 4, 4, ".dll") == 0) {
            buildDll = true;
            target = "windows/amd64";
        } else if (outPath.size() >= 3 && outPath.compare(outPath.size() - 3, 3, ".so") == 0) {
            buildDll = true;
            if (target.find("windows") != std::string::npos) target = "linux/amd64";
        }
    }
    if (outPath.empty()) {
        std::string base = path;
        size_t lastDot = base.rfind('.');
        if (lastDot != std::string::npos) {
            base = base.substr(0, lastDot);
        }
        if (buildDll) {
            outPath = base + ((target.find("windows") != std::string::npos) ? ".dll" : ".so");
        } else if (target.find("windows") != std::string::npos) {
            outPath = base + ".exe";
        } else {
            outPath = base;
        }
    }

    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ build: cannot read '" << path << "'\n";
        return 1;
    }

    auto lex = std::make_unique<ulang::lexer::Lexer>(source);
    ulang::parser::Parser p(std::move(lex));
    auto prog = p.parseProgram();
    if (!p.syntaxErrors().empty()) {
        std::cerr << p.diagnosticReport(path, *source, true);
        return 1;
    }

    bool isEfi = (target.find("efi") != std::string::npos || target.find("uefi") != std::string::npos);
    bool isWin = (target.find("windows") != std::string::npos);
    bool isDll = buildDll;
    bool isFreestanding = (target.find("baremetal") != std::string::npos || target.find("freestanding") != std::string::npos || target.find("kernel") != std::string::npos);
    bool isRawBin = (target.find("raw") != std::string::npos || target.find("bin") != std::string::npos);
    bool isArm64 = (arch.find("arm64") != std::string::npos || arch.find("aarch64") != std::string::npos ||
                    target.find("arm64") != std::string::npos || target.find("aarch64") != std::string::npos);

    size_t rootStmtCount = prog->statements.size();
    std::unordered_set<std::string> loadedFiles;
    loadedFiles.insert(path);
    std::string modErr;
    bool dllOnlyStd = (!isFreestanding && !isEfi && !isArm64);
    if (!loadImportedModules(prog, path, loadedFiles, dllOnlyStd, isWin, modErr)) {
        std::cerr << "ulang++ build error: " << modErr << '\n';
        return 1;
    }

    ulang::typecheck::Checker c(path, *source);
    auto errs = c.check(prog);
    if (!errs.empty()) {
        std::cerr << ulang::diag::formatReport(path, *source, errs, true);
        return 1;
    }

    auto irRes = ulang::ir::lower(prog, c);
    if (!irRes.ok()) {
        std::cerr << "ulang++ build error: " << irRes.error << '\n';
        return 1;
    }
    if (isArm64) {
        ulang::codegen::arm64::CodeGenerator cgArm;
        auto artArm = cgArm.generate(*irRes.program);
        bool armOk = false;
        const char* armLabel = "arm64";
        if (isEfi) {
            armOk = ulang::link::efi_arm64::linkEFIApp_ARM64(artArm, outPath);
            armLabel = "arm64 efi";
        } else if (isFreestanding) {
            if (isRawBin) {
                armOk = ulang::link::elf_arm64::linkRawBinary_ARM64(artArm, outPath);
                armLabel = "arm64 raw";
            } else {
                armOk = ulang::link::elf_arm64::linkFreestandingELF_ARM64(artArm, outPath);
                armLabel = "arm64 freestanding elf";
            }
        } else if (isWin) {
            armOk = ulang::link::pe_arm64::linkPE_ARM64(artArm, outPath, false);
            armLabel = "arm64 pe";
        } else {
            armOk = ulang::link::elf_arm64::linkELF64_ARM64(artArm, outPath);
            armLabel = "arm64 elf";
        }
        if (!armOk) {
            std::cerr << "ulang++ build error: failed to write " << armLabel << " output '" << outPath << "'\n";
            return 1;
        }
        std::cout << "[OK] compiled " << path << " -> " << outPath << " (" << armLabel << ")\n";
        return 0;
    }

    ulang::codegen::x64::ABI abi = (isWin || isEfi) ? ulang::codegen::x64::ABI::Win64 : ulang::codegen::x64::ABI::SysV;
    bool is32 = (arch.find("x86_32") != std::string::npos || arch.find("i386") != std::string::npos ||
                 target.find("x86_32") != std::string::npos || target.find("i386") != std::string::npos);
    if (is32 && !isWin && !isEfi) {
        ulang::codegen::x86::CodeGenerator32 cg32;
        auto art32 = cg32.generate(*irRes.program);
        bool ok32 = ulang::link::elf32::linkELF32(art32, outPath);
        if (!ok32) {
            std::cerr << "ulang++ build error: failed to write x86-32 ELF '" << outPath << "'\n";
            return 1;
        }
        std::cout << "[OK] compiled " << path << " -> " << outPath << " (x86-32)\n";
        return 0;
    }

    bool picStrings = ((isWin || buildDll) && !isEfi && !isFreestanding);
    ulang::codegen::x64::CodeGenerator cg(abi, picStrings);
    auto art = cg.generate(*irRes.program);

    bool ok = false;
    if (isEfi) {
        ok = ulang::link::efi::linkEFIApp(art, outPath);
    } else if (isFreestanding) {
        if (isRawBin) {
            ok = ulang::link::elf::linkRawBinary(art, outPath);
        } else {
            ok = ulang::link::elf::linkMultibootELF(art, outPath, arch);
        }
    } else if (isDll && isWin) {
        std::string dllFileName = std::filesystem::path(outPath).filename().string();
        auto exports = ulang::mod::collectModuleExports(*prog, rootStmtCount);
        auto meta = ulang::mod::serializeModuleMetadata(*prog, rootStmtCount, dllFileName);
        ok = ulang::link::pe::linkPEDLL(art, outPath, dllFileName, exports, meta);
    } else if (isDll && !isWin) {
        std::string soFileName = std::filesystem::path(outPath).filename().string();
        auto dllExports = ulang::mod::collectModuleExports(*prog, rootStmtCount);
        std::vector<ulang::link::elf::ELFExport> elfExports;
        for (const auto& ex : dllExports) {
            elfExports.push_back({ex.irFuncName, ex.exportName});
        }
        auto meta = ulang::mod::serializeModuleMetadata(*prog, rootStmtCount, soFileName);
        ok = ulang::link::elf::linkELFSO(art, outPath, soFileName, elfExports, meta);
    } else if (isWin) {
        ok = ulang::link::pe::linkPE(art, outPath, noConsole);
    } else {
        ok = ulang::link::elf::linkELF(art, outPath);
    }

    if (!ok) {
        std::cerr << "ulang++ build error: failed to write output file '" << outPath << "'\n";
        return 1;
    }

    std::cout << "[OK] compiled " << path << " -> " << outPath << '\n';
    return 0;
}

int handleRun(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        return usage();
    }
    std::string path = args[1];
    std::string tmpExe = "temp_ulang_run.exe";
#ifndef _WIN32
    tmpExe = "./temp_ulang_run";
#endif

    std::vector<std::string> buildArgs = {"build", "-o", tmpExe, path};
    int bRes = handleBuild(buildArgs);
    if (bRes != 0) {
        return bRes;
    }

#ifdef _WIN32
    {
        auto rtDirs = ulang::mod::findRuntimeDllDirs(path, ".dll");
        if (!rtDirs.empty()) {
            const char* oldPath = std::getenv("PATH");
            std::string newPath;
            for (const auto& d : rtDirs) {
                if (!newPath.empty()) newPath += ';';
                newPath += d;
            }
            if (oldPath && *oldPath) newPath += std::string(";") + oldPath;
            _putenv_s("PATH", newPath.c_str());
        }
    }
#else
    {
        std::string chmodCmd = "chmod +x \"" + tmpExe + "\"";
        (void)std::system(chmodCmd.c_str());
    }
    {
        auto rtDirs = ulang::mod::findRuntimeDllDirs(path, ".so");
        if (!rtDirs.empty()) {
            const char* oldLd = std::getenv("LD_LIBRARY_PATH");
            std::string newLd;
            for (const auto& d : rtDirs) {
                if (!newLd.empty()) newLd += ':';
                newLd += d;
            }
            if (oldLd && *oldLd) newLd += std::string(":") + oldLd;
            setenv("LD_LIBRARY_PATH", newLd.c_str(), 1);
        }
    }
#endif
    int runCode = std::system(tmpExe.c_str());
    std::remove(tmpExe.c_str());
    return runCode;
}

} // namespace

extern "C" {

ULANG_API const char* ulang_version() {
    return kVersion.data();
}

ULANG_API int ulang_main(int argc, char** argv) {
    ulang::cli::installColors();
    if (argc > 0 && argv && argv[0]) {
        gExeName = extractProgramName(argv[0]);
    }
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty()) {
        std::cout << "ULang++ Compiler v2.4.4\n\n";
        std::cerr << "FATAL: no input file\n";
        std::cerr << "use --help to see more\n";
        return 1;
    }
    const std::string& command = args[0];
    if (command == "-h" || command == "--help" || command == "help") {
        usage();
        return 0;
    }
    if (command == "version" || command == "--version" || command == "-v") {
        std::cout << kVersion << '\n';
        return 0;
    }
    if (command == "lex") {
        return handleLex(args);
    }
    if (command == "parse") {
        return handleParse(args);
    }
    if (command == "check") {
        return handleCheck(args);
    }
    if (command == "ir") {
        return handleIR(args);
    }
    if (command == "build") {
        return handleBuild(args);
    }
    if (command == "run") {
        return handleRun(args);
    }
    std::cerr << gExeName << ": unknown command '" << command << "'\n";
    return usage();
}

ULANG_API int ulang_compile_file(const char* src_path, const char* out_path, const char* target) {
    std::vector<std::string> args = {"build"};
    if (out_path && *out_path) {
        args.push_back("-o");
        args.push_back(out_path);
    }
    if (target && *target) {
        args.push_back("--target");
        args.push_back(target);
    }
    args.push_back(src_path);
    return handleBuild(args);
}

ULANG_API int ulang_check_file(const char* src_path) {
    std::vector<std::string> args = {"check", src_path};
    return handleCheck(args);
}

}
