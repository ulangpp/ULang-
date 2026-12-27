// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/pe/pe_writer.h"
#include "link/async_helpers.h"
#include "link/heap_helpers.h"
#include "link/x64_helpers.h"
#include <fstream>
#include <vector>
#include <cstring>
#include <algorithm>
#include <stdexcept>
#include <map>
#include <unordered_map>

namespace ulang::link::pe {

namespace {

inline uint32_t alignUp(uint32_t val, uint32_t align) {
    return (val + align - 1) / align * align;
}

inline void put16(std::vector<uint8_t>& buf, uint16_t val) {
    buf.push_back(static_cast<uint8_t>(val));
    buf.push_back(static_cast<uint8_t>(val >> 8));
}

inline void put32(std::vector<uint8_t>& buf, uint32_t val) {
    for (int i = 0; i < 4; ++i) buf.push_back(static_cast<uint8_t>(val >> (i * 8)));
}

inline void put64(std::vector<uint8_t>& buf, uint64_t val) {
    for (int i = 0; i < 8; ++i) buf.push_back(static_cast<uint8_t>(val >> (i * 8)));
}

// Emits ulang_concat_str helper in machine bytes (calls ulang_alloc)
std::vector<uint8_t> emitConcatStrHelper(uint32_t allocOff, uint32_t myOff, uint32_t constRVA) {
    // RCX = s1 (rodata off or heap ptr), RDX = s2 (rodata off or heap ptr)
    // returns RAX = heap ptr to new string [len:8][bytes...][0]
    std::vector<uint8_t> b;
    // push rbp; mov rbp, rsp; push rbx; push rsi; push rdi; push r12; push r13; push r14; push r15; sub rsp, 40
    b.insert(b.end(), {0x55, 0x48, 0x89, 0xE5, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x28});

    // 1. Resolve s1 (RCX) -> R14 (pointer to [len:8][bytes])
    b.insert(b.end(), {0x48, 0x89, 0xC8});                 // mov rax, rcx
    b.insert(b.end(), {0x49, 0xB8, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00}); // mov r8, 0x10000000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.insert(b.end(), {0x73, 0x0A});                       // jae .Ls1_heap (+10 bytes to mov r14, rax)
    uint32_t cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t d1 = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + d1]
    put32(b, static_cast<uint32_t>(d1));
    b.insert(b.end(), {0x48, 0x01, 0xC8});                 // add rax, rcx
    // .Ls1_heap:
    b.insert(b.end(), {0x49, 0x89, 0xC6});                 // mov r14, rax (r14 = s1 ptr)

    // 2. Resolve s2 (RDX) -> R15 (pointer to [len:8][bytes])
    b.insert(b.end(), {0x48, 0x89, 0xD0});                 // mov rax, rdx
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.insert(b.end(), {0x73, 0x0A});                       // jae .Ls2_heap (+10 bytes to mov r15, rax)
    cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t d2 = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + d2]
    put32(b, static_cast<uint32_t>(d2));
    b.insert(b.end(), {0x48, 0x01, 0xD0});                 // add rax, rdx
    // .Ls2_heap:
    b.insert(b.end(), {0x49, 0x89, 0xC7});                 // mov r15, rax (r15 = s2 ptr)

    // 3. Read lengths: rbx = [r14] (len1), rsi = [r15] (len2)
    b.insert(b.end(), {0x49, 0x8B, 0x1E});                 // mov rbx, [r14]
    b.insert(b.end(), {0x49, 0x8B, 0x37});                 // mov rsi, [r15]
    b.insert(b.end(), {0x4C, 0x8D, 0x24, 0x33});           // lea r12, [rbx + rsi] (totalLen)

    // 4. Alloc size = (totalLen + 8 + 1 + 15) & ~15
    b.insert(b.end(), {0x49, 0x8D, 0x4C, 0x24, 0x18});     // lea rcx, [r12 + 24]
    b.insert(b.end(), {0x48, 0x83, 0xE1, 0xF0});           // and rcx, -16
    // call ulang_alloc (rel32)
    b.push_back(0xE8);
    size_t callOff = b.size();
    put32(b, 0);
    int32_t rel = static_cast<int32_t>(allocOff) - static_cast<int32_t>(myOff + callOff + 4);
    std::memcpy(&b[callOff], &rel, 4);

    b.insert(b.end(), {0x49, 0x89, 0xC5});                 // mov r13, rax (newStr)
    b.insert(b.end(), {0x4D, 0x89, 0x65, 0x00});           // mov [r13], r12 (store totalLen)

    // 5. Copy s1: memcpy(dst = r13 + 8, src = r14 + 8, n = rbx)
    b.insert(b.end(), {0x49, 0x8D, 0x7D, 0x08});           // lea rdi, [r13 + 8]
    b.insert(b.end(), {0x49, 0x8D, 0x76, 0x08});           // lea rsi, [r14 + 8]
    b.insert(b.end(), {0x48, 0x89, 0xD9});                 // mov rcx, rbx
    b.insert(b.end(), {0xF3, 0xA4});                       // rep movsb (rdi now points to s2 dst)

    // 6. Copy s2: memcpy(dst = rdi, src = r15 + 8, n = [r15])
    b.insert(b.end(), {0x49, 0x8D, 0x77, 0x08});           // lea rsi, [r15 + 8]
    b.insert(b.end(), {0x49, 0x8B, 0x0F});                 // mov rcx, [r15]
    b.insert(b.end(), {0xF3, 0xA4});                       // rep movsb

    // 7. Null terminate
    b.insert(b.end(), {0xC6, 0x07, 0x00});                 // mov byte ptr [rdi], 0

    // Return newStr (r13)
    b.insert(b.end(), {0x4C, 0x89, 0xE8});                 // mov rax, r13
    b.insert(b.end(), {0x48, 0x83, 0xC4, 0x28});           // add rsp, 40
    b.insert(b.end(), {0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x5F, 0x5E, 0x5B, 0x5D, 0xC3});
    return b;
}

// Emits ulang_str_eq (RCX = s1, RDX = s2) -> RAX = 0/1 in machine bytes.
std::vector<uint8_t> emitStrEqHelper(uint32_t myOff, uint32_t constRVA) {
    std::vector<uint8_t> b;
    b.insert(b.end(), {0x53, 0x56, 0x57});                 // push rbx; push rsi; push rdi
    b.insert(b.end(), {0x48, 0x89, 0xC8});                 // mov rax, rcx
    b.insert(b.end(), {0x49, 0xB8}); put64(b, 0x10000000); // mov r8, 0x10000000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.push_back(0x73);                                     // jae .Ls1_heap
    size_t j1 = b.size(); b.push_back(0);
    uint32_t cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t d1 = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + d1]
    put32(b, static_cast<uint32_t>(d1));
    b.insert(b.end(), {0x48, 0x01, 0xC8});                 // add rax, rcx
    size_t s1Heap = b.size();
    b[j1] = static_cast<uint8_t>(s1Heap - (j1 + 1));
    b.insert(b.end(), {0x48, 0x89, 0xC6});                 // mov rsi, rax

    b.insert(b.end(), {0x48, 0x89, 0xD0});                 // mov rax, rdx
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.push_back(0x73);                                     // jae .Ls2_heap
    size_t j2 = b.size(); b.push_back(0);
    cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t d2 = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + d2]
    put32(b, static_cast<uint32_t>(d2));
    b.insert(b.end(), {0x48, 0x01, 0xD0});                 // add rax, rdx
    size_t s2Heap = b.size();
    b[j2] = static_cast<uint8_t>(s2Heap - (j2 + 1));
    b.insert(b.end(), {0x48, 0x89, 0xC7});                 // mov rdi, rax

    b.insert(b.end(), {0x48, 0x8B, 0x0E});                 // mov rcx, [rsi]
    b.insert(b.end(), {0x48, 0x3B, 0x0F});                 // cmp rcx, [rdi]
    b.push_back(0x75);                                     // jne .Lneq
    size_t jNe = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0x83, 0xC6, 0x08});           // add rsi, 8
    b.insert(b.end(), {0x48, 0x83, 0xC7, 0x08});           // add rdi, 8
    b.insert(b.end(), {0x31, 0xC0});                       // xor eax, eax
    b.insert(b.end(), {0xF3, 0xA6});                       // repe cmpsb
    b.insert(b.end(), {0x0F, 0x94, 0xC0});                 // sete al
    b.insert(b.end(), {0x0F, 0xB6, 0xC0});                 // movzx eax, al
    b.push_back(0xEB);                                     // jmp .Ldone
    size_t jDone = b.size(); b.push_back(0);
    size_t neq = b.size();
    b[jNe] = static_cast<uint8_t>(neq - (jNe + 1));
    b.insert(b.end(), {0x31, 0xC0});                       // xor eax, eax
    size_t done = b.size();
    b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    b.insert(b.end(), {0x5F, 0x5E, 0x5B, 0xC3});           // pop rdi; pop rsi; pop rbx; ret
    return b;
}

// Emits ulang_str_ptr (RCX = literal offset or heap pointer) -> RAX = real pointer.
std::vector<uint8_t> emitStrPtrHelper(uint32_t myOff, uint32_t constRVA) {
    std::vector<uint8_t> b;
    b.insert(b.end(), {0x48, 0x89, 0xC8});                 // mov rax, rcx
    b.insert(b.end(), {0x49, 0xB8}); put64(b, 0x10000000); // mov r8, 0x10000000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.push_back(0x73);                                     // jae done
    size_t jDone = b.size(); b.push_back(0);
    uint32_t cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t disp = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + disp]
    put32(b, static_cast<uint32_t>(disp));
    b.insert(b.end(), {0x48, 0x01, 0xC8});                 // add rax, rcx
    size_t done = b.size();
    b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    b.push_back(0xC3);                                     // ret
    return b;
}

// Emits ulang_str_to_int (RCX = string) -> RAX = parsed integer.
std::vector<uint8_t> emitStrToIntHelper(uint32_t myOff, uint32_t constRVA) {
    std::vector<uint8_t> b;
    b.push_back(0x56);                                     // push rsi
    b.insert(b.end(), {0x48, 0x89, 0xC8});                 // mov rax, rcx
    b.insert(b.end(), {0x49, 0xBA}); put64(b, 0x10000000); // mov r10, 0x10000000
    b.insert(b.end(), {0x4C, 0x39, 0xD0});                 // cmp rax, r10
    b.push_back(0x73);                                     // jae .Lheap
    size_t jHeap = b.size(); b.push_back(0);
    uint32_t cur = 0x1000 + myOff + static_cast<uint32_t>(b.size()) + 7;
    int32_t disp = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(cur);
    b.insert(b.end(), {0x48, 0x8D, 0x05});                 // lea rax, [rip + disp]
    put32(b, static_cast<uint32_t>(disp));
    b.insert(b.end(), {0x48, 0x01, 0xC8});                 // add rax, rcx
    size_t heap = b.size();
    b[jHeap] = static_cast<uint8_t>(heap - (jHeap + 1));

    b.insert(b.end(), {0x48, 0x89, 0xC6});                 // mov rsi, rax
    b.insert(b.end(), {0x48, 0x8B, 0x0E});                 // mov rcx, [rsi] (len)
    b.insert(b.end(), {0x48, 0x8D, 0x56, 0x08});           // lea rdx, [rsi + 8] (data)
    b.insert(b.end(), {0x31, 0xC0});                       // xor eax, eax
    b.insert(b.end(), {0x45, 0x31, 0xC0});                 // xor r8d, r8d (negative)
    b.insert(b.end(), {0x48, 0x85, 0xC9});                 // test rcx, rcx
    b.push_back(0x74);                                     // jz .Ldone
    size_t jEmpty = b.size(); b.push_back(0);
    b.insert(b.end(), {0x44, 0x0F, 0xB6, 0x0A});           // movzx r9d, byte [rdx]
    b.insert(b.end(), {0x41, 0x80, 0xF9, 0x2D});           // cmp r9b, '-'
    b.push_back(0x75);                                     // jne .Ldigits
    size_t jSign = b.size(); b.push_back(0);
    b.insert(b.end(), {0x41, 0xB8, 0x01, 0x00, 0x00, 0x00}); // mov r8d, 1
    b.insert(b.end(), {0x48, 0xFF, 0xC2});                 // inc rdx
    b.insert(b.end(), {0x48, 0xFF, 0xC9});                 // dec rcx
    size_t digits = b.size();
    b[jSign] = static_cast<uint8_t>(digits - (jSign + 1));

    b.insert(b.end(), {0x48, 0x85, 0xC9});                 // test rcx, rcx
    b.push_back(0x74);                                     // jz .Lfinish
    size_t jDigitsEnd = b.size(); b.push_back(0);
    b.insert(b.end(), {0x44, 0x0F, 0xB6, 0x0A});           // movzx r9d, byte [rdx]
    b.insert(b.end(), {0x41, 0x83, 0xE9, 0x30});           // sub r9d, '0'
    b.insert(b.end(), {0x41, 0x83, 0xF9, 0x09});           // cmp r9d, 9
    b.push_back(0x77);                                     // ja .Lfinish
    size_t jNonDigit = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0x6B, 0xC0, 0x0A});           // imul rax, rax, 10
    b.insert(b.end(), {0x4C, 0x01, 0xC8});                 // add rax, r9
    b.insert(b.end(), {0x48, 0xFF, 0xC2});                 // inc rdx
    b.insert(b.end(), {0x48, 0xFF, 0xC9});                 // dec rcx
    b.push_back(0xEB);                                     // jmp .Ldigits
    size_t jLoop = b.size(); b.push_back(0);
    int32_t loopBack = static_cast<int32_t>(digits) - static_cast<int32_t>(jLoop + 1);
    b[jLoop] = static_cast<uint8_t>(loopBack);

    size_t finish = b.size();
    b[jDigitsEnd] = static_cast<uint8_t>(finish - (jDigitsEnd + 1));
    b[jNonDigit] = static_cast<uint8_t>(finish - (jNonDigit + 1));
    b.insert(b.end(), {0x45, 0x85, 0xC0});                 // test r8d, r8d
    b.push_back(0x74);                                     // jz .Ldone
    size_t jSignDone = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0xF7, 0xD8});                 // neg rax
    size_t done = b.size();
    b[jEmpty] = static_cast<uint8_t>(done - (jEmpty + 1));
    b[jSignDone] = static_cast<uint8_t>(done - (jSignDone + 1));
    b.insert(b.end(), {0x5E, 0xC3});                       // pop rsi; ret
    return b;
}

} // namespace

namespace {

bool linkPEImpl(const codegen::x64::CompiledArtifact& art,
                const std::string& outputPath,
                bool noConsole,
                bool isDll,
                const std::string& dllFileName,
                const std::vector<DLLExport>& exports,
                const std::string& metadataText) {
    constexpr uint32_t peFileAlign = 0x200;
    constexpr uint32_t peSectAlign = 0x1000;
    const uint64_t imageBase = isDll ? 0x180000000ULL : 0x140000000ULL;

    struct DllGroup {
        std::string name;
        std::vector<std::string> funcs;
        uint32_t iatOffset{0};
        uint32_t iltOffset{0};
        uint32_t nameOffset{0};
        std::vector<uint32_t> hintOffsets;
    };

    std::vector<DllGroup> dllGroups;
    DllGroup k32Group;
    k32Group.name = "KERNEL32.dll";
    k32Group.funcs = {
        "ExitProcess", "GetStdHandle", "WriteFile",
        "CreateFileA", "ReadFile", "CloseHandle",
        "GetFileSizeEx", "GetFileAttributesA", "SetFilePointerEx",
        "GetCommandLineA",
        "GetSystemTimeAsFileTime", "Sleep", "GetCurrentProcessId",
        "LoadLibraryA", "GetProcAddress", "FreeLibrary",
        "VirtualAlloc", "VirtualFree",
        "DeleteFileA", "CreateDirectoryA",
        "GetCurrentDirectoryA", "SetCurrentDirectoryA",
        "GetEnvironmentVariableA", "SetEnvironmentVariableA"
    };
    dllGroups.push_back(std::move(k32Group));

    // Group any external DLL imports referenced by callFixups
    std::unordered_map<std::string, ir::ExternImport> extMap;
    for (const auto& imp : art.externImports) {
        extMap[imp.symbolName] = imp;
    }
    std::map<std::string, std::vector<std::string>> extByDll;
    for (const auto& fix : art.callFixups) {
        auto it = extMap.find(fix.funcName);
        if (it != extMap.end()) {
            auto& vec = extByDll[it->second.dllName];
            if (std::find(vec.begin(), vec.end(), it->second.exportName) == vec.end()) {
                vec.push_back(it->second.exportName);
            }
        }
    }
    for (auto& [dName, fList] : extByDll) {
        DllGroup grp;
        grp.name = dName;
        grp.funcs = std::move(fList);
        dllGroups.push_back(std::move(grp));
    }

    // Compute multi-DLL IAT / IDT / ILT / Hint layout inside .rdata
    uint32_t curOffset = 0;
    for (auto& grp : dllGroups) {
        grp.iatOffset = curOffset;
        curOffset += static_cast<uint32_t>(grp.funcs.size() + 1) * 8;
    }
    uint32_t iatSize = curOffset;
    uint32_t idtOffset = iatSize;
    uint32_t idtSize = static_cast<uint32_t>(dllGroups.size() + 1) * 20;
    curOffset = alignUp(idtOffset + idtSize, 8);
    for (auto& grp : dllGroups) {
        grp.iltOffset = curOffset;
        curOffset += static_cast<uint32_t>(grp.funcs.size() + 1) * 8;
    }
    for (auto& grp : dllGroups) {
        grp.nameOffset = curOffset;
        curOffset += static_cast<uint32_t>(grp.name.size()) + 1;
    }
    if (curOffset % 2 != 0) curOffset++;
    for (auto& grp : dllGroups) {
        for (const auto& fn : grp.funcs) {
            grp.hintOffsets.push_back(curOffset);
            curOffset += 2 + static_cast<uint32_t>(fn.size()) + 1;
            if (curOffset % 2 != 0) curOffset++;
        }
    }
    uint32_t hdrArea = alignUp(curOffset, 16);

    // Prepare sorted valid exports for DLL
    std::vector<DLLExport> validExports;
    if (isDll) {
        for (const auto& ex : exports) {
            if (art.functionRVAs.count(ex.irFuncName)) {
                validExports.push_back(ex);
            }
        }
        std::sort(validExports.begin(), validExports.end(),
                  [](const DLLExport& a, const DLLExport& b) {
                      return a.exportName < b.exportName;
                  });
    }

    std::vector<uint8_t> rdata;
    // Newline bytes "\r\n\0\0\0\0\0\0"
    for (char c : "\r\n") rdata.push_back(static_cast<uint8_t>(c));
    while (rdata.size() < 8) rdata.push_back(0);
    rdata.insert(rdata.end(), art.readOnlyData.begin(), art.readOnlyData.end());

    // Reserve exact export directory size at the end of rdata (if DLL with exports)
    uint32_t exportDirOffsetInRdata = 0;
    uint32_t exportDirSize = 0;
    if (isDll && !validExports.empty()) {
        while (rdata.size() % 4 != 0) rdata.push_back(0);
        exportDirOffsetInRdata = static_cast<uint32_t>(rdata.size());
        uint32_t nExp = static_cast<uint32_t>(validExports.size());
        uint32_t sz = 40 + nExp * 4 + nExp * 4 + nExp * 2 + static_cast<uint32_t>(dllFileName.size() + 1);
        for (const auto& ex : validExports) {
            sz += static_cast<uint32_t>(ex.exportName.size() + 1);
        }
        exportDirSize = sz;
        rdata.resize(rdata.size() + sz, 0);
    }

    uint32_t textRVA = 0x1000;
    constexpr uint32_t textVirtReserve = 0x100000;
    uint32_t rdataRVA = textRVA + textVirtReserve;
    uint32_t constRVA = rdataRVA + hdrArea;
    uint32_t nextRVA = rdataRVA + alignUp(hdrArea + static_cast<uint32_t>(rdata.size()), peSectAlign);

    const bool hasData = !art.globals.empty();
    const uint32_t dataSize = static_cast<uint32_t>(art.globals.size() * 8);
    uint32_t dataRVA = nextRVA;
    if (hasData) {
        nextRVA += alignUp(dataSize, peSectAlign);
    }

    const bool hasMeta = isDll && !metadataText.empty();
    uint32_t metaRVA = nextRVA;
    if (hasMeta) {
        nextRVA += alignUp(static_cast<uint32_t>(metadataText.size()), peSectAlign);
    }

    uint32_t relocRVA = nextRVA;
    if (isDll) {
        nextRVA += peSectAlign;
    }

    constexpr uint32_t kBssVirtLen = 0x1000000; // 16MB initial .bss arena (grows via VirtualAlloc)
    uint32_t bssRVA = nextRVA;
    uint32_t hStdoutRVA = bssRVA;
    uint32_t allocPtrRVA = bssRVA + 0x100; // 4 qwords: [heap_cur, free_head, heap_end, heap_lock]

    std::map<std::string, uint32_t> iatMap;
    for (size_t i = 0; i < dllGroups[0].funcs.size(); ++i) {
        iatMap[dllGroups[0].funcs[i]] = rdataRVA + dllGroups[0].iatOffset + static_cast<uint32_t>(i * 8);
    }
    std::unordered_map<std::string, uint32_t> extIatMap;
    for (size_t g = 1; g < dllGroups.size(); ++g) {
        for (size_t i = 0; i < dllGroups[g].funcs.size(); ++i) {
            std::string key = dllGroups[g].name + ":" + dllGroups[g].funcs[i];
            extIatMap[key] = rdataRVA + dllGroups[g].iatOffset + static_cast<uint32_t>(i * 8);
        }
    }

    std::vector<uint8_t> text;

    // 1. _start (EXE) or DllMain (DLL)
    size_t callMainPatch = 0;
    uint32_t curPos = 0;
    if (isDll) {
        // BOOL WINAPI DllMain(hinstDLL [RCX], fdwReason [RDX], lpvReserved [R8])
        text.insert(text.end(), {0x83, 0xFA, 0x01}); // cmp edx, 1 (DLL_PROCESS_ATTACH)
        text.push_back(0x75);                        // jne .Lret_true
        size_t jSkipInit = text.size();
        text.push_back(0);
        text.insert(text.end(), {0x48, 0x83, 0xEC, 0x38}); // sub rsp, 56
        text.insert(text.end(), {0xB9, 0xF5, 0xFF, 0xFF, 0xFF}); // mov ecx, -11
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 6;
        int32_t dispGetStd = static_cast<int32_t>(iatMap["GetStdHandle"]) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0xFF, 0x15});
        put32(text, static_cast<uint32_t>(dispGetStd));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispH = static_cast<int32_t>(hStdoutRVA) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispH));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispAllocInit = static_cast<int32_t>(bssRVA + 0x10000) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x8D, 0x05});
        put32(text, static_cast<uint32_t>(dispAllocInit));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispAllocPtr = static_cast<int32_t>(allocPtrRVA) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispAllocPtr));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispHeapEndInit = static_cast<int32_t>(bssRVA + kBssVirtLen) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x8D, 0x05});
        put32(text, static_cast<uint32_t>(dispHeapEndInit));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispHeapEndPtr = static_cast<int32_t>(allocPtrRVA + 16) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispHeapEndPtr));
        text.insert(text.end(), {0x48, 0x83, 0xC4, 0x38}); // add rsp, 56
        text[jSkipInit] = static_cast<uint8_t>(text.size() - (jSkipInit + 1));
        text.insert(text.end(), {0xB8, 0x01, 0x00, 0x00, 0x00}); // mov eax, 1 (TRUE)
        text.push_back(0xC3); // ret
    } else {
        // sub rsp, 56
        text.insert(text.end(), {0x48, 0x83, 0xEC, 0x38});
        // mov ecx, -11 (STD_OUTPUT_HANDLE)
        text.insert(text.end(), {0xB9, 0xF5, 0xFF, 0xFF, 0xFF});
        // call [rip + disp(GetStdHandle)]
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 6;
        int32_t dispGetStd = static_cast<int32_t>(iatMap["GetStdHandle"]) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0xFF, 0x15});
        put32(text, static_cast<uint32_t>(dispGetStd));

        // mov [rip + disp(hStdoutRVA)], rax
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispH = static_cast<int32_t>(hStdoutRVA) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispH));

        // allocPtr = bssRVA + 0x10000
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispAllocInit = static_cast<int32_t>(bssRVA + 0x10000) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x8D, 0x05});
        put32(text, static_cast<uint32_t>(dispAllocInit));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispAllocPtr = static_cast<int32_t>(allocPtrRVA) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispAllocPtr));
        // heapEnd = bssRVA + kBssVirtLen
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispHeapEndInit = static_cast<int32_t>(bssRVA + kBssVirtLen) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x8D, 0x05});
        put32(text, static_cast<uint32_t>(dispHeapEndInit));
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
        int32_t dispHeapEndPtr = static_cast<int32_t>(allocPtrRVA + 16) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0x48, 0x89, 0x05});
        put32(text, static_cast<uint32_t>(dispHeapEndPtr));

        // xor r14, r14
        text.insert(text.end(), {0x4D, 0x31, 0xF6});

        // call main (rel32)
        text.push_back(0xE8);
        callMainPatch = text.size();
        put32(text, 0);

        // mov ecx, eax; call [rip + disp(ExitProcess)]
        text.insert(text.end(), {0x89, 0xC1});
        curPos = textRVA + static_cast<uint32_t>(text.size()) + 6;
        int32_t dispExit = static_cast<int32_t>(iatMap["ExitProcess"]) - static_cast<int32_t>(curPos);
        text.insert(text.end(), {0xFF, 0x15});
        put32(text, static_cast<uint32_t>(dispExit));
        text.push_back(0xF4); // hlt
    }

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 2. ulang_print(str in RCX)
    uint32_t printOff = static_cast<uint32_t>(text.size());
    text.insert(text.end(), {0x48, 0x83, 0xEC, 0x38}); // sub rsp, 56
    text.insert(text.end(), {0x48, 0x89, 0xC8});       // mov rax, rcx
    text.insert(text.end(), {0x49, 0xC7, 0xC0, 0x00, 0x00, 0x00, 0x10}); // mov r8, 0x10000000
    text.insert(text.end(), {0x4C, 0x39, 0xC0});       // cmp rax, r8
    text.insert(text.end(), {0x73, 0x0A});             // jae .Lheap (+10 bytes)
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
    int32_t dispStrBase = static_cast<int32_t>(constRVA + 8) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0x48, 0x8D, 0x05});
    put32(text, static_cast<uint32_t>(dispStrBase));
    text.insert(text.end(), {0x48, 0x01, 0xC8});       // add rax, rcx

    // .Lheap:
    text.insert(text.end(), {0x4C, 0x8B, 0x00});       // mov r8, [rax] (len)
    text.insert(text.end(), {0x48, 0x8D, 0x50, 0x08}); // lea rdx, [rax + 8] (data)
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
    int32_t dispOut = static_cast<int32_t>(hStdoutRVA) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0x48, 0x8B, 0x0D});       // mov rcx, [hStdout]
    put32(text, static_cast<uint32_t>(dispOut));
    text.insert(text.end(), {0x4C, 0x8D, 0x4C, 0x24, 0x28}); // lea r9, [rsp + 40]
    text.insert(text.end(), {0x48, 0xC7, 0x44, 0x24, 0x20, 0x00, 0x00, 0x00, 0x00}); // [rsp+32]=0
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 6;
    int32_t dispW = static_cast<int32_t>(iatMap["WriteFile"]) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0xFF, 0x15});             // call WriteFile
    put32(text, static_cast<uint32_t>(dispW));
    text.insert(text.end(), {0x48, 0x83, 0xC4, 0x38, 0xC3}); // add rsp, 56; ret

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 3. ulang_println(str in RCX)
    uint32_t printlnOff = static_cast<uint32_t>(text.size());
    text.insert(text.end(), {0x48, 0x83, 0xEC, 0x38}); // sub rsp, 56
    text.push_back(0xE8);
    int32_t relPrint = static_cast<int32_t>(printOff) - static_cast<int32_t>(text.size() + 4);
    put32(text, static_cast<uint32_t>(relPrint));
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
    int32_t dispOut2 = static_cast<int32_t>(hStdoutRVA) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0x48, 0x8B, 0x0D});
    put32(text, static_cast<uint32_t>(dispOut2));
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 7;
    int32_t dispNL = static_cast<int32_t>(constRVA) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0x48, 0x8D, 0x15});
    put32(text, static_cast<uint32_t>(dispNL));
    text.insert(text.end(), {0x41, 0xB8}); put32(text, 2); // mov r8d, 2
    text.insert(text.end(), {0x4C, 0x8D, 0x4C, 0x24, 0x28});
    text.insert(text.end(), {0x48, 0xC7, 0x44, 0x24, 0x20, 0x00, 0x00, 0x00, 0x00});
    curPos = textRVA + static_cast<uint32_t>(text.size()) + 6;
    int32_t dispW2 = static_cast<int32_t>(iatMap["WriteFile"]) - static_cast<int32_t>(curPos);
    text.insert(text.end(), {0xFF, 0x15});
    put32(text, static_cast<uint32_t>(dispW2));
    text.insert(text.end(), {0x48, 0x83, 0xC4, 0x38, 0xC3});

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 4. ulang_alloc(size in RCX) -> RAX.  Win64 passes the first argument in
    // RCX, the shared heap helper expects RDI, so use a tiny argument stub.
    uint32_t allocOff = static_cast<uint32_t>(text.size());
    text.push_back(0x57);                         // push rdi (callee-saved on Win64)
    text.insert(text.end(), {0x48, 0x89, 0xCF}); // mov rdi, rcx
    text.insert(text.end(), {0x4C, 0x8D, 0x05}); // lea r8, [rip+disp32] -> heap slots
    size_t allocLeaPatch = text.size();
    put32(text, 0);
    int32_t allocLeaDisp = static_cast<int32_t>(allocPtrRVA) -
                           static_cast<int32_t>(textRVA + allocLeaPatch + 4);
    std::memcpy(&text[allocLeaPatch], &allocLeaDisp, 4);
    text.push_back(0xE8);
    size_t allocCallPatch = text.size();
    put32(text, 0);
    text.push_back(0x5F); // pop rdi
    text.push_back(0xC3);
    while (text.size() % 16 != 0) text.push_back(0x90);
    uint32_t allocBody = static_cast<uint32_t>(text.size());
    size_t heapGrowPatch = 0;
    {
        x64::X64Asm heapAsm(text, textRVA);
        emitHostedHeapAlloc(heapAsm, true, heapGrowPatch);
    }
    int32_t allocRel = static_cast<int32_t>(allocBody) -
                       static_cast<int32_t>(allocCallPatch + 4);
    std::memcpy(&text[allocCallPatch], &allocRel, 4);

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 4b. ulang_free(ptr in RCX)
    uint32_t freeOff = static_cast<uint32_t>(text.size());
    text.push_back(0x57);                         // push rdi
    text.insert(text.end(), {0x48, 0x89, 0xCF}); // mov rdi, rcx
    text.insert(text.end(), {0x4C, 0x8D, 0x05}); // lea r8, [rip+disp32] -> heap slots
    size_t freeLeaPatch = text.size();
    put32(text, 0);
    int32_t freeLeaDisp = static_cast<int32_t>(allocPtrRVA) -
                          static_cast<int32_t>(textRVA + freeLeaPatch + 4);
    std::memcpy(&text[freeLeaPatch], &freeLeaDisp, 4);
    text.push_back(0xE8);
    size_t freeCallPatch = text.size();
    put32(text, 0);
    text.push_back(0x5F); // pop rdi
    text.push_back(0xC3);
    while (text.size() % 16 != 0) text.push_back(0x90);
    uint32_t freeBody = static_cast<uint32_t>(text.size());
    {
        x64::X64Asm heapAsm(text, textRVA);
        emitHostedHeapFree(heapAsm);
    }
    int32_t freeRel = static_cast<int32_t>(freeBody) -
                      static_cast<int32_t>(freeCallPatch + 4);
    std::memcpy(&text[freeCallPatch], &freeRel, 4);

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 5. ulang_concat_str(s1 in RCX, s2 in RDX) -> RAX
    uint32_t concatOff = static_cast<uint32_t>(text.size());
    auto concatBytes = emitConcatStrHelper(allocOff, concatOff, constRVA);
    text.insert(text.end(), concatBytes.begin(), concatBytes.end());

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 6. ulang_str_eq(s1 in RCX, s2 in RDX) -> RAX
    uint32_t strEqOff = static_cast<uint32_t>(text.size());
    auto strEqBytes = emitStrEqHelper(strEqOff, constRVA);
    text.insert(text.end(), strEqBytes.begin(), strEqBytes.end());

    // 7. ulang_str_ptr(s in RCX) -> RAX
    uint32_t strPtrOff = static_cast<uint32_t>(text.size());
    auto strPtrBytes = emitStrPtrHelper(strPtrOff, constRVA);
    text.insert(text.end(), strPtrBytes.begin(), strPtrBytes.end());

    // 8. ulang_str_to_int(s in RCX) -> RAX
    uint32_t strToIntOff = static_cast<uint32_t>(text.size());
    auto strToIntBytes = emitStrToIntHelper(strToIntOff, constRVA);
    text.insert(text.end(), strToIntBytes.begin(), strToIntBytes.end());

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 8. ulang_int_to_str(n in RCX) -> RAX
    uint32_t intToStrOff = static_cast<uint32_t>(text.size());
    std::vector<uint8_t> intToStrBytes = {
        0x55, 0x48, 0x89, 0xE5, 0x53, 0x56, 0x57, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8D, 0x74,
        0x24, 0x40, 0xC6, 0x06, 0x00, 0x48, 0x89, 0xC8, 0x45, 0x31, 0xC0, 0x48, 0x83, 0xF8, 0x00, 0x7D,
        0x09, 0x48, 0xF7, 0xD8, 0x41, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xF8, 0x00, 0x75, 0x08,
        0x48, 0xFF, 0xCE, 0xC6, 0x06, 0x30, 0xEB, 0x1A, 0x48, 0x31, 0xD2, 0x49, 0xC7, 0xC1, 0x0A, 0x00,
        0x00, 0x00, 0x49, 0xF7, 0xF1, 0x80, 0xC2, 0x30, 0x48, 0xFF, 0xCE, 0x88, 0x16, 0x48, 0x85, 0xC0,
        0x75, 0xE6, 0x45, 0x85, 0xC0, 0x74, 0x06, 0x48, 0xFF, 0xCE, 0xC6, 0x06, 0x2D, 0x48, 0x8D, 0x44,
        0x24, 0x40, 0x48, 0x29, 0xF0, 0x48, 0x89, 0xC3, 0x48, 0x89, 0xF7, 0x48, 0x8D, 0x4B, 0x09, 0xE8,
        0x00, 0x00, 0x00, 0x00, 0x48, 0x89, 0x18, 0x4C, 0x8D, 0x40, 0x08, 0x48, 0x31, 0xC9, 0x48, 0x39,
        0xD9, 0x7D, 0x0C, 0x8A, 0x14, 0x0F, 0x41, 0x88, 0x14, 0x08, 0x48, 0xFF, 0xC1, 0xEB, 0xEF, 0x41,
        0xC6, 0x04, 0x18, 0x00, 0x48, 0x8D, 0x65, 0xE0, 0x41, 0x5C, 0x5F, 0x5E, 0x5B, 0x5D, 0xC3, 0x90
    };
    int32_t relAlloc = static_cast<int32_t>(allocOff) - static_cast<int32_t>(intToStrOff + 111 + 5);
    std::memcpy(&intToStrBytes[112], &relAlloc, 4);
    text.insert(text.end(), intToStrBytes.begin(), intToStrBytes.end());

    // ulang_float_to_str(xmm0 = value) -> RAX
    uint32_t floatToStrOff = 0;
    {
        x64::X64Asm fa(text, textRVA);
        floatToStrOff = x64::emitFloatToStrHelper(fa, allocOff, x64::X64Asm::RCX);
    }

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 9. ulang_str_to_float(rcx = string) -> rax (double bits)
    uint32_t strToFloatOff = 0;
    {
        x64::X64Asm sf(text, textRVA);
        strToFloatOff = x64::emitStrToFloatHelper(sf, strPtrOff);
    }

    // 11. File I/O & CLI arguments (Windows KERNEL32)
    x64::X64Asm a(text, textRVA);
    auto emitHelperPrologue = [&]() {
        // 7 pushes -> RSP % 16 == 0; sub rsp, 64 keeps 16-byte alignment + 32B shadow + args 5..7 + scratch
        a.push(x64::X64Asm::RBX);
        a.push(x64::X64Asm::RSI);
        a.push(x64::X64Asm::RDI);
        a.push(x64::X64Asm::R12);
        a.push(x64::X64Asm::R13);
        a.push(x64::X64Asm::R14);
        a.push(x64::X64Asm::R15);
        a.subRI(x64::X64Asm::RSP, 64);
    };
    auto emitHelperEpilogue = [&]() {
        a.addRI(x64::X64Asm::RSP, 64);
        a.pop(x64::X64Asm::R15);
        a.pop(x64::X64Asm::R14);
        a.pop(x64::X64Asm::R13);
        a.pop(x64::X64Asm::R12);
        a.pop(x64::X64Asm::RDI);
        a.pop(x64::X64Asm::RSI);
        a.pop(x64::X64Asm::RBX);
        a.ret();
    };

    // ulang_file_exists(rcx = path) -> rax (0/1)
    a.align16();
    uint32_t fileExistsOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["GetFileAttributesA"]);
    a.cmp32RI(x64::X64Asm::RAX, -1);
    size_t feMissing = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t feDone = a.jmpPlaceholder();
    a.patchRel32(feMissing, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(feDone, a.pos());
    emitHelperEpilogue();

    // ulang_file_size(rcx = path) -> rax (size or -1)
    a.align16();
    uint32_t fileSizeOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RDX, 0x80000000u); // GENERIC_READ
    a.movImm32(x64::X64Asm::R8, 3);            // FILE_SHARE_READ | WRITE
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 32, 3);    // OPEN_EXISTING
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 40, 0x80); // FILE_ATTRIBUTE_NORMAL
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 48, 0);
    a.callRipMem(iatMap["CreateFileA"]);
    a.cmpRI(x64::X64Asm::RAX, -1);
    size_t fsFail = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RSP, 56);
    a.callRipMem(iatMap["GetFileSizeEx"]);
    a.movLoad(x64::X64Asm::R12, x64::X64Asm::RSP, 56);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.callRipMem(iatMap["CloseHandle"]);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R12);
    size_t fsDone = a.jmpPlaceholder();
    a.patchRel32(fsFail, a.pos());
    a.movImm64(x64::X64Asm::RAX, static_cast<uint64_t>(-1));
    a.patchRel32(fsDone, a.pos());
    emitHelperEpilogue();

    // ulang_read_file(rcx = path) -> rax (ulang string)
    a.align16();
    uint32_t readFileOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RDX, 0x80000000u);
    a.movImm32(x64::X64Asm::R8, 3);
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 32, 3);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 40, 0x80);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 48, 0);
    a.callRipMem(iatMap["CreateFileA"]);
    a.cmpRI(x64::X64Asm::RAX, -1);
    size_t rfEmpty = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);      // rbx = hFile
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RSP, 56);
    a.callRipMem(iatMap["GetFileSizeEx"]);
    a.movLoad(x64::X64Asm::R12, x64::X64Asm::RSP, 56); // r12 = size
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);      // r13 = str buf
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R12);
    a.xorRR(x64::X64Asm::R14, x64::X64Asm::R14);      // r14 = totalRead
    size_t rfLoop = a.pos();
    a.cmpRR(x64::X64Asm::R14, x64::X64Asm::R12);
    size_t rfLoopDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::R12);
    a.subRR(x64::X64Asm::R8, x64::X64Asm::R14);
    a.leaMem(x64::X64Asm::R9, x64::X64Asm::RSP, 56);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 56, 0);
    a.movStoreImm64ToMem(x64::X64Asm::RSP, 32, 0);
    a.callRipMem(iatMap["ReadFile"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t rfEof = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movLoad32(x64::X64Asm::RAX, x64::X64Asm::RSP, 56);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t rfEof2 = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.jmpTo(rfLoop);
    a.patchRel32(rfLoopDone, a.pos());
    a.patchRel32(rfEof, a.pos());
    a.patchRel32(rfEof2, a.pos());
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R14);
    a.leaMem(x64::X64Asm::RAX, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.movStoreByteImm(x64::X64Asm::RAX, 0, 0);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.callRipMem(iatMap["CloseHandle"]);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    size_t rfDone = a.jmpPlaceholder();
    a.patchRel32(rfEmpty, a.pos());
    a.movImm32(x64::X64Asm::RCX, 16);
    a.callTo(allocOff);
    a.movStoreImm64ToMem(x64::X64Asm::RAX, 0, 0);
    a.movStoreByteImm(x64::X64Asm::RAX, 8, 0);
    a.patchRel32(rfDone, a.pos());
    emitHelperEpilogue();

    auto emitWinWriteOrAppend = [&](bool append) -> uint32_t {
        a.align16();
        uint32_t off = static_cast<uint32_t>(a.pos());
        emitHelperPrologue();
        a.movRR(x64::X64Asm::R12, x64::X64Asm::RCX); // path
        a.movRR(x64::X64Asm::RCX, x64::X64Asm::RDX);
        a.callTo(strPtrOff);
        a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX); // content ptr
        a.movRR(x64::X64Asm::RCX, x64::X64Asm::R12);
        a.callTo(strPtrOff);
        a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
        a.movImm32(x64::X64Asm::RDX, 0x40000000u); // GENERIC_WRITE
        a.xorRR(x64::X64Asm::R8, x64::X64Asm::R8);
        a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
        a.movStoreImm64ToMem(x64::X64Asm::RSP, 32, append ? 4 : 2); // OPEN_ALWAYS / CREATE_ALWAYS
        a.movStoreImm64ToMem(x64::X64Asm::RSP, 40, 0x80);
        a.movStoreImm64ToMem(x64::X64Asm::RSP, 48, 0);
        a.callRipMem(iatMap["CreateFileA"]);
        a.cmpRI(x64::X64Asm::RAX, -1);
        size_t failJ = a.jccPlaceholder(x64::X64Asm::CC_E);
        a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
        if (append) {
            a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
            a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
            a.xorRR(x64::X64Asm::R8, x64::X64Asm::R8);
            a.movImm32(x64::X64Asm::R9, 2); // FILE_END
            a.callRipMem(iatMap["SetFilePointerEx"]);
        }
        a.movLoad(x64::X64Asm::R14, x64::X64Asm::R13, 0); // len
        a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15);      // written
        size_t wLoop = a.pos();
        a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R14);
        size_t wDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
        a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
        a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R13, 8);
        a.addRR(x64::X64Asm::RDX, x64::X64Asm::R15);
        a.movRR(x64::X64Asm::R8, x64::X64Asm::R14);
        a.subRR(x64::X64Asm::R8, x64::X64Asm::R15);
        a.leaMem(x64::X64Asm::R9, x64::X64Asm::RSP, 56);
        a.movStoreImm64ToMem(x64::X64Asm::RSP, 56, 0);
        a.movStoreImm64ToMem(x64::X64Asm::RSP, 32, 0);
        a.callRipMem(iatMap["WriteFile"]);
        a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
        size_t wErr = a.jccPlaceholder(x64::X64Asm::CC_E);
        a.movLoad32(x64::X64Asm::RAX, x64::X64Asm::RSP, 56);
        a.addRR(x64::X64Asm::R15, x64::X64Asm::RAX);
        a.jmpTo(wLoop);
        a.patchRel32(wDone, a.pos());
        a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
        a.callRipMem(iatMap["CloseHandle"]);
        a.movImm32(x64::X64Asm::RAX, 1);
        size_t okJ = a.jmpPlaceholder();
        a.patchRel32(wErr, a.pos());
        a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
        a.callRipMem(iatMap["CloseHandle"]);
        a.patchRel32(failJ, a.pos());
        a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
        a.patchRel32(okJ, a.pos());
        emitHelperEpilogue();
        return off;
    };
    uint32_t writeFileOff = emitWinWriteOrAppend(false);
    uint32_t appendFileOff = emitWinWriteOrAppend(true);

    // ulang_get_args() -> rax (list[string])
    a.align16();
    uint32_t getArgsOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callRipMem(iatMap["GetCommandLineA"]);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX); // rbx = cmdLine
    // Pass 1: count tokens in r12
    a.xorRR(x64::X64Asm::R12, x64::X64Asm::R12);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RBX);
    size_t p1Loop = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t p1Done = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, ' ');
    size_t p1Sp = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '\t');
    size_t p1Tab = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::R12, 1);
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p1NotQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.addRI(x64::X64Asm::RSI, 1);
    size_t p1QLoop = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t p1QEnd = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p1QClose = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p1QLoop);
    a.patchRel32(p1QClose, a.pos());
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p1Loop);
    a.patchRel32(p1QEnd, a.pos());
    a.jmpTo(p1Done);
    a.patchRel32(p1NotQ, a.pos());
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9); // r9 = inQuote (0/1)
    size_t p1WLoop = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t p1WEnd = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p1WNotQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.aluRI(6, x64::X64Asm::R9, 1); // xor r9, 1
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p1WLoop);
    a.patchRel32(p1WNotQ, a.pos());
    a.cmpRI(x64::X64Asm::R9, 0);
    size_t p1WInQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.cmpRI(x64::X64Asm::RAX, ' ');
    size_t p1WSp = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '\t');
    size_t p1WTab = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.patchRel32(p1WInQ, a.pos());
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p1WLoop);
    a.patchRel32(p1Sp, a.pos());
    a.patchRel32(p1Tab, a.pos());
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p1Loop);
    a.patchRel32(p1WEnd, a.pos());
    a.patchRel32(p1WSp, a.pos());
    a.patchRel32(p1WTab, a.pos());
    a.jmpTo(p1Loop);
    a.patchRel32(p1Done, a.pos());

    // cap = max(r12, 4) -> r13
    a.movRR(x64::X64Asm::R13, x64::X64Asm::R12);
    a.cmpRI(x64::X64Asm::R13, 4);
    size_t capOk = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R13, 4);
    a.patchRel32(capOk, a.pos());
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::R13);
    a.shlRI(x64::X64Asm::RCX, 3);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R14, x64::X64Asm::RAX); // r14 = data array
    a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15); // r15 = idx
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RBX);

    // Pass 2: extract tokens
    size_t p2Loop = a.pos();
    a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R12);
    size_t p2Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    size_t p2Skip = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, ' ');
    size_t p2Sp = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '\t');
    size_t p2Tab = a.jccPlaceholder(x64::X64Asm::CC_E);
    size_t p2Tok = a.jmpPlaceholder();
    a.patchRel32(p2Sp, a.pos());
    a.patchRel32(p2Tab, a.pos());
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p2Skip);
    a.patchRel32(p2Tok, a.pos());

    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p2NotQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.addRI(x64::X64Asm::RSI, 1);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSI); // start
    size_t p2QLoop = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t p2QEnd = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p2QEnd2 = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p2QLoop);
    a.patchRel32(p2QEnd, a.pos());
    a.patchRel32(p2QEnd2, a.pos());
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RSI);
    a.subRR(x64::X64Asm::RBX, x64::X64Asm::RDI); // rbx = tokLen
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p2QNoAdv = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.addRI(x64::X64Asm::RSI, 1);
    a.patchRel32(p2QNoAdv, a.pos());
    size_t p2AllocTok = a.jmpPlaceholder();

    a.patchRel32(p2NotQ, a.pos());
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9); // r9 = inQuote (0/1)
    size_t p2WLoop = a.pos();
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t p2WEnd = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '"');
    size_t p2WNotQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.aluRI(6, x64::X64Asm::R9, 1); // xor r9, 1
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p2WLoop);
    a.patchRel32(p2WNotQ, a.pos());
    a.cmpRI(x64::X64Asm::R9, 0);
    size_t p2WInQ = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.cmpRI(x64::X64Asm::RAX, ' ');
    size_t p2WSp = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.cmpRI(x64::X64Asm::RAX, '\t');
    size_t p2WTab = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.patchRel32(p2WInQ, a.pos());
    a.addRI(x64::X64Asm::RSI, 1);
    a.jmpTo(p2WLoop);
    a.patchRel32(p2WEnd, a.pos());
    a.patchRel32(p2WSp, a.pos());
    a.patchRel32(p2WTab, a.pos());
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RSI);
    a.subRR(x64::X64Asm::RBX, x64::X64Asm::RDI);

    a.patchRel32(p2AllocTok, a.pos());
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RBX, 9);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t cpTokLoop = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    size_t cpTokDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RDI);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RDX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(cpTokLoop);
    a.patchRel32(cpTokDone, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RBX);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::R15);
    a.shlRI(x64::X64Asm::RCX, 3);
    a.addRR(x64::X64Asm::RCX, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RCX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::R15, 1);
    a.jmpTo(p2Loop);
    a.patchRel32(p2Done, a.pos());

    // Allocate list header {data, len, cap}
    a.movImm32(x64::X64Asm::RCX, 24);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RAX, 8, x64::X64Asm::R12);
    a.movStore(x64::X64Asm::RAX, 16, x64::X64Asm::R13);
    emitHelperEpilogue();

    // 11. OS / Time / DLL / Virtual Memory / Env helpers (Windows KERNEL32)
    // ulang_time_ms() -> rax (Unix epoch ms)
    a.align16();
    uint32_t timeMsOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RSP, 48);
    a.callRipMem(iatMap["GetSystemTimeAsFileTime"]);
    a.movLoad(x64::X64Asm::RAX, x64::X64Asm::RSP, 48);
    a.movImm64(x64::X64Asm::RCX, 116444736000000000ULL);
    a.subRR(x64::X64Asm::RAX, x64::X64Asm::RCX);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RCX, 10000);
    a.divR(x64::X64Asm::RCX);
    emitHelperEpilogue();

    // ulang_sleep_ms(rcx = ms) -> 0
    a.align16();
    uint32_t sleepMsOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callRipMem(iatMap["Sleep"]);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    emitHelperEpilogue();

    // ulang_getpid() -> rax
    a.align16();
    uint32_t getPidOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callRipMem(iatMap["GetCurrentProcessId"]);
    emitHelperEpilogue();

    // ulang_dlopen(rcx = name) -> rax (HMODULE)
    a.align16();
    uint32_t dlopenOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["LoadLibraryA"]);
    emitHelperEpilogue();

    // ulang_dlsym(rcx = hModule, rdx = symName) -> rax (proc addr)
    a.align16();
    uint32_t dlsymOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RCX);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RDX);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["GetProcAddress"]);
    emitHelperEpilogue();

    // ulang_dlclose(rcx = hModule) -> rax (bool)
    a.align16();
    uint32_t dlcloseOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callRipMem(iatMap["FreeLibrary"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t dlcZero = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t dlcDone = a.jmpPlaceholder();
    a.patchRel32(dlcZero, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(dlcDone, a.pos());
    emitHelperEpilogue();

    // ulang_mmap_anon(rcx = size, rdx = prot) -> rax (ptr)
    a.align16();
    uint32_t mmapAnonOff = static_cast<uint32_t>(a.pos());
    {
        int32_t growRel = static_cast<int32_t>(mmapAnonOff) - static_cast<int32_t>(heapGrowPatch + 4);
        std::memcpy(&text[heapGrowPatch], &growRel, 4);
    }
    emitHelperPrologue();
    a.movImm32(x64::X64Asm::R9, 0x04); // PAGE_READWRITE
    a.testImm32(x64::X64Asm::RDX, 4);
    size_t mmNoExec = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::R9, 0x40); // PAGE_EXECUTE_READWRITE
    a.patchRel32(mmNoExec, a.pos());
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    a.movImm32(x64::X64Asm::R8, 0x103000); // MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN (keep above 0x10000000 sentinel)
    a.callRipMem(iatMap["VirtualAlloc"]);
    emitHelperEpilogue();

    // ulang_munmap(rcx = addr, rdx = len) -> rax (bool)
    a.align16();
    uint32_t munmapOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::R8, 0x8000); // MEM_RELEASE
    a.callRipMem(iatMap["VirtualFree"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t mumZero = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t mumDone = a.jmpPlaceholder();
    a.patchRel32(mumZero, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(mumDone, a.pos());
    emitHelperEpilogue();

    // ulang_delete_file(rcx = path) -> rax (bool)
    a.align16();
    uint32_t deleteFileOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["DeleteFileA"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t dfZero = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t dfDone = a.jmpPlaceholder();
    a.patchRel32(dfZero, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(dfDone, a.pos());
    emitHelperEpilogue();

    // ulang_make_dir(rcx = path) -> rax (bool)
    a.align16();
    uint32_t makeDirOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.callRipMem(iatMap["CreateDirectoryA"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t mdZero = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t mdDone = a.jmpPlaceholder();
    a.patchRel32(mdZero, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(mdDone, a.pos());
    emitHelperEpilogue();

    // ulang_chdir(rcx = path) -> rax (0 on success, -1 on fail)
    a.align16();
    uint32_t chdirOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["SetCurrentDirectoryA"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t cdFail = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t cdDone = a.jmpPlaceholder();
    a.patchRel32(cdFail, a.pos());
    a.movImm64(x64::X64Asm::RAX, static_cast<uint64_t>(-1));
    a.patchRel32(cdDone, a.pos());
    emitHelperEpilogue();

    // ulang_getcwd() -> rax (string)
    a.align16();
    uint32_t getcwdOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.movImm32(x64::X64Asm::RCX, 528);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movImm32(x64::X64Asm::RCX, 512);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RBX, 8);
    a.callRipMem(iatMap["GetCurrentDirectoryA"]);
    a.movStore(x64::X64Asm::RBX, 0, x64::X64Asm::RAX);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RBX, 8);
    a.addRR(x64::X64Asm::RCX, x64::X64Asm::RAX);
    a.movStoreByteImm(x64::X64Asm::RCX, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    emitHelperEpilogue();

    // ulang_getenv(rcx = name) -> rax (string)
    a.align16();
    uint32_t getenvOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::R12, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RCX, 4112);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RBX, 8);
    a.movImm32(x64::X64Asm::R8, 4096);
    a.callRipMem(iatMap["GetEnvironmentVariableA"]);
    a.movStore(x64::X64Asm::RBX, 0, x64::X64Asm::RAX);
    a.leaMem(x64::X64Asm::RCX, x64::X64Asm::RBX, 8);
    a.addRR(x64::X64Asm::RCX, x64::X64Asm::RAX);
    a.movStoreByteImm(x64::X64Asm::RCX, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    emitHelperEpilogue();

    // ulang_setenv(rcx = name, rdx = val) -> rax (bool)
    a.align16();
    uint32_t setenvOff = static_cast<uint32_t>(a.pos());
    emitHelperPrologue();
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RDX);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RBX, x64::X64Asm::RAX, 8);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RAX, 8);
    a.callRipMem(iatMap["SetEnvironmentVariableA"]);
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t seZero = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RAX, 1);
    size_t seDone = a.jmpPlaceholder();
    a.patchRel32(seZero, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(seDone, a.pos());
    emitHelperEpilogue();

    // 12. Native Async Fiber Scheduler Runtime
    uint32_t errValRVA = 0, errFlagRVA = 0, errTypeRVA = 0;
    bool foundErrVal = false, foundErrFlag = false, foundErrType = false;
    if (hasData) {
        for (uint32_t gi = 0; gi < art.globals.size(); ++gi) {
            if (art.globals[gi].name == "__ulang_error") { errValRVA = dataRVA + gi * 8; foundErrVal = true; }
            else if (art.globals[gi].name == "__ulang_error_flag") { errFlagRVA = dataRVA + gi * 8; foundErrFlag = true; }
            else if (art.globals[gi].name == "__ulang_error_type") { errTypeRVA = dataRVA + gi * 8; foundErrType = true; }
        }
    }
    uint32_t schedSlotsRVA = bssRVA + 32;
    AsyncHelperConfig asyncCfg;
    asyncCfg.isWin64 = true;
    asyncCfg.allocOff = allocOff;
    asyncCfg.mmapAnonOff = mmapAnonOff;
    asyncCfg.munmapOff = munmapOff;
    asyncCfg.timeMsOff = timeMsOff;
    asyncCfg.sleepMsOff = sleepMsOff;
    asyncCfg.hasErrSlots = (foundErrVal && foundErrFlag && foundErrType);
    asyncCfg.loadSchedSlot = [schedSlotsRVA](x64::X64Asm& asmObj, uint8_t reg, int idx) {
        asmObj.movLoadRip(reg, schedSlotsRVA + static_cast<uint32_t>(idx * 8));
    };
    asyncCfg.storeSchedSlot = [schedSlotsRVA](x64::X64Asm& asmObj, int idx, uint8_t reg) {
        asmObj.movStoreRip(schedSlotsRVA + static_cast<uint32_t>(idx * 8), reg);
    };
    asyncCfg.loadErrSlot = [errValRVA, errFlagRVA, errTypeRVA](x64::X64Asm& asmObj, uint8_t reg, int idx) {
        uint32_t rva = (idx == 0) ? errValRVA : ((idx == 1) ? errFlagRVA : errTypeRVA);
        asmObj.movLoadRip(reg, rva);
    };
    asyncCfg.storeErrSlot = [errValRVA, errFlagRVA, errTypeRVA](x64::X64Asm& asmObj, int idx, uint8_t reg) {
        uint32_t rva = (idx == 0) ? errValRVA : ((idx == 1) ? errFlagRVA : errTypeRVA);
        asmObj.movStoreRip(rva, reg);
    };
    AsyncRuntimeOffsets asyncOff = emitAsyncRuntimeHelpers(a, asyncCfg);

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 7. User code
    uint32_t userCodeStart = static_cast<uint32_t>(text.size());

    if (!isDll) {
        // Patch _start call to main
        uint32_t mainTarget = userCodeStart + art.entryOffset;
        int32_t relMain = static_cast<int32_t>(mainTarget) - static_cast<int32_t>(callMainPatch + 4);
        std::memcpy(&text[callMainPatch], &relMain, 4);
    }

    std::vector<uint8_t> userCodeCopy = art.code;
    // Emit 6-byte IAT jump thunks (jmp [rip + disp32]) after user code for imported DLL functions
    std::unordered_map<std::string, uint32_t> dllThunkOffset;
    for (const auto& fix : art.callFixups) {
        uint32_t targetHelper = 0;
        if (fix.funcName == "ulang_print") targetHelper = printOff;
        else if (fix.funcName == "ulang_println") targetHelper = printlnOff;
        else if (fix.funcName == "ulang_alloc") targetHelper = allocOff;
        else if (fix.funcName == "ulang_free") targetHelper = freeOff;
        else if (fix.funcName == "ulang_concat_str") targetHelper = concatOff;
        else if (fix.funcName == "ulang_str_eq") targetHelper = strEqOff;
        else if (fix.funcName == "ulang_str_ptr") targetHelper = strPtrOff;
        else if (fix.funcName == "ulang_str_to_int") targetHelper = strToIntOff;
        else if (fix.funcName == "ulang_int_to_str") targetHelper = intToStrOff;
        else if (fix.funcName == "ulang_float_to_str") targetHelper = floatToStrOff;
        else if (fix.funcName == "ulang_str_to_float") targetHelper = strToFloatOff;
        else if (fix.funcName == "ulang_file_exists") targetHelper = fileExistsOff;
        else if (fix.funcName == "ulang_file_size") targetHelper = fileSizeOff;
        else if (fix.funcName == "ulang_read_file") targetHelper = readFileOff;
        else if (fix.funcName == "ulang_write_file") targetHelper = writeFileOff;
        else if (fix.funcName == "ulang_async_spawn") targetHelper = asyncOff.spawnOff;
        else if (fix.funcName == "ulang_async_yield") targetHelper = asyncOff.yieldOff;
        else if (fix.funcName == "ulang_async_wait") targetHelper = asyncOff.waitOff;
        else if (fix.funcName == "ulang_async_wait_all") targetHelper = asyncOff.waitAllOff;
        else if (fix.funcName == "ulang_async_get_result") targetHelper = asyncOff.getResultOff;
        else if (fix.funcName == "ulang_async_sleep") targetHelper = asyncOff.sleepOff;
        else if (fix.funcName == "ulang_async_is_done") targetHelper = asyncOff.isDoneOff;
        else if (fix.funcName == "ulang_async_cancel") targetHelper = asyncOff.cancelOff;
        else if (fix.funcName == "ulang_async_task_id") targetHelper = asyncOff.taskIdOff;
        else if (fix.funcName == "ulang_append_file") targetHelper = appendFileOff;
        else if (fix.funcName == "ulang_get_args") targetHelper = getArgsOff;
        else if (fix.funcName == "ulang_time_ms") targetHelper = timeMsOff;
        else if (fix.funcName == "ulang_sleep_ms") targetHelper = sleepMsOff;
        else if (fix.funcName == "ulang_getpid") targetHelper = getPidOff;
        else if (fix.funcName == "ulang_dlopen") targetHelper = dlopenOff;
        else if (fix.funcName == "ulang_dlsym") targetHelper = dlsymOff;
        else if (fix.funcName == "ulang_dlclose") targetHelper = dlcloseOff;
        else if (fix.funcName == "ulang_mmap_anon") targetHelper = mmapAnonOff;
        else if (fix.funcName == "ulang_munmap") targetHelper = munmapOff;
        else if (fix.funcName == "ulang_delete_file") targetHelper = deleteFileOff;
        else if (fix.funcName == "ulang_make_dir") targetHelper = makeDirOff;
        else if (fix.funcName == "ulang_chdir") targetHelper = chdirOff;
        else if (fix.funcName == "ulang_getcwd") targetHelper = getcwdOff;
        else if (fix.funcName == "ulang_getenv") targetHelper = getenvOff;
        else if (fix.funcName == "ulang_setenv") targetHelper = setenvOff;
        else if (fix.funcName == "ExitProcess") {
            auto itT = dllThunkOffset.find(fix.funcName);
            if (itT != dllThunkOffset.end()) {
                targetHelper = itT->second;
            } else {
                uint32_t thunk = userCodeStart + static_cast<uint32_t>(userCodeCopy.size());
                int32_t dispIat = static_cast<int32_t>(iatMap["ExitProcess"]) -
                                  static_cast<int32_t>(textRVA + thunk + 6);
                userCodeCopy.push_back(0xFF);
                userCodeCopy.push_back(0x25);
                put32(userCodeCopy, static_cast<uint32_t>(dispIat));
                dllThunkOffset[fix.funcName] = thunk;
                targetHelper = thunk;
            }
        }
        else {
            auto itExt = extMap.find(fix.funcName);
            if (itExt != extMap.end()) {
                auto itT = dllThunkOffset.find(fix.funcName);
                if (itT != dllThunkOffset.end()) {
                    targetHelper = itT->second;
                } else {
                    std::string iatKey = itExt->second.dllName + ":" + itExt->second.exportName;
                    uint32_t iatSlotRVA = extIatMap[iatKey];
                    uint32_t thunkOffInText = userCodeStart + static_cast<uint32_t>(userCodeCopy.size());
                    uint32_t thunkInsEndRVA = textRVA + thunkOffInText + 6;
                    int32_t dispIat = static_cast<int32_t>(iatSlotRVA) - static_cast<int32_t>(thunkInsEndRVA);
                    userCodeCopy.push_back(0xFF);
                    userCodeCopy.push_back(0x25);
                    put32(userCodeCopy, static_cast<uint32_t>(dispIat));
                    dllThunkOffset[fix.funcName] = thunkOffInText;
                    targetHelper = thunkOffInText;
                }
            } else {
                std::printf("linkPE: unknown fixup %s\n", fix.funcName.c_str());
                return false;
            }
        }

        uint32_t absCallSite = userCodeStart + static_cast<uint32_t>(fix.insEnd);
        int32_t rel32 = static_cast<int32_t>(targetHelper) - static_cast<int32_t>(absCallSite);
        std::memcpy(&userCodeCopy[fix.patchOffset], &rel32, 4);
    }
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        int32_t disp = static_cast<int32_t>(dataRVA + 8u * fix.globalIndex) -
                       static_cast<int32_t>(textRVA + userCodeStart + fix.insEnd);
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    for (const auto& fix : art.rodataFixups) {
        int32_t disp = static_cast<int32_t>(constRVA + 8u + static_cast<uint32_t>(fix.rodataOffset)) -
                       static_cast<int32_t>(textRVA + userCodeStart + fix.insEnd);
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    text.insert(text.end(), userCodeCopy.begin(), userCodeCopy.end());

    // Finalize PE binary structure
    uint32_t textRawLen = alignUp(static_cast<uint32_t>(text.size()), peFileAlign);
    uint32_t textVirtLen = textVirtReserve;
    if (text.size() > textVirtReserve) {
        std::printf("linkPE: .text exceeds reserved virtual window\n");
        return false;
    }

    // Fill Export Directory inside rdata if DLL
    uint32_t exportDirRVA = 0;
    if (isDll && !validExports.empty()) {
        exportDirRVA = constRVA + exportDirOffsetInRdata;
        uint32_t nExp = static_cast<uint32_t>(validExports.size());
        uint32_t off = exportDirOffsetInRdata;
        uint32_t addrFuncsOff = off + 40;
        uint32_t addrNamesOff = addrFuncsOff + nExp * 4;
        uint32_t addrOrdsOff = addrNamesOff + nExp * 4;
        uint32_t dllNameOffInRdata = addrOrdsOff + nExp * 2;
        uint32_t namesStrOff = dllNameOffInRdata + static_cast<uint32_t>(dllFileName.size() + 1);

        auto wr32 = [&](uint32_t o, uint32_t v) { std::memcpy(&rdata[o], &v, 4); };
        auto wr16 = [&](uint32_t o, uint16_t v) { std::memcpy(&rdata[o], &v, 2); };

        wr16(off + 8, 1);  // MajorVersion
        wr32(off + 12, constRVA + dllNameOffInRdata);
        wr32(off + 16, 1); // Base
        wr32(off + 20, nExp);
        wr32(off + 24, nExp);
        wr32(off + 28, constRVA + addrFuncsOff);
        wr32(off + 32, constRVA + addrNamesOff);
        wr32(off + 36, constRVA + addrOrdsOff);

        std::memcpy(&rdata[dllNameOffInRdata], dllFileName.c_str(), dllFileName.size() + 1);
        uint32_t curNameOff = namesStrOff;
        for (uint32_t i = 0; i < nExp; ++i) {
            uint32_t fnOff = art.functionRVAs.at(validExports[i].irFuncName);
            wr32(addrFuncsOff + i * 4, textRVA + userCodeStart + fnOff);
            wr32(addrNamesOff + i * 4, constRVA + curNameOff);
            wr16(addrOrdsOff + i * 2, static_cast<uint16_t>(i));
            const std::string& nm = validExports[i].exportName;
            std::memcpy(&rdata[curNameOff], nm.c_str(), nm.size() + 1);
            curNameOff += static_cast<uint32_t>(nm.size() + 1);
        }
    }

    // Build rdata contents
    std::vector<uint8_t> rdataSection(hdrArea + rdata.size(), 0);
    for (size_t g = 0; g < dllGroups.size(); ++g) {
        const auto& grp = dllGroups[g];
        uint32_t idtOff = idtOffset + static_cast<uint32_t>(g * 20);
        uint32_t idtILT = rdataRVA + grp.iltOffset;
        uint32_t idtName = rdataRVA + grp.nameOffset;
        uint32_t idtIAT = rdataRVA + grp.iatOffset;
        std::memcpy(&rdataSection[idtOff + 0], &idtILT, 4);
        std::memcpy(&rdataSection[idtOff + 12], &idtName, 4);
        std::memcpy(&rdataSection[idtOff + 16], &idtIAT, 4);
        std::memcpy(&rdataSection[grp.nameOffset], grp.name.c_str(), grp.name.size() + 1);
        for (size_t i = 0; i < grp.funcs.size(); ++i) {
            uint64_t v = rdataRVA + grp.hintOffsets[i];
            std::memcpy(&rdataSection[grp.iatOffset + i * 8], &v, 8);
            std::memcpy(&rdataSection[grp.iltOffset + i * 8], &v, 8);
            std::memcpy(&rdataSection[grp.hintOffsets[i] + 2], grp.funcs[i].c_str(), grp.funcs[i].size() + 1);
        }
    }
    std::memcpy(&rdataSection[hdrArea], rdata.data(), rdata.size());

    uint32_t rdataRawLen = alignUp(static_cast<uint32_t>(rdataSection.size()), peFileAlign);
    uint32_t rdataVirtLen = alignUp(static_cast<uint32_t>(rdataSection.size()), peSectAlign);
    uint32_t bssVirtLen = kBssVirtLen; // 16MB initial .bss arena (grows via VirtualAlloc)
    uint32_t dataVirtLen = hasData ? alignUp(dataSize, peSectAlign) : 0;
    uint32_t dataRawLen = hasData ? alignUp(dataSize, peFileAlign) : 0;
    uint32_t metaVirtLen = hasMeta ? alignUp(static_cast<uint32_t>(metadataText.size()), peSectAlign) : 0;
    uint32_t metaRawLen = hasMeta ? alignUp(static_cast<uint32_t>(metadataText.size()), peFileAlign) : 0;
    uint32_t relocVirtLen = isDll ? peSectAlign : 0;
    uint32_t relocRawLen = isDll ? peFileAlign : 0;

    uint16_t numSections = 3; // .text, .rdata, .bss
    if (hasData) numSections++;
    if (hasMeta) numSections++;
    if (isDll) numSections++;

    std::vector<uint8_t> pe;
    auto emitSectionHeader = [&](const char* name, uint32_t virtSize, uint32_t virtAddr,
                                 uint32_t rawSize, uint32_t rawPtr, uint32_t characteristics) {
        size_t nameLen = std::strlen(name);
        for (size_t i = 0; i < 8; ++i) {
            pe.push_back((i < nameLen) ? static_cast<uint8_t>(name[i]) : 0);
        }
        put32(pe, virtSize);
        put32(pe, virtAddr);
        put32(pe, rawSize);
        put32(pe, rawPtr);
        put32(pe, 0);
        put32(pe, 0);
        put16(pe, 0);
        put16(pe, 0);
        put32(pe, characteristics);
    };

    // DOS Header (64 bytes)
    pe.insert(pe.end(), {'M', 'Z'});
    pe.resize(0x3C, 0);
    put32(pe, 0x40); // e_lfanew = 0x40

    // PE Signature (4 bytes)
    pe.insert(pe.end(), {'P', 'E', 0, 0});

    // COFF Header (20 bytes)
    put16(pe, 0x8664); // AMD64
    put16(pe, numSections);
    put32(pe, 0);      // TimeDateStamp
    put32(pe, 0);      // PointerToSymbolTable
    put32(pe, 0);      // NumberOfSymbols
    put16(pe, 0xF0);   // SizeOfOptionalHeader
    put16(pe, isDll ? 0x2022 : 0x0022); // IMAGE_FILE_DLL when DLL

    // Optional Header (PE32+, 240 bytes)
    put16(pe, 0x020B); // PE32+
    put16(pe, 0x0100); // LinkerVersion 1.0
    put32(pe, textRawLen);
    put32(pe, rdataRawLen + metaRawLen + relocRawLen);
    put32(pe, 0);      // SizeOfUninitializedData
    put32(pe, 0x1000); // AddressOfEntryPoint (_start / DllMain)
    put32(pe, 0x1000); // BaseOfCode
    put64(pe, imageBase);
    put32(pe, peSectAlign);
    put32(pe, peFileAlign);
    put16(pe, 6); put16(pe, 0); // OS Version 6.0
    put16(pe, 0); put16(pe, 0); // Image Version
    put16(pe, 6); put16(pe, 0); // Subsystem Version 6.0
    put32(pe, 0);               // Win32VersionValue
    uint32_t sizeOfImage = bssRVA + bssVirtLen;
    put32(pe, sizeOfImage);
    put32(pe, 0x400);           // SizeOfHeaders
    put32(pe, 0);               // CheckSum
    put16(pe, noConsole ? 2 : 3); // Subsystem: 2=GUI, 3=CUI
    put16(pe, 0x0160);          // DllCharacteristics
    put64(pe, 0x100000);        // SizeOfStackReserve (1MB)
    put64(pe, 0x10000);         // SizeOfStackCommit (64KB)
    put64(pe, 0x100000);        // SizeOfHeapReserve
    put64(pe, 0x10000);         // SizeOfHeapCommit
    put32(pe, 0);               // LoaderFlags
    put32(pe, 16);              // NumberOfRvaAndSizes

    // 16 Data Directories
    for (int i = 0; i < 16; ++i) {
        if (i == 0 && exportDirRVA != 0) { // Export Directory
            put32(pe, exportDirRVA);
            put32(pe, exportDirSize);
        } else if (i == 1) { // Import Directory
            put32(pe, rdataRVA + idtOffset);
            put32(pe, idtSize);
        } else if (i == 5 && isDll) { // Base Relocation Table
            put32(pe, relocRVA);
            put32(pe, 8);
        } else if (i == 12) { // IAT Directory
            put32(pe, rdataRVA);
            put32(pe, iatSize);
        } else {
            put32(pe, 0);
            put32(pe, 0);
        }
    }

    // Section Headers
    uint32_t curRaw = 0x400;
    emitSectionHeader(".text", textVirtLen, 0x1000, textRawLen, curRaw, 0x60000020);
    curRaw += textRawLen;
    emitSectionHeader(".rdata", rdataVirtLen, rdataRVA, rdataRawLen, curRaw, 0x40000040);
    curRaw += rdataRawLen;
    if (hasData) {
        emitSectionHeader(".data", dataVirtLen, dataRVA, dataRawLen, curRaw, 0xC0000040);
        curRaw += dataRawLen;
    }
    if (hasMeta) {
        emitSectionHeader(".ulmeta", metaVirtLen, metaRVA, metaRawLen, curRaw, 0x40000040);
        curRaw += metaRawLen;
    }
    if (isDll) {
        emitSectionHeader(".reloc", relocVirtLen, relocRVA, relocRawLen, curRaw, 0x42000040);
        curRaw += relocRawLen;
    }
    emitSectionHeader(".bss", bssVirtLen, bssRVA, 0, 0, 0xC0000080);

    // Pad headers to 0x400
    while (pe.size() < 0x400) pe.push_back(0);

    // .text section
    pe.insert(pe.end(), text.begin(), text.end());
    while (pe.size() % peFileAlign != 0) pe.push_back(0);

    // .rdata section
    pe.insert(pe.end(), rdataSection.begin(), rdataSection.end());
    while (pe.size() % peFileAlign != 0) pe.push_back(0);

    // .data section
    if (hasData) {
        for (const auto& g : art.globals) put64(pe, g.initValue);
        while (pe.size() % peFileAlign != 0) pe.push_back(0);
    }

    // .ulmeta section
    if (hasMeta) {
        pe.insert(pe.end(), metadataText.begin(), metadataText.end());
        while (pe.size() % peFileAlign != 0) pe.push_back(0);
    }

    // .reloc section (minimal valid 8-byte block: VirtualAddress=0x1000, SizeOfBlock=8)
    if (isDll) {
        put32(pe, 0x1000);
        put32(pe, 8);
        while (pe.size() % peFileAlign != 0) pe.push_back(0);
    }

    // Write file
    std::ofstream out(outputPath, std::ios::binary);
    if (!out) {
        std::printf("linkPE: cannot open output %s\n", outputPath.c_str());
        return false;
    }
    out.write(reinterpret_cast<const char*>(pe.data()), pe.size());
    return true;
}

} // namespace

bool linkPE(const codegen::x64::CompiledArtifact& art, const std::string& outputPath, bool noConsole) {
    return linkPEImpl(art, outputPath, noConsole, false, "", {}, "");
}

bool linkPEDLL(const codegen::x64::CompiledArtifact& art,
               const std::string& outputPath,
               const std::string& dllFileName,
               const std::vector<DLLExport>& exports,
               const std::string& metadataText) {
    return linkPEImpl(art, outputPath, false, true, dllFileName, exports, metadataText);
}

} // namespace ulang::link::pe
