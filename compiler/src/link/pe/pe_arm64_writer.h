// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "codegen/arm64/codegen.h"
#include <string>

namespace ulang::link::pe_arm64 {

bool linkPE_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath, bool noConsole = false);

} // namespace ulang::link::pe_arm64
