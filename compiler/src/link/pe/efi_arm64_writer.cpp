// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/pe/efi_arm64_writer.h"
#include "link/arm64_helpers.h"
#include <cstring>
#include <fstream>
#include <vector>

namespace ulang::link::efi_arm64 {

namespace {

using arm64::Arm64Asm;
using arm64::Arm64RuntimeTable;

inline uint32_t alignUp(uint32_t v, uint32_t a) { return (v + a - 1) / a * a; }
inline void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v));
    b.push_back(static_cast<uint8_t>(v >> 8));
}
inline void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}
inline void put64(std::vector<uint8_t>& b, uint64_t v) {
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

} // namespace

bool linkEFIApp_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath) {
    constexpr uint64_t imageBase = 0x400000ULL;
    constexpr uint32_t textRVA = 0x1000u;
    constexpr uint64_t textBase = imageBase + textRVA;
    constexpr uint32_t bssSize = 0x100000u; // 1 MiB heap

    std::vector<uint8_t> text;
    Arm64Asm a(text, textBase);
    Arm64RuntimeTable rt;

    // _start(x0 = ImageHandle, x1 = SystemTable): preserve x0/x1, init heap via PC-relative ADRP, tail-branch
    rt.heapSlotsFixups.push_back(a.pos());
    a.adrpAdd(9, 0);
    size_t bssInitFixup = a.pos();
    a.adrpAdd(10, 0);
    a.str(10, 9, 0);
    a.str(Arm64Asm::XZR, 9, 1);
    size_t branchEntryPatch = a.bPlaceholder();

    // Stub print/println for EFI (console output uses SystemTable->ConOut->OutputString)
    a.align16();
    rt.printOff = static_cast<uint32_t>(a.pos());
    a.ret();
    a.align16();
    rt.printlnOff = static_cast<uint32_t>(a.pos());
    a.ret();

    arm64::emitHeapHelpers(a, 0, rt);
    arm64::emitStringHelpers(a, 0, rt);
    arm64::emitMathHelpers(a, rt);
    arm64::emitFreestandingIoStubs(a, rt);

    uint32_t expectedUserStart = alignUp(static_cast<uint32_t>(text.size()), 16);
    uint32_t expectedTextEnd = expectedUserStart + static_cast<uint32_t>(art.code.size());
    uint32_t textRaw = alignUp(expectedTextEnd, 0x200u);
    uint32_t textVirt = alignUp(expectedTextEnd, 0x1000u);

    uint32_t dataRVA = textRVA + textVirt;
    uint32_t heapSlotRVA = dataRVA + static_cast<uint32_t>(art.globals.size() * 8u);
    uint32_t rodataRVA = heapSlotRVA + 16u;
    uint32_t dataSize = static_cast<uint32_t>(art.globals.size() * 8u) + 16u + 8u +
                        static_cast<uint32_t>(art.readOnlyData.size());
    uint32_t dataRaw = alignUp(dataSize, 0x200u);
    uint32_t dataVirt = alignUp(dataSize, 0x1000u);

    uint32_t bssRVA = dataRVA + dataVirt;

    Arm64Asm::patchAdrpAddAt(text, bssInitFixup, textBase + bssInitFixup, imageBase + bssRVA);
    arm64::patchRuntimeAdrpFixups(text, textBase, imageBase + rodataRVA + 8, imageBase + heapSlotRVA, rt);

    uint32_t userCodeStart = 0;
    if (!arm64::appendAndPatchUserCode(text, textBase, imageBase + dataRVA, art, rt, userCodeStart)) {
        return false;
    }

    uint32_t target = art.entryOffset;
    auto it = art.functionRVAs.find("efi_main");
    if (it != art.functionRVAs.end()) target = it->second;
    a.patch26(branchEntryPatch, userCodeStart + target);

    std::vector<uint8_t> pe;
    pe.insert(pe.end(), {'M', 'Z'});
    pe.resize(0x3C, 0);
    put32(pe, 0x40);
    pe.insert(pe.end(), {'P', 'E', 0, 0});

    put16(pe, 0xAA64);   // IMAGE_FILE_MACHINE_ARM64
    put16(pe, 3);        // .text, .data, .bss
    put32(pe, 0); put32(pe, 0); put32(pe, 0);
    put16(pe, 0xF0);
    put16(pe, 0x0022);   // EXECUTABLE_IMAGE | LARGE_ADDRESS_AWARE

    put16(pe, 0x020B);   // PE32+
    put16(pe, 0x0100);
    put32(pe, textRaw);
    put32(pe, dataRaw);
    put32(pe, 0);
    put32(pe, textRVA);
    put32(pe, textRVA);
    put64(pe, imageBase);
    put32(pe, 0x1000);
    put32(pe, 0x200);
    put16(pe, 6); put16(pe, 0);
    put16(pe, 0); put16(pe, 0);
    put16(pe, 6); put16(pe, 0);
    put32(pe, 0);
    put32(pe, alignUp(bssRVA + bssSize, 0x1000u));
    put32(pe, 0x400);
    put32(pe, 0);
    put16(pe, 10);       // Subsystem: EFI_APPLICATION
    put16(pe, 0);
    put64(pe, 0x100000); put64(pe, 0x10000);
    put64(pe, 0x100000); put64(pe, 0x10000);
    put32(pe, 0);
    put32(pe, 16);
    for (int i = 0; i < 16; ++i) { put32(pe, 0); put32(pe, 0); }

    auto section = [&](const char* name, uint32_t vsize, uint32_t rva,
                       uint32_t rawSize, uint32_t rawPtr, uint32_t flags) {
        size_t len = std::strlen(name);
        for (size_t i = 0; i < 8; ++i) {
            pe.push_back(i < len ? static_cast<uint8_t>(name[i]) : 0);
        }
        put32(pe, vsize); put32(pe, rva); put32(pe, rawSize); put32(pe, rawPtr);
        put32(pe, 0); put32(pe, 0); put16(pe, 0); put16(pe, 0);
        put32(pe, flags);
    };
    section(".text", textVirt, textRVA, textRaw, 0x400, 0x60000020);
    section(".data", dataVirt, dataRVA, dataRaw, 0x400 + textRaw, 0xC0000040);
    section(".bss",  bssSize,  bssRVA,  0,       0,               0xC0000080);

    while (pe.size() < 0x400) pe.push_back(0);
    pe.insert(pe.end(), text.begin(), text.end());
    while (pe.size() < 0x400 + textRaw) pe.push_back(0);
    for (const auto& g : art.globals) put64(pe, g.initValue);
    put64(pe, 0); // heapSlot (set in _start)
    put64(pe, 0); // freeSlot
    pe.push_back('\n');
    for (int i = 0; i < 7; ++i) pe.push_back(0);
    pe.insert(pe.end(), art.readOnlyData.begin(), art.readOnlyData.end());
    while (pe.size() < 0x400 + textRaw + dataRaw) pe.push_back(0);

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(pe.data()), pe.size());
    return out.good();
}

} // namespace ulang::link::efi_arm64
