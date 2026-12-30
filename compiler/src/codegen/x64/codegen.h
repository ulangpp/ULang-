// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>
#include <unordered_map>
#include "ir/ir.h"

namespace ulang::codegen::x64 {

enum class ABI {
    Win64,
    SysV
};

struct CallFixup {
    std::string funcName;
    size_t patchOffset{0};
    size_t insEnd{0};
};

struct DataFixup {
    uint32_t globalIndex{0};
    size_t patchOffset{0};  // offset of the 4-byte RIP displacement
    size_t insEnd{0};       // patchOffset + 4 - RIP reference point
};

struct RodataFixup {
    int32_t rodataOffset{0};
    size_t patchOffset{0};
    size_t insEnd{0};
};

struct CompiledArtifact {
    std::vector<uint8_t> code;
    std::vector<uint8_t> readOnlyData;
    std::unordered_map<std::string, uint32_t> functionRVAs;
    uint32_t entryOffset{0};
    std::vector<CallFixup> callFixups;
    std::vector<ir::GlobalVar> globals;
    std::vector<DataFixup> dataFixups;
    std::vector<RodataFixup> rodataFixups;
    std::vector<ir::ExternImport> externImports;
};

class CodeGenerator {
public:
    explicit CodeGenerator(ABI abi, bool picStrings = false);

    CompiledArtifact generate(const ir::Program& prog);
    void setRequiredIsa(uint32_t isa) { requiredIsa_ = isa; }

private:
    ABI abi_;
    bool picStrings_{false};
    std::vector<uint8_t> code_;
    std::vector<uint8_t> rodata_;
    std::unordered_map<std::string, int32_t> stringPool_;
    std::unordered_map<std::string, size_t> funcOffsets_;
    std::unordered_map<std::string, uint32_t> funcRVAs_;
    std::vector<CallFixup> funcCalls_;
    std::unordered_map<std::string, uint32_t> globalIndex_;
    std::vector<DataFixup> dataFixups_;
    std::vector<RodataFixup> rodataFixups_;
    std::unordered_set<std::string> externFuncs_;
    uint32_t errGlobal_{0};
    uint32_t errFlagGlobal_{0};
    uint32_t errTypeGlobal_{0};
    uint32_t entryOffset_{0};
    uint32_t requiredIsa_{0};
    void emitCpuIsaGuard();

    int32_t internString(const std::string& s);
    void compileFunction(const ir::Function& fn);

    // Emitter primitives
    void emitByte(uint8_t b) { code_.push_back(b); }
    void emitBytes(std::initializer_list<uint8_t> bytes) {
        code_.insert(code_.end(), bytes.begin(), bytes.end());
    }
    void emitUint32(uint32_t v) {
        for (int i = 0; i < 4; ++i) code_.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    void emitUint64(uint64_t v) {
        for (int i = 0; i < 8; ++i) code_.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    size_t codeLen() const { return code_.size(); }
};

} // namespace ulang::codegen::x64
