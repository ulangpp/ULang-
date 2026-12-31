// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// CLI scaffolding: lex, parse, version, build, run.
// Also serves as the libulang.dll entry point with C API exports.

#include "libulang.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_set>
#include <chrono>
#include <iomanip>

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
#include "cli/colors.h"
#include "codegen/x86/codegen.h"
#include "codegen/arm64/codegen.h"
#include "link/elf/elf32_writer.h"
#include "link/elf/elf64_arm64_writer.h"
#include "parser/parser.h"
#include "pkg/pkg.h"
#include "token/token.h"
#include "typecheck/typecheck.h"
#include "mod/mod.h"
#include "mod/dll_mod.h"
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
            std::string usePath = u->path;
            // Bare angle-bracket includes follow C++ convention for bundled
            // standard modules: <io> resolves as std.io. Quoted paths remain
            // project-relative unless they name a known standard module.
            if (u->isInclude && usePath.find('/') == std::string::npos &&
                usePath.find('\\') == std::string::npos && usePath.rfind("std.", 0) != 0) {
                const std::string stdPath = "std." + usePath;
                if (ulang::mod::resolve(stdPath, currentFilePath) ||
                    ulang::mod::isBuiltinStdModule(stdPath)) {
                    usePath = stdPath;
                }
            }
            std::string modBind = u->alias.empty() ? ulang::mod::bindingName(usePath) : u->alias;
            uses.emplace_back(std::move(usePath), std::move(modBind));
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
            // Deduplicate by (source file, binding name): the same file may be
            // included under several aliases, each of which needs its own
            // module binding in the importing program.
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
        auto modSrc = std::make_shared<std::string>(
            (std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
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

struct PassTimer {
    bool enabled{false};
    explicit PassTimer(bool en = false) : enabled(en) {}
    using Clock = std::chrono::steady_clock;
    Clock::time_point totalStart{Clock::now()};
    Clock::time_point stageStart{totalStart};
    std::vector<std::pair<std::string, double>> stages;

    void begin() {
        if (!enabled) return;
        stageStart = Clock::now();
    }

    void end(const char* name) {
        if (!enabled) return;
        auto now = Clock::now();
        double us = std::chrono::duration<double, std::micro>(now - stageStart).count();
        stages.emplace_back(name, us);
        stageStart = now;
    }

    void printReport() const {
        if (!enabled || stages.empty()) return;
        double totalUs = std::chrono::duration<double, std::micro>(Clock::now() - totalStart).count();
        if (totalUs <= 0.0) totalUs = 1.0;
        std::cerr << "\n=== ULang++ Compilation Pass Timings ===\n";
        for (const auto& [name, us] : stages) {
            double pct = (us * 100.0) / totalUs;
            std::cerr << "  " << std::left << std::setw(22) << name
                      << std::right << std::setw(10) << std::fixed << std::setprecision(1) << us << " us"
                      << "  (" << std::setw(6) << std::setprecision(2) << (us / 1000.0) << " ms, "
                      << std::setw(5) << std::setprecision(1) << pct << "%)\n";
        }
        std::cerr << "  ------------------------------------------------\n"
                  << "  " << std::left << std::setw(22) << "Total"
                  << std::right << std::setw(10) << std::fixed << std::setprecision(1) << totalUs << " us"
                  << "  (" << std::setw(6) << std::setprecision(2) << (totalUs / 1000.0) << " ms, 100.0%)\n\n";
    }
};

int usage() {
    std::cerr
        << "usage: " << gExeName << " <command> [options]\n"
        << "\n"
        << "commands:\n"
        << "  build [options] <file>                compile a .upp file (-o, --target, --arch, --gui, --dll, -OH, -OM, -e <isa>, --dump-ir, --time-passes)\n"
        << "  run [--time-passes] <file>            compile and run a .upp file\n"
        << "  lex [--dump] <file>                   tokenize a .upp file\n"
        << "  parse <file>                          parse and print AST of a .upp file\n"
        << "  check <file>                          typecheck a .upp file\n"
        << "  ir [--no-opt] <file>                  lower, optimize, and print ULang++ IR\n"
        << "  lib <cmd> [args...]                   manage local ULang++ libraries (init, build, install, ...)\n"
        << "  version                               print compiler version\n"
        << "  init [<name>]                        Initialize a new ulang.toml package manifest\n"
        << "  install [<pkg>[@ver]... | -r <file>] Install packages or dependencies from ulang.toml\n"
        << "  update [<pkg>...] [--dry-run]        Update installed packages to latest tags\n"
        << "  uninstall <pkg>... [--purge]         Remove installed packages (and cache with --purge)\n"
        << "  list [--tree | --outdated]           List installed packages or dependency tree\n"
        << "  freeze [-o <file>]                   Output installed packages in pkg@ver format\n"
        << "  info <pkg>[@ver] [-c <repo>]         Show remote package metadata without cloning\n"
        << "  cache (clean | path | verify)        Manage global package cache\n"
        << "  search <query> [-o <off>] [-l <lim>] Search packages on GitHub (topic: ulang-package)\n"
        << "  --help-all                            show detailed help for all commands and options\n";
    return 2;
}

int usageAll() {
    std::cerr
        << "ULang++ Compiler - Full Help\n"
        << "================================\n\n"
        << "OVERVIEW\n"
        << "-------\n"
        << "ULang++ is a modern programming language compiler that compiles .upp source files\n"
        << "to native binaries (ELF for Linux/BSD, PE for Windows, EFI for UEFI, Multiboot for OS dev).\n\n"
        << "USAGE\n"
        << "-----\n"
        << "  ulang++ <command> [options] <file>\n\n"
        << "COMMANDS\n"
        << "-------\n"
        << "  build\n"
        << "    Compile a .upp source file to a native binary.\n"
        << "    Usage: ulang++ build [options] <file.upp>\n\n"
        << "    Options:\n"
        << "      -o <output>              Specify output filename (default: <file>.exe on Windows, <file> on Linux)\n"
        << "      --target <t>            Target platform: windows/amd64, linux/amd64, windows/arm64, linux/arm64\n"
        << "                              (default: platform native)\n"
        << "      --arch <arch>           Architecture: x86_64, x86_32, arm64 (default: x86_64)\n"
        << "      --gui                    Build as GUI application (Windows only)\n"
        << "      --gui / --no-console     Build as Windows GUI application (no console window)\n"
        << "      --dll                    Build as shared library (.dll on Windows, .so on Linux)\n"
        << "      --shared                 Alias for --dll\n"
        << "      --static-std             Force source/builtin stdlib (disable DLL stdlib path)\n"
        << "      --shared-std             On Linux, opt into .so stdlib modules\n"
        << "      -OH / --opt-high         High optimization level\n"
        << "      -OM / --opt-max          Maximum optimization level (including SIMD when available)\n"
        << "      -e <isa>                 Enable ISA extensions: sse2, sse3, sse4[.1], sse4.2, avx2, avx512\n"
        << "      --dump-ir                Print optimized IR to stdout\n"
        << "      --time-passes            Print per-pass timings to stderr\n"
        << "    Targets are selected with --target; there are no --efi/--multiboot/--freestanding flags.\n"
        << "\n"
        << "  run\n"
        << "    Compile and run a .upp file in one step using a temporary executable.\n"
        << "    Usage: ulang++ run [--time-passes] <file.upp>\n\n"
        << "  lex\n"
        << "    Tokenize a .upp file and display tokens.\n"
        << "    Usage: ulang++ lex [--dump] <file.upp>\n"
        << "    Options:\n"
        << "      --dump                   Output kind<TAB>line<TAB>column<TAB>hex-bytes\n"
        << "      Without --dump, outputs human-readable token format\n\n"
        << "  parse\n"
        << "    Parse a .upp file and print the Abstract Syntax Tree (AST).\n"
        << "    Usage: ulang++ parse <file.upp>\n"
        << "    Useful for debugging parser issues and understanding code structure\n\n"
        << "  check\n"
        << "    Typecheck a .upp file without generating code.\n"
        << "    Usage: ulang++ check <file.upp>\n"
        << "    Performs type checking and reports type errors, but does not compile\n"
        << "    Useful for quickly verifying code correctness\n\n"
        << "  ir\n"
        << "    Emit ULang++ Intermediate Representation (IR) for a .upp file.\n"
        << "    Usage: ulang++ ir [--no-opt] <file.upp>\n"
        << "    IR is an internal representation used for optimization before code generation.\n"
        << "    --no-opt skips the optimizer and prints lowered IR directly.\n\n"
        << "  package commands (ulang.toml / ulang.lock)\n"
        << "    init [-n <name>]                     Create a package manifest (and hello stub)\n"
        << "    install [<pkg>[@ver]... | -r <file>] Install packages or manifest dependencies\n"
        << "    update [<pkg>...] [--dry-run]        Update packages to latest tags\n"
        << "    uninstall <pkg>... [--purge]         Remove installed packages/cache entries\n"
        << "    list [--tree | --outdated]           List installed packages or available updates\n"
        << "    freeze [-o <file>]                   Output installed packages as name@version\n"
        << "    info <pkg>[@ver] [-c <repo>]         Show remote package metadata\n"
        << "    cache (clean | path | verify)        Manage package cache\n"
        << "    search <query> [-o <off>] [-l <lim>] Search GitHub topic ulang-package\n\n"
        << "  version\n"
        << "    Print the compiler version.\n"
        << "    Usage: ulang++ version or ulang++ --version\n"
        << "    Output: ULang++ <version>\n\n"
        << "  --help-all\n"
        << "    Show this comprehensive help message.\n"
        << "    Usage: ulang++ --help-all\n\n"
        << "TARGET PLATFORMS\n"
        << "---------------\n"
        << "  windows/amd64           Windows 64-bit (PE format)\n"
        << "  windows/arm64           Windows ARM64 (PE format)\n"
        << "  linux/amd64             Linux 64-bit (ELF format)\n"
        << "  linux/arm64             Linux ARM64 (ELF format)\n"
        << "  targets are substring-matched:\n"
        << "    targets containing efi/uefi select UEFI application output\n"
        << "    targets containing freestanding/baremetal/kernel select the freestanding branch\n"
        << "      (x86-64 calls the Multiboot ELF writer; ARM64 writes freestanding ELF; raw/bin suffix -> raw)\n"
        << "    linux/amd64/multiboot and similar names without freestanding currently use the hosted path\n"
        << "\n"
        << "ARCHITECTURES\n"
        << "------------\n"
        << "  x86_64                   64-bit x86 architecture (default)\n"
        << "  x86_32                   32-bit x86 architecture (legacy 32-bit)\n"
        << "  arm64                    ARM64 architecture (AArch64)\n"
        << "\n"
        << "OUTPUT FORMATS\n"
        << "-------------\n"
        << "  Executable (.exe)        Native executable for the target platform\n"
        << "  Shared Library (.dll/.so) Shared library for dynamic linking\n"
        << "  EFI Application          UEFI bootable executable for firmware\n"
        << "  Multiboot ELF           Bootable ELF for GRUB Multiboot specification\n"
        << "\n"
        << "EXAMPLES\n"
        << "--------\n"
        << "  # Compile a simple program\n"
        << "  ulang++ build hello.upp\n"
        << "\n"
        << "  # Compile with custom output name\n"
        << "  ulang++ build -o myapp hello.upp\n"
        << "\n"
        << "  # Compile for Linux 64-bit\n"
        << "  ulang++ build --target linux/amd64 hello.upp\n"
        << "\n"
        << "  # Compile as shared library\n"
        << "  ulang++ build --dll mylib.upp\n"
        << "\n"
        << "  # Compile and run\n"
        << "  ulang++ run hello.upp\n"
        << "\n"
        << "  # Typecheck only\n"
        << "  ulang++ check myapp.upp\n"
        << "\n"
        << "  # View IR\n"
        << "  ulang++ ir myapp.upp\n"
        << "\n"
        << "  # Compile for UEFI\n"
        << "  ulang++ build --target windows/amd64/efi boot.upp\n"
        << "\n"
        << "  # Compile for bare-metal OS development (freestanding x86-64 -> Multiboot ELF)\n"
        << "  ulang++ build --target linux/amd64/freestanding kernel.upp\n"
        << "\n"
        << "  # Compile 32-bit x86 binary\n"
        << "  ulang++ build --arch x86_32 --target linux/amd64 app.upp\n"
        << "\n"
        << "OPTIMIZATIONS\n"
        << "------------\n"
        << "Default: constant folding, algebraic identities, strength reduction, SROA, copy propagation,\n"
        << "  dead code elimination, CFG simplification, local CSE, LICM, direct TCO + modulo-addition,\n"
        << "  small-function inlining, block merging and register compaction.\n"
        << "  -OH/--opt-high adds constant-loop full unrolling, 4x large scalar-loop unrolling and larger inlining.\n"
        << "  -OM/--opt-max adds self-recursive small-function inlining/unrolling and SIMD vectorization.\n"
        << "  -e <isa> enables SIMD vectorization and target ISA codegen (x86-64 only: sse2..avx512).\n"
        << "See OPTIMIZATIONS.md for exact pass conditions and caveats.\n"
        << "\n"
        << "ASYNC/AWAIT\n"
        << "-----------\n"
        << "  async func myFunc() -> int { ... }\n"
        << "  result := await myFunc()\n"
        << "  x64 backend emits cooperative async runtime helpers; std.asyncio exposes task/channel APIs.\n"
        << "\n"
        << "For more information, see the documentation at:\n"
        << "  https://github.com/ulangpp/ULang-\n";
    return 0;
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in),
               std::istreambuf_iterator<char>());
    return true;
}

std::string hexEncode(std::string_view bytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (unsigned char c : bytes) {
        out.push_back(kHex[c >> 4]);
        out.push_back(kHex[c & 0x0F]);
    }
    return out;
}

void dumpTokens(const std::vector<ulang::token::Token>& tokens) {
    for (const auto& tok : tokens) {
        std::cout << ulang::token::kindName(tok.type) << '\t' << tok.line << '\t'
                  << tok.column << '\t' << hexEncode(tok.literal) << '\n';
    }
}

void printTokens(const std::vector<ulang::token::Token>& tokens) {
    for (const auto& tok : tokens) {
        std::cout << tok.toString() << '\n';
    }
}

int handleLex(const std::vector<std::string>& args) {
    bool dump = false;
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--dump") {
            dump = true;
        } else if (args[i] == "-h" || args[i] == "--help") {
            usage();
            return 0;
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
        return usage();
    }

    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ lex: cannot read '" << path << "'\n";
        return 1;
    }

    ulang::lexer::Lexer lexer(source);
    const auto tokens = lexer.tokenize();
    if (dump) {
        dumpTokens(tokens);
    } else {
        printTokens(tokens);
    }
    return 0;
}

int handleParse(const std::vector<std::string>& args) {
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "-h" || args[i] == "--help") {
            usage();
            return 0;
        } else if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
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
        return usage();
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
        if (args[i] == "-h" || args[i] == "--help") {
            usage();
            return 0;
        } else if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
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
        return usage();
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
    bool checkDllStd = false;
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
    bool noOpt = false;
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--no-opt") {
            noOpt = true;
        } else if (args[i] == "-h" || args[i] == "--help") {
            usage();
            return 0;
        } else if (!args[i].empty() && args[i][0] == '-' && args[i] != "-") {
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
        return usage();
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
#ifdef _WIN32
    bool irIsWin = true;
#else
    bool irIsWin = false;
#endif
    if (!loadImportedModules(prog, path, loadedFiles, false, irIsWin, modErr)) {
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
        if (!irRes.diagnostics.empty()) {
            std::cerr << ulang::diag::formatReport(path, *source, irRes.diagnostics, true);
        } else {
            std::cerr << "ulang++ build error: " << irRes.error << '\n';
        }
        return 1;
    }
    if (!noOpt) {
        ulang::ir::optimize(*irRes.program);
    }

    std::cout << irRes.program->toString();
    return 0;
}


int handleBuild(const std::vector<std::string>& args) {
    std::string path;
    std::string outPath;
    std::string target = "windows/amd64";
    std::string arch = "x86_64";
    bool noConsole = false;
    bool buildDll = false;
    bool staticStd = false;
    bool sharedStd = false;
    bool timePasses = false;
    bool dumpIr = false;
    ulang::ir::OptLevel optLevel = ulang::ir::OptLevel::Default;
    std::uint32_t cpuIsa = ulang::ir::ISA_BASE;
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
        } else if (args[i] == "--shared-std") {
            sharedStd = true;
        } else if (args[i] == "--static-std") {
            staticStd = true;
        } else if (args[i] == "--time-passes") {
            timePasses = true;
        } else if (args[i] == "--dump-ir") {
            dumpIr = true;
        } else if (args[i] == "-OH" || args[i] == "--opt-high") {
            optLevel = ulang::ir::OptLevel::High;
        } else if (args[i] == "-OM" || args[i] == "--opt-max") {
            optLevel = ulang::ir::OptLevel::Max;
        } else if (args[i] == "-e" && i + 1 < args.size()) {
            std::string ext = args[++i];
            if (ext == "sse2") cpuIsa |= ulang::ir::ISA_SSE2;
            else if (ext == "sse3") cpuIsa |= (ulang::ir::ISA_SSE2 | ulang::ir::ISA_SSE3);
            else if (ext == "sse4" || ext == "sse4.1") cpuIsa |= (ulang::ir::ISA_SSE2 | ulang::ir::ISA_SSE3 | ulang::ir::ISA_SSE4_1);
            else if (ext == "sse4.2") cpuIsa |= (ulang::ir::ISA_SSE2 | ulang::ir::ISA_SSE3 | ulang::ir::ISA_SSE4_1 | ulang::ir::ISA_SSE4_2);
            else if (ext == "avx2") cpuIsa |= (ulang::ir::ISA_SSE2 | ulang::ir::ISA_SSE3 | ulang::ir::ISA_SSE4_1 | ulang::ir::ISA_SSE4_2 | ulang::ir::ISA_AVX2);
            else if (ext == "avx512") cpuIsa |= (ulang::ir::ISA_SSE2 | ulang::ir::ISA_SSE3 | ulang::ir::ISA_SSE4_1 | ulang::ir::ISA_SSE4_2 | ulang::ir::ISA_AVX2 | ulang::ir::ISA_AVX512);
            else {
                std::cerr << "ulang++ build: unknown ISA extension '" << ext << "'\n";
                return 2;
            }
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
        return usage();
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
        size_t lastDot = base.find_last_of('.');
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

    PassTimer timer(timePasses);
    timer.begin();
    auto source = std::make_shared<std::string>();
    if (!readFile(path, *source)) {
        std::cerr << "ulang++ build: cannot read '" << path << "'\n";
        return 1;
    }
    timer.end("1. Read Source");

    timer.begin();
    auto lex = std::make_unique<ulang::lexer::Lexer>(source);
    ulang::parser::Parser p(std::move(lex));
    auto prog = p.parseProgram();
    if (!p.syntaxErrors().empty()) {
        std::cerr << p.diagnosticReport(path, *source, true);
        return 1;
    }
    timer.end("2. Lex & Parse");

    timer.begin();
    bool isEfi = (target.find("efi") != std::string::npos || target.find("uefi") != std::string::npos);
    bool isWin = (target.find("windows") != std::string::npos);
    bool isFreestanding = (target.find("baremetal") != std::string::npos || target.find("freestanding") != std::string::npos || target.find("kernel") != std::string::npos);
    bool isRawBin = (target.find("raw") != std::string::npos || target.find("bin") != std::string::npos);
    bool isArm64 = (arch.find("arm64") != std::string::npos || arch.find("aarch64") != std::string::npos ||
                    target.find("arm64") != std::string::npos || target.find("aarch64") != std::string::npos);

    size_t rootStmtCount = prog->statements.size();
    std::unordered_set<std::string> loadedFiles;
    loadedFiles.insert(path);
    std::string modErr;
    // Linux programs compile the stdlib from source by default: they need no .so at
    // run time, and the current ELF .so path miscompiles some modules (crypto).
    bool dllOnlyStd = (!isFreestanding && !isEfi && !isArm64 && !staticStd && (isWin || sharedStd));
    if (!loadImportedModules(prog, path, loadedFiles, dllOnlyStd, isWin, modErr)) {
        std::cerr << "ulang++ build error: " << modErr << '\n';
        return 1;
    }
    timer.end("3. Module Imports");

    timer.begin();
    ulang::typecheck::Checker c(path, *source);
    auto errs = c.check(prog);
    if (!errs.empty()) {
        std::cerr << ulang::diag::formatReport(path, *source, errs, true);
        return 1;
    }
    timer.end("4. Typecheck");

    timer.begin();
    ulang::ir::LowerOptions lowerOpts;
    lowerOpts.targetOs = isWin ? "windows"
                               : (target.find("linux") != std::string::npos ? "linux"
                                                                            : (isEfi ? "uefi" : "freestanding"));
    lowerOpts.targetArch = isArm64 ? "arm64"
                                   : ((arch == "x86_32" || arch == "i386") ? "x86_32" : "x86_64");
    lowerOpts.exePath = outPath;
    auto irRes = ulang::ir::lower(prog, c, lowerOpts);
    if (!irRes.ok()) {
        if (!irRes.diagnostics.empty()) {
            std::cerr << ulang::diag::formatReport(path, *source, irRes.diagnostics, true);
        } else {
            std::cerr << "ulang++ build error: " << irRes.error << '\n';
        }
        return 1;
    }
    timer.end("5. IR Lowering");

    timer.begin();
    ulang::ir::OptimizeOptions optOpts{optLevel, cpuIsa};
    ulang::ir::optimize(*irRes.program, optOpts);
    timer.end("6. IR Optimize");

    if (dumpIr) {
        std::cout << "=== Optimized IR ===\n" << irRes.program->toString() << "====================\n";
    }

    timer.begin();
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
            armOk = ulang::link::pe_arm64::linkPE_ARM64(artArm, outPath, noConsole);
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
    timer.end("7. Codegen (x64)");

    timer.begin();
    bool is32 = (arch.find("x86_32") != std::string::npos || arch.find("i386") != std::string::npos ||
                 target.find("x86_32") != std::string::npos || target.find("i386") != std::string::npos);
    if (is32 && !isWin && !isEfi) {
        ulang::codegen::x86::CodeGenerator32 cg32;
        auto art32 = cg32.generate(*irRes.program);
        if (!ulang::link::elf32::linkELF32(art32, outPath)) {
            std::cerr << "ulang++ build error: failed to write x86-32 ELF '" << outPath << "'\n";
            return 1;
        }
        std::cout << "[OK] compiled " << path << " -> " << outPath << " (x86-32)\n";
        return 0;
    }

    ulang::codegen::x64::ABI abi = (isWin || isEfi) ? ulang::codegen::x64::ABI::Win64 : ulang::codegen::x64::ABI::SysV;
    bool picStrings = ((isWin || buildDll) && !isEfi && !isFreestanding);
    ulang::codegen::x64::CodeGenerator cg(abi, picStrings);
    cg.setRequiredIsa(cpuIsa);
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
    } else if (buildDll && isWin) {
        std::string dllFileName = std::filesystem::path(outPath).filename().string();
        auto exports = ulang::mod::collectModuleExports(*prog, rootStmtCount);
        auto meta = ulang::mod::serializeModuleMetadata(*prog, rootStmtCount, dllFileName);
        ok = ulang::link::pe::linkPEDLL(art, outPath, dllFileName, exports, meta);
    } else if (buildDll && !isWin) {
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
    timer.end("8. Binary Linker");

    timer.printReport();
    std::cout << "[OK] compiled " << path << " -> " << outPath << '\n';
    return 0;
}

int handleRun(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        return usage();
    }
    bool timePasses = false;
    std::string path;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--time-passes") {
            timePasses = true;
        } else if (path.empty()) {
            path = args[i];
        }
    }
    if (path.empty()) {
        return usage();
    }
    std::string tmpExe = "temp_ulang_run.exe";
#ifndef _WIN32
    tmpExe = "./temp_ulang_run";
#endif

    std::vector<std::string> buildArgs = {"build", "-o", tmpExe};
    if (timePasses) buildArgs.push_back("--time-passes");
    buildArgs.push_back(path);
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
        if (std::system(chmodCmd.c_str()) != 0) {
            std::cerr << "ulang++ run: cannot make the output executable\n";
            return 1;
        }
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

int handleLib(const std::vector<std::string>& args, const char* argv0) {
    if (const char* guard = std::getenv("ULANG_IN_LIB"); guard && std::string_view(guard) == "1") {
        std::cerr << "ulang++ lib: 'ulang-lib' points to compiler binary instead of lib manager tool\n";
        return 1;
    }
#ifdef _WIN32
    _putenv_s("ULANG_IN_LIB", "1");
    auto rtDirs = ulang::mod::findRuntimeDllDirs("", ".dll");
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
#else
    setenv("ULANG_IN_LIB", "1", 1);
#endif

    std::filesystem::path selfDir;
#ifdef _WIN32
    char selfBuf[4096];
    unsigned long nSelf = GetModuleFileNameA(nullptr, selfBuf, sizeof(selfBuf));
    if (nSelf > 0 && nSelf < sizeof(selfBuf)) {
        selfDir = std::filesystem::path(std::string(selfBuf, nSelf)).parent_path();
    }
#endif
    if (selfDir.empty() && argv0 && *argv0) {
        selfDir = std::filesystem::path(argv0).parent_path();
    }

    auto quoteArg = [](const std::string& s) -> std::string {
        std::string out = "\"";
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else out += c;
        }
        out += '"';
        return out;
    };

#ifdef _WIN32
    const char* candidates[] = {"ulang-lib.exe", "ulib.exe"};
#else
    const char* candidates[] = {"ulang-lib", "ulib"};
#endif
    std::string toolPath;
    if (!selfDir.empty()) {
        for (const char* name : candidates) {
            std::filesystem::path p = selfDir / name;
            std::error_code ec;
            if (std::filesystem::is_regular_file(p, ec)) {
                toolPath = p.string();
                break;
            }
        }
    }
    if (toolPath.empty()) {
        toolPath = candidates[0];
    }

    std::string cmd = quoteArg(toolPath);
    for (std::size_t i = 1; i < args.size(); ++i) {
        cmd += ' ';
        cmd += quoteArg(args[i]);
    }
#ifdef _WIN32
    cmd = "\"" + cmd + "\"";
#endif
    int rc = std::system(cmd.c_str());
    return rc;
}

} // namespace

int main(int argc, char** argv) {
    ulang::cli::installColors();
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty()) {
        std::cout << "ULang++ Compiler v2.4.4\n\n";
        std::cerr << "FATAL: no input file\n";
        std::cerr << "use --help to see more\n";
        return 1;
    }

    const std::string command = args[0];
    if (command == "version" || command == "--version") {
        std::cout << kVersion << '\n';
        return 0;
    }
    if (command == "-h" || command == "--help" || command == "help") {
        usage();
        return 0;
    }
    if (command == "--help-all") {
        usageAll();
        return 0;
    }
    if (command == "build") {
        return handleBuild(args);
    }
    if (command == "run") {
        return handleRun(args);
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
    if (command == "lib") {
        return handleLib(args, argv[0]);
    }
    if (command == "init" || command == "install" || command == "update" || command == "uninstall" ||
       command == "list" || command == "freeze" || command == "info" ||
       command == "cache" || command == "search") {
       return ulang::pkg::handleCommand(command, args);
   }

    std::cerr << gExeName << ": unknown command '" << command << "'\n";
    return usage();
}

// DLL Export API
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
    if (command == "lib") {
        return handleLib(args, argv[0]);
    }
    if (command == "init" || command == "install" || command == "update" ||
        command == "uninstall" || command == "list" || command == "freeze" ||
        command == "info" || command == "cache" || command == "search") {
        return ulang::pkg::handleCommand(command, args);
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
