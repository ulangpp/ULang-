// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "codegen/arm64/codegen.h"
#include <string>

namespace ulang::link::efi_arm64 {

// Emits an AArch64 PE32+ EFI_APPLICATION image (Machine 0xAA64, Subsystem 10)
// with no imports and no CRT. Forwards ImageHandle (x0) and SystemTable (x1)
// to `efi_main` (or the program entry point).
bool linkEFIApp_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath);

} // namespace ulang::link::efi_arm64
