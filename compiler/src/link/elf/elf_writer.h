// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "codegen/x64/codegen.h"
#include <string>
#include <vector>

namespace ulang::link::elf {

struct ELFExport {
    std::string irFuncName;
    std::string exportName;
};

bool linkELF(const codegen::x64::CompiledArtifact& art, const std::string& outputPath);
bool linkELFSO(const codegen::x64::CompiledArtifact& art,
               const std::string& outputPath,
               const std::string& soFileName,
               const std::vector<ELFExport>& exports,
               const std::string& metadataText);
bool linkRawBinary(const codegen::x64::CompiledArtifact& art, const std::string& outputPath);
// Freestanding Multiboot2 ELF. arch: "x86_64" (default, 32-bit trampoline -> long mode) or "x86_32" (not yet).
bool linkMultibootELF(const codegen::x64::CompiledArtifact& art, const std::string& outputPath,
                      const std::string& arch = "x86_64");

} // namespace ulang::link::elf
