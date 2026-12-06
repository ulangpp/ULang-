// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "codegen/x64/codegen.h"
#include <string>
#include <vector>

namespace ulang::link::pe {

struct DLLExport {
    std::string exportName;
    std::string irFuncName;
};

bool linkPE(const codegen::x64::CompiledArtifact& art, const std::string& outputPath, bool noConsole = false);

bool linkPEDLL(const codegen::x64::CompiledArtifact& art,
               const std::string& outputPath,
               const std::string& dllFileName,
               const std::vector<DLLExport>& exports,
               const std::string& metadataText = "");

} // namespace ulang::link::pe
