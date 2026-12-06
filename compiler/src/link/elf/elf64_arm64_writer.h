// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "codegen/arm64/codegen.h"
#include <string>

namespace ulang::link::elf_arm64 {

bool linkELF64_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath);
bool linkFreestandingELF_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath);
bool linkRawBinary_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath);

} // namespace ulang::link::elf_arm64
