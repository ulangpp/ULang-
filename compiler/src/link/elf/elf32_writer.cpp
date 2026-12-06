// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/elf/elf32_writer.h"
#include <cstring>
#include <fstream>
#include <vector>

namespace ulang::link::elf32 {
namespace {

inline void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v)); b.push_back(static_cast<uint8_t>(v >> 8));
}
inline void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

} // namespace

bool linkELF32(const codegen::x86::CompiledArtifact32& art, const std::string& outputPath) {
    constexpr uint32_t kElfBase = 0x08048000;
    constexpr uint32_t kTextOff = 0x1000;
    constexpr uint32_t kDataOff = 0x2000;
    constexpr uint32_t kTextVa = kElfBase + kTextOff;   // 0x08049000
    constexpr uint32_t kDataVa = kElfBase + kDataOff;   // 0x0804A000
    constexpr uint32_t rodataBase = kDataVa + 4;        // first literal length word

    std::vector<uint8_t> text;
    uint32_t mainRva = art.entryOffset;
    auto itMain = art.functionRVAs.find("main");
    if (itMain != art.functionRVAs.end()) mainRva = itMain->second;
    else {
        auto itK = art.functionRVAs.find("kernel_main");
        if (itK != art.functionRVAs.end()) mainRva = itK->second;
    }
    text.push_back(0xE8);
    size_t startCallPatch = text.size();
    put32(text, 0);
    text.insert(text.end(), {0x31, 0xC0, 0x31, 0xDB, 0xCD, 0x80});

    auto helper = [&](std::initializer_list<uint8_t> bytes) {
        while (text.size() % 16 != 0) text.push_back(0x90);
        uint32_t off = static_cast<uint32_t>(text.size());
        text.insert(text.end(), bytes);
        return off;
    };

    uint32_t heapSlotIndex = (art.globals.size() > 2) ? (uint32_t)art.globals.size() - 2 : 0;
    uint32_t heapAddr = kDataVa + 8 * heapSlotIndex;

    // ulang_print
    uint32_t printOff = helper({});
    {
        text.insert(text.end(), {0x8B, 0x44, 0x24, 0x04});
        text.insert(text.end(), {0x3D, 0x00, 0x00, 0x00, 0x10});
        text.insert(text.end(), {0x73, 0x05});
        text.insert(text.end(), {0x05}); put32(text, rodataBase);
        text.insert(text.end(), {0x89, 0xC2});
        text.insert(text.end(), {0x8B, 0x0A});
        text.insert(text.end(), {0x83, 0xC2, 0x04});
        text.insert(text.end(), {0xBB, 0x01, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xB8, 0x04, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xCD, 0x80, 0xC3});
    }

    // ulang_println
    uint32_t printlnOff = helper({});
    {
        text.insert(text.end(), {0xE8}); put32(text, (int32_t)(printOff - (text.size() + 4)));
        text.insert(text.end(), {0xBA}); put32(text, kDataVa);
        text.insert(text.end(), {0xB9, 0x01, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xBB, 0x01, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xB8, 0x04, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xCD, 0x80, 0xC3});
    }

    // ulang_alloc
    uint32_t allocOff = helper({});
    {
        text.insert(text.end(), {0x8B, 0x44, 0x24, 0x04});
        text.insert(text.end(), {0x83, 0xC0, 0x0F});
        text.insert(text.end(), {0x83, 0xE0, 0xF0});
        text.insert(text.end(), {0xA1}); put32(text, heapAddr);
        text.insert(text.end(), {0x89, 0xC2});
        text.insert(text.end(), {0x01, 0xC2});
        text.insert(text.end(), {0xA3}); put32(text, heapAddr);
        text.insert(text.end(), {0x89, 0xD0});
        text.insert(text.end(), {0xC3});
    }
    uint32_t freeOff = helper({0xC3});

    // ulang_str_ptr
    uint32_t strPtrOff = helper({});
    {
        text.insert(text.end(), {0x8B, 0x44, 0x24, 0x04});
        text.insert(text.end(), {0x3D, 0x00, 0x00, 0x00, 0x10});
        text.insert(text.end(), {0x73, 0x05});
        text.insert(text.end(), {0x05}); put32(text, rodataBase);
        text.insert(text.end(), {0xC3});
    }

    // ulang_str_eq
    uint32_t strEqOff = helper({});
    {
        text.insert(text.end(), {0x55, 0x89, 0xE5, 0x53, 0x56, 0x57});
        text.insert(text.end(), {0x8B, 0x75, 0x08});
        text.insert(text.end(), {0x8B, 0x7D, 0x0C});
        text.insert(text.end(), {0x81, 0xFE, 0x00, 0x00, 0x00, 0x10});
        text.insert(text.end(), {0x73, 0x05});
        text.insert(text.end(), {0x81, 0xC6}); put32(text, rodataBase);
        text.insert(text.end(), {0x81, 0xFF, 0x00, 0x00, 0x00, 0x10});
        text.insert(text.end(), {0x73, 0x05});
        text.insert(text.end(), {0x81, 0xC7}); put32(text, rodataBase);
        text.insert(text.end(), {0x8B, 0x0E});
        text.insert(text.end(), {0x3B, 0x0F});
        text.insert(text.end(), {0x75, 0x1A});
        text.insert(text.end(), {0x83, 0xC6, 0x04});
        text.insert(text.end(), {0x83, 0xC7, 0x04});
        text.insert(text.end(), {0x31, 0xC0});
        text.insert(text.end(), {0xF3, 0xA6});
        text.insert(text.end(), {0x0F, 0x94, 0xC0});
        text.insert(text.end(), {0x0F, 0xB6, 0xC0});
        text.insert(text.end(), {0xEB, 0x02});
        text.insert(text.end(), {0x31, 0xC0});
        text.insert(text.end(), {0x5F, 0x5E, 0x5B, 0x5D, 0xC3});
    }

    // ulang_str_to_int
    uint32_t strToIntOff = helper({});
    {
        text.insert(text.end(), {0x55, 0x89, 0xE5, 0x53, 0x56, 0x57});
        text.insert(text.end(), {0x8B, 0x75, 0x08});
        text.insert(text.end(), {0x81, 0xFE, 0x00, 0x00, 0x00, 0x10});
        text.insert(text.end(), {0x73, 0x05});
        text.insert(text.end(), {0x81, 0xC6}); put32(text, rodataBase);
        text.insert(text.end(), {0x8B, 0x0E});
        text.insert(text.end(), {0x8D, 0x56, 0x04});
        text.insert(text.end(), {0x31, 0xC0});
        text.insert(text.end(), {0x31, 0xDB});
        text.insert(text.end(), {0x85, 0xC9});
        text.insert(text.end(), {0x74, 0x2C});
        text.insert(text.end(), {0x0F, 0xB6, 0x3A});
        text.insert(text.end(), {0x83, 0xFF, 0x2D});
        text.insert(text.end(), {0x75, 0x08});
        text.insert(text.end(), {0xBB, 0x01, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0x42, 0x49});
        text.insert(text.end(), {0x85, 0xC9});
        text.insert(text.end(), {0x74, 0x1B});
        text.insert(text.end(), {0x0F, 0xB6, 0x3A});
        text.insert(text.end(), {0x83, 0xEF, 0x30});
        text.insert(text.end(), {0x83, 0xFF, 0x09});
        text.insert(text.end(), {0x77, 0x11});
        text.insert(text.end(), {0x6B, 0xC0, 0x0A});
        text.insert(text.end(), {0x01, 0xF8});
        text.insert(text.end(), {0x42, 0x49});
        text.insert(text.end(), {0xEB, 0xE8});
        text.insert(text.end(), {0x85, 0xDB});
        text.insert(text.end(), {0x74, 0x02});
        text.insert(text.end(), {0xF7, 0xD8});
        text.insert(text.end(), {0x5F, 0x5E, 0x5B, 0x5D, 0xC3});
    }

    // ulang_int_to_str
    uint32_t intToStrOff = helper({});
    {
        text.insert(text.end(), {0x55, 0x89, 0xE5, 0x83, 0xEC, 0x14, 0x53, 0x56, 0x57});
        text.insert(text.end(), {0x8B, 0x45, 0x08});
        text.insert(text.end(), {0x89, 0xC3});
        text.insert(text.end(), {0x31, 0xF6});
        text.insert(text.end(), {0x85, 0xDB});
        text.insert(text.end(), {0x79, 0x06});
        text.insert(text.end(), {0xF7, 0xDB});
        text.insert(text.end(), {0xBE, 0x01, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0x8D, 0x7D, 0xFF});
        text.insert(text.end(), {0x31, 0xC9});
        text.insert(text.end(), {0x85, 0xDB});
        text.insert(text.end(), {0x75, 0x0B});
        text.insert(text.end(), {0x4F});
        text.insert(text.end(), {0xC6, 0x07, 0x30});
        text.insert(text.end(), {0x41});
        text.insert(text.end(), {0xEB, 0x1C});
        text.insert(text.end(), {0x31, 0xD2});
        text.insert(text.end(), {0x89, 0xD8});
        text.insert(text.end(), {0xBB, 0x0A, 0x00, 0x00, 0x00});
        text.insert(text.end(), {0xF7, 0xF3});
        text.insert(text.end(), {0x89, 0xC3});
        text.insert(text.end(), {0x80, 0xC2, 0x30});
        text.insert(text.end(), {0x4F});
        text.insert(text.end(), {0x88, 0x17});
        text.insert(text.end(), {0x41});
        text.insert(text.end(), {0x85, 0xDB});
        text.insert(text.end(), {0x75, 0xEA});
        text.insert(text.end(), {0x85, 0xF6});
        text.insert(text.end(), {0x74, 0x05});
        text.insert(text.end(), {0x4F});
        text.insert(text.end(), {0xC6, 0x07, 0x2D});
        text.insert(text.end(), {0x41});
        // save src (edi) on stack
        text.insert(text.end(), {0x89, 0x7D, 0xF0}); // mov [ebp-16], edi
        text.insert(text.end(), {0x89, 0xCB});        // ebx = count
        text.insert(text.end(), {0x89, 0xC8});        // eax = count
        text.insert(text.end(), {0x83, 0xC0, 0x05}); // +5
        text.insert(text.end(), {0x50});              // push size
        size_t callSite = text.size();
        text.insert(text.end(), {0xE8}); put32(text, 0); // call alloc
        {
            int32_t rel = (int32_t)allocOff - (int32_t)(callSite + 5);
            std::memcpy(&text[callSite + 1], &rel, 4);
        }
        text.insert(text.end(), {0x83, 0xC4, 0x04});  // add esp,4
        // save allocated ptr
        text.insert(text.end(), {0x89, 0x45, 0xF4});  // mov [ebp-12], eax
        text.insert(text.end(), {0x89, 0x18});        // mov [eax], ebx (length)
        text.insert(text.end(), {0x89, 0xC7});        // edi = ptr (will become dst)
        text.insert(text.end(), {0x83, 0xC7, 0x04});  // edi = ptr+4 (dst)
        text.insert(text.end(), {0x8B, 0x75, 0xF0});  // esi = src
        text.insert(text.end(), {0x89, 0xD9});        // ecx = count (ebx)
        text.insert(text.end(), {0xF3, 0xA4});        // rep movsb
        text.insert(text.end(), {0xC6, 0x07, 0x00});  // mov byte [edi],0
        text.insert(text.end(), {0x8B, 0x45, 0xF4});  // eax = ptr
        text.insert(text.end(), {0x5F, 0x5E, 0x5B, 0x5D, 0xC3});
    }

    // ulang_concat_str: not yet implemented in 32-bit backend; return 0.
    uint32_t concatOff = helper({0x31, 0xC0, 0xC3});
    uint32_t stubOff = helper({0x31, 0xC0, 0xC3});

    // User code.
    uint32_t userStart = static_cast<uint32_t>(text.size());
    uint32_t startRel = (userStart + mainRva) - 5;
    std::memcpy(&text[startCallPatch], &startRel, 4);
    std::vector<uint8_t> code = art.code;
    for (const auto& fix : art.callFixups) {
        uint32_t target = 0;
        if (fix.funcName == "ulang_print") target = printOff;
        else if (fix.funcName == "ulang_println") target = printlnOff;
        else if (fix.funcName == "ulang_alloc") target = allocOff;
        else if (fix.funcName == "ulang_free") target = freeOff;
        else if (fix.funcName == "ulang_str_ptr") target = strPtrOff;
        else if (fix.funcName == "ulang_str_eq") target = strEqOff;
        else if (fix.funcName == "ulang_str_to_int") target = strToIntOff;
        else if (fix.funcName == "ulang_int_to_str") target = intToStrOff;
        else if (fix.funcName == "ulang_concat_str") target = concatOff;
        else target = stubOff;
        uint32_t rel = target - (userStart + fix.insEnd);
        std::memcpy(&code[fix.patchOffset], &rel, 4);
    }
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        uint32_t va = kDataVa + 8 * fix.globalIndex;
        std::memcpy(&code[fix.patchOffset], &va, 4);
    }
    text.insert(text.end(), code.begin(), code.end());

    // ELF32 header and program headers.
    std::vector<uint8_t> elf(0x1000, 0);
    auto set16 = [&](size_t at, uint16_t v) { std::memcpy(&elf[at], &v, 2); };
    auto set32 = [&](size_t at, uint32_t v) { std::memcpy(&elf[at], &v, 4); };
    elf[0] = 0x7F; elf[1] = 'E'; elf[2] = 'L'; elf[3] = 'F';
    elf[4] = 1; elf[5] = 1; elf[6] = 1;
    set16(16, 2);
    set16(18, 3);
    set32(20, 1);
    set32(24, kTextVa);
    set32(28, 52);
    set32(32, 0);
    set32(36, 0);
    set16(40, 52);
    set16(42, 32);
    set16(44, 2);
    set16(46, 40); set16(48, 0); set16(50, 0);

    size_t ph1 = 52;
    set32(ph1, 1); set32(ph1 + 4, kTextOff); set32(ph1 + 8, kTextVa);
    set32(ph1 + 12, kTextVa);
    set32(ph1 + 16, static_cast<uint32_t>(text.size()));
    set32(ph1 + 20, static_cast<uint32_t>(text.size()));
    set32(ph1 + 24, 5); set32(ph1 + 28, 0x1000);

    std::vector<uint8_t> data;
    data.insert(data.end(), {'\n', 0, 0, 0});
    data.insert(data.end(), art.readOnlyData.begin(), art.readOnlyData.end());
    for (const auto& g : art.globals) put32(data, static_cast<uint32_t>(g.initValue));

    size_t ph2 = ph1 + 32;
    set32(ph2, 1); set32(ph2 + 4, kDataOff); set32(ph2 + 8, kDataVa);
    set32(ph2 + 12, kDataVa);
    set32(ph2 + 16, static_cast<uint32_t>(data.size()));
    set32(ph2 + 20, static_cast<uint32_t>(data.size()) + 0x10000);
    set32(ph2 + 24, 6); set32(ph2 + 28, 0x1000);

    elf.resize(kTextOff);
    elf.insert(elf.end(), text.begin(), text.end());
    elf.resize(kDataOff);
    elf.insert(elf.end(), data.begin(), data.end());

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), elf.size());
    return out.good();
}

} // namespace ulang::link::elf32
