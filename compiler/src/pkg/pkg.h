// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>
#include <vector>

namespace ulang::pkg {

// Entry point for package manager CLI subcommands:
// install, update, uninstall, list, freeze, info, cache, search
int handleCommand(const std::string& command, const std::vector<std::string>& args);

} // namespace ulang::pkg
