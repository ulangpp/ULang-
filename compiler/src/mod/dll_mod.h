// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "ast/ast.h"
#include "link/pe/pe_writer.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ulang::mod {

std::vector<link::pe::DLLExport> collectModuleExports(const ast::Program& prog, size_t rootStmtCount);

std::string serializeModuleMetadata(const ast::Program& prog,
                                    size_t rootStmtCount,
                                    const std::string& dllFileName);

bool extractMetadataFromPE(const std::string& dllPath, std::string& outMeta);

std::optional<std::string> resolveDll(const std::string& modulePath,
                                      const std::string& fromFile,
                                      const std::string& ext = ".dll");

std::optional<std::string> findStdDllDir(const std::string& fromFile,
                                         const std::string& ext = ".dll");

std::vector<std::string> findRuntimeDllDirs(const std::string& fromFile,
                                            const std::string& ext = ".dll");

bool loadDllModule(const std::shared_ptr<ast::Program>& prog,
                   const std::string& dllPath,
                   const std::string& modBind);

bool isPureBuiltinStdModule(const std::string& modulePath);

// True when `modulePath` (e.g. "std.path" or "std/string") names a module
// implemented directly by the compiler, so no DLL or .upp source is required.
bool isBuiltinStdModule(const std::string& modulePath);

} // namespace ulang::mod
