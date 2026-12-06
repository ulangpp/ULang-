// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/pe/pe_arm64_writer.h"
#include "link/arm64_helpers.h"
#include <cstring>
#include <fstream>
#include <map>
#include <vector>

namespace ulang::link::pe_arm64 {

namespace {

using arm64::Arm64Asm;
using arm64::Arm64RuntimeTable;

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
inline void emitSectionName(std::vector<uint8_t>& buf, const char* name) {
    for (int i = 0; i < 8; ++i) {
        buf.push_back(*name ? static_cast<uint8_t>(*name++) : 0);
    }
}

struct IatFixup {
    size_t pos;
    std::string symbol;
};

// Emit ADRP X16, iatEntry; ADD X16, X16, #off; LDR X16, [X16]; BLR X16
void emitIatCall(Arm64Asm& a, std::vector<IatFixup>& fixups, const std::string& sym) {
    fixups.push_back({a.pos(), sym});
    a.adrpAdd(16, 0);
    a.ldr(16, 16, 0);
    a.blr(16);
}

} // namespace

bool linkPE_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath, bool noConsole) {
    constexpr uint32_t peSectAlign = 0x1000;
    constexpr uint32_t peFileAlign = 0x200;
    constexpr uint64_t imageBase = 0x140000000ULL;
    constexpr uint32_t textRVA = 0x1000;
    constexpr uint64_t textBase = imageBase + textRVA;

    // Build .rdata import tables + constants
    std::vector<std::string> imports = {
        "GetStdHandle", "WriteFile", "ExitProcess",
        "CreateFileA", "ReadFile", "CloseHandle",
        "GetFileSizeEx", "GetFileAttributesA", "SetFilePointerEx",
        "GetCommandLineA"
    };
    std::string dllName = "KERNEL32.dll";

    uint32_t iatSize = static_cast<uint32_t>(imports.size() + 1) * 8u;
    uint32_t idtOffset = iatSize;
    uint32_t idtSize = 40u;
    uint32_t iltOffset = idtOffset + idtSize;
    uint32_t iltSize = iatSize;
    uint32_t dllNameOffset = iltOffset + iltSize;
    uint32_t cur = dllNameOffset + static_cast<uint32_t>(dllName.size() + 1);
    std::vector<uint32_t> hintOffsets;
    for (const auto& sym : imports) {
        if (cur % 2 != 0) cur++;
        hintOffsets.push_back(cur);
        cur += 2 + static_cast<uint32_t>(sym.size() + 1);
    }
    uint32_t hdrArea = alignUp(cur, 16);

    // Constants in .rdata after hdrArea: "\r\n\0..." (8 bytes) + art.readOnlyData
    std::vector<uint8_t> rodata;
    rodata.push_back('\r');
    rodata.push_back('\n');
    for (int i = 0; i < 6; ++i) rodata.push_back(0);
    rodata.insert(rodata.end(), art.readOnlyData.begin(), art.readOnlyData.end());

    // Build .text
    std::vector<uint8_t> text;
    Arm64Asm a(text, textBase);
    Arm64RuntimeTable rt;
    std::vector<IatFixup> iatFixups;
    std::vector<size_t> stdoutFixups;
    std::vector<size_t> bssInitFixups;
    std::vector<size_t> newlineFixups;

    // 1. _start
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.movn(0, 10);                    // x0 = -11 (STD_OUTPUT_HANDLE)
    emitIatCall(a, iatFixups, "GetStdHandle");
    stdoutFixups.push_back(a.pos());
    a.adrpAdd(9, 0);
    a.str(0, 9, 0);                   // *hStdout = x0

    // Initialize heapSlot = bssBase, freeSlot = 0
    rt.heapSlotsFixups.push_back(a.pos());
    a.adrpAdd(9, 0);                  // x9 = &heapSlot
    bssInitFixups.push_back(a.pos());
    a.adrpAdd(10, 0);                 // x10 = bssBase
    a.str(10, 9, 0);
    a.str(Arm64Asm::XZR, 9, 1);

    a.movz(0, 0);
    size_t callMainPatch = a.blPlaceholder();
    emitIatCall(a, iatFixups, "ExitProcess");
    size_t trapLoop = a.pos();
    a.wfi();
    a.bTo(trapLoop);

    // 2. ulang_print(x0 = str handle)
    a.align16();
    rt.printOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -32);
    a.movFromSp(Arm64Asm::FP);
    arm64::emitNormalizeString(a, 0, 0, &rt.rodataStrBaseFixups);
    a.ldr(2, 0, 0);                   // x2 = len
    a.addImm(1, 0, 8);                // x1 = buf
    stdoutFixups.push_back(a.pos());
    a.adrpAdd(9, 0);
    a.ldr(0, 9, 0);                   // x0 = hStdout
    a.addImm(3, Arm64Asm::SP, 16);    // x3 = &bytesWritten
    a.movReg(4, Arm64Asm::XZR);       // x4 = lpOverlapped (NULL)
    emitIatCall(a, iatFixups, "WriteFile");
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 32);
    a.ret();

    // 3. ulang_println(x0 = str handle)
    a.align16();
    rt.printlnOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -32);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.printOff);
    stdoutFixups.push_back(a.pos());
    a.adrpAdd(9, 0);
    a.ldr(0, 9, 0);                   // x0 = hStdout
    newlineFixups.push_back(a.pos());
    a.adrpAdd(1, 0);                  // x1 = "\r\n"
    a.movz(2, 2);                     // x2 = 2
    a.addImm(3, Arm64Asm::SP, 16);
    a.movReg(4, Arm64Asm::XZR);
    emitIatCall(a, iatFixups, "WriteFile");
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 32);
    a.ret();

    arm64::emitHeapHelpers(a, 0, rt);
    arm64::emitStringHelpers(a, 0, rt);
    arm64::emitMathHelpers(a, rt);

    // 4. Windows ARM64 File I/O & CLI arguments
    // ulang_file_exists(x0 = path) -> x0 (0/1)
    a.align16();
    rt.fileExistsOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.strPtrOff);
    a.addImm(0, 0, 8);
    emitIatCall(a, iatFixups, "GetFileAttributesA");
    a.movImm64(9, 0xFFFFFFFFULL);
    a.andReg(0, 0, 9);
    a.cmpReg(0, 9);
    size_t feMissing = a.bCondPlaceholder(Arm64Asm::EQ);
    a.movz(0, 1);
    size_t feDone = a.bPlaceholder();
    a.patch19(feMissing, a.pos());
    a.movz(0, 0);
    a.patch26(feDone, a.pos());
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();

    // ulang_file_size(x0 = path) -> x0 (size or -1)
    a.align16();
    rt.fileSizeOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -48);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.blTo(rt.strPtrOff);
    a.addImm(0, 0, 8);
    a.movImm64(1, 0x80000000ULL);
    a.movz(2, 3);
    a.movz(3, 0);
    a.movz(4, 3);
    a.movz(5, 0x80);
    a.movz(6, 0);
    emitIatCall(a, iatFixups, "CreateFileA");
    a.movn(9, 0);
    a.cmpReg(0, 9);
    size_t fsFail = a.bCondPlaceholder(Arm64Asm::EQ);
    a.movReg(19, 0);
    a.addImm(1, Arm64Asm::SP, 32);
    emitIatCall(a, iatFixups, "GetFileSizeEx");
    a.ldr(20, Arm64Asm::SP, 4); // [sp + 32]
    a.movReg(0, 19);
    emitIatCall(a, iatFixups, "CloseHandle");
    a.movReg(0, 20);
    size_t fsDone = a.bPlaceholder();
    a.patch19(fsFail, a.pos());
    a.movn(0, 0);
    a.patch26(fsDone, a.pos());
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 48);
    a.ret();

    // ulang_read_file(x0 = path) -> x0 (ulang string)
    a.align16();
    rt.readFileOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -64);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.blTo(rt.strPtrOff);
    a.addImm(0, 0, 8);
    a.movImm64(1, 0x80000000ULL);
    a.movz(2, 3);
    a.movz(3, 0);
    a.movz(4, 3);
    a.movz(5, 0x80);
    a.movz(6, 0);
    emitIatCall(a, iatFixups, "CreateFileA");
    a.movn(9, 0);
    a.cmpReg(0, 9);
    size_t rfEmpty = a.bCondPlaceholder(Arm64Asm::EQ);
    a.movReg(19, 0);                // x19 = hFile
    a.addImm(1, Arm64Asm::SP, 48);  // [sp + 48] = fileSize
    emitIatCall(a, iatFixups, "GetFileSizeEx");
    a.ldr(20, Arm64Asm::SP, 6);     // x20 = size
    a.addImm(0, 20, 9);
    a.blTo(rt.allocOff);
    a.movReg(21, 0);                // x21 = strBuf
    a.str(20, 21, 0);
    a.movz(22, 0);                  // x22 = totalRead
    size_t rfLoop = a.pos();
    a.cmpReg(22, 20);
    size_t rfLoopDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.movReg(0, 19);
    a.addImm(1, 21, 8);
    a.addReg(1, 1, 22);
    a.subReg(2, 20, 22);
    a.addImm(3, Arm64Asm::SP, 48);
    a.str(Arm64Asm::XZR, Arm64Asm::SP, 6);
    a.movz(4, 0);
    emitIatCall(a, iatFixups, "ReadFile");
    size_t rfEof = a.cbzPlaceholder(0);
    a.ldr32(9, Arm64Asm::SP, 12);   // [sp + 48] as u32
    size_t rfEof2 = a.cbzPlaceholder(9);
    a.addReg(22, 22, 9);
    a.bTo(rfLoop);
    a.patch19(rfLoopDone, a.pos());
    a.patch19(rfEof, a.pos());
    a.patch19(rfEof2, a.pos());
    a.str(22, 21, 0);
    a.addImm(9, 21, 8);
    a.strbReg(Arm64Asm::XZR, 9, 22);
    a.movReg(0, 19);
    emitIatCall(a, iatFixups, "CloseHandle");
    a.movReg(0, 21);
    size_t rfDone = a.bPlaceholder();
    a.patch19(rfEmpty, a.pos());
    a.movz(0, 16);
    a.blTo(rt.allocOff);
    a.str(Arm64Asm::XZR, 0, 0);
    a.strb(Arm64Asm::XZR, 0, 8);
    a.patch26(rfDone, a.pos());
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 64);
    a.ret();

    auto emitArm64WinWriteOrAppend = [&](bool append) -> uint32_t {
        a.align16();
        uint32_t off = static_cast<uint32_t>(a.pos());
        a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -64);
        a.movFromSp(Arm64Asm::FP);
        a.stpOff(19, 20, Arm64Asm::SP, 16);
        a.stpOff(21, 22, Arm64Asm::SP, 32);
        a.movReg(19, 0);            // path handle
        a.movReg(0, 1);
        a.blTo(rt.strPtrOff);
        a.movReg(20, 0);            // x20 = content ptr
        a.movReg(0, 19);
        a.blTo(rt.strPtrOff);
        a.addImm(0, 0, 8);
        a.movImm64(1, 0x40000000ULL);
        a.movz(2, 0);
        a.movz(3, 0);
        a.movz(4, append ? 4 : 2);
        a.movz(5, 0x80);
        a.movz(6, 0);
        emitIatCall(a, iatFixups, "CreateFileA");
        a.movn(9, 0);
        a.cmpReg(0, 9);
        size_t failJ = a.bCondPlaceholder(Arm64Asm::EQ);
        a.movReg(19, 0);            // x19 = hFile
        if (append) {
            a.movz(1, 0);
            a.movz(2, 0);
            a.movz(3, 2);           // FILE_END
            emitIatCall(a, iatFixups, "SetFilePointerEx");
        }
        a.ldr(21, 20, 0);           // x21 = len
        a.movz(22, 0);              // x22 = written
        size_t wLoop = a.pos();
        a.cmpReg(22, 21);
        size_t wDone = a.bCondPlaceholder(Arm64Asm::HS);
        a.movReg(0, 19);
        a.addImm(1, 20, 8);
        a.addReg(1, 1, 22);
        a.subReg(2, 21, 22);
        a.addImm(3, Arm64Asm::SP, 48);
        a.str(Arm64Asm::XZR, Arm64Asm::SP, 6);
        a.movz(4, 0);
        emitIatCall(a, iatFixups, "WriteFile");
        size_t wErr = a.cbzPlaceholder(0);
        a.ldr32(9, Arm64Asm::SP, 12);
        a.addReg(22, 22, 9);
        a.bTo(wLoop);
        a.patch19(wDone, a.pos());
        a.movReg(0, 19);
        emitIatCall(a, iatFixups, "CloseHandle");
        a.movz(0, 1);
        size_t okJ = a.bPlaceholder();
        a.patch19(wErr, a.pos());
        a.movReg(0, 19);
        emitIatCall(a, iatFixups, "CloseHandle");
        a.patch19(failJ, a.pos());
        a.movz(0, 0);
        a.patch26(okJ, a.pos());
        a.ldpOff(21, 22, Arm64Asm::SP, 32);
        a.ldpOff(19, 20, Arm64Asm::SP, 16);
        a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 64);
        a.ret();
        return off;
    };
    rt.writeFileOff = emitArm64WinWriteOrAppend(false);
    rt.appendFileOff = emitArm64WinWriteOrAppend(true);

    // ulang_get_args() -> x0 (list[string])
    a.align16();
    rt.getArgsOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -80);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.stpOff(23, 24, Arm64Asm::SP, 48);
    a.str(25, Arm64Asm::SP, 8);
    emitIatCall(a, iatFixups, "GetCommandLineA");
    a.movReg(19, 0); // x19 = cmdLine
    a.movz(20, 0);   // x20 = count
    a.movReg(9, 19); // cursor
    size_t p1Loop = a.pos();
    a.ldrb(10, 9, 0);
    size_t p1Done = a.cbzPlaceholder(10);
    a.cmpImm(10, ' ');
    size_t p1Sp = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(10, '\t');
    size_t p1Tab = a.bCondPlaceholder(Arm64Asm::EQ);
    a.addImm(20, 20, 1);
    a.cmpImm(10, '"');
    size_t p1NotQ = a.bCondPlaceholder(Arm64Asm::NE);
    a.addImm(9, 9, 1);
    size_t p1QL = a.pos();
    a.ldrb(10, 9, 0);
    size_t p1QE = a.cbzPlaceholder(10);
    a.cmpImm(10, '"');
    size_t p1QC = a.bCondPlaceholder(Arm64Asm::EQ);
    a.addImm(9, 9, 1);
    a.bTo(p1QL);
    a.patch19(p1QC, a.pos());
    a.addImm(9, 9, 1);
    a.bTo(p1Loop);
    a.patch19(p1QE, a.pos());
    size_t p1DoneB = a.bPlaceholder();
    a.patch19(p1NotQ, a.pos());
    size_t p1WL = a.pos();
    a.ldrb(10, 9, 0);
    size_t p1WE = a.cbzPlaceholder(10);
    a.cmpImm(10, ' ');
    size_t p1WS = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(10, '\t');
    size_t p1WT = a.bCondPlaceholder(Arm64Asm::EQ);
    a.addImm(9, 9, 1);
    a.bTo(p1WL);
    a.patch19(p1Sp, a.pos());
    a.patch19(p1Tab, a.pos());
    a.addImm(9, 9, 1);
    a.bTo(p1Loop);
    a.patch19(p1WE, a.pos());
    a.patch19(p1WS, a.pos());
    a.patch19(p1WT, a.pos());
    a.bTo(p1Loop);
    a.patch19(p1Done, a.pos());
    a.patch26(p1DoneB, a.pos());

    a.movReg(21, 20);
    a.cmpImm(21, 4);
    size_t capOk = a.bCondPlaceholder(Arm64Asm::GE);
    a.movz(21, 4);
    a.patch19(capOk, a.pos());
    a.lslImm(0, 21, 3);
    a.blTo(rt.allocOff);
    a.movReg(22, 0); // x22 = data array
    a.movz(23, 0);   // x23 = idx
    a.movReg(24, 19); // x24 = cursor

    size_t p2Loop = a.pos();
    a.cmpReg(23, 20);
    size_t p2Done = a.bCondPlaceholder(Arm64Asm::HS);
    size_t p2Skip = a.pos();
    a.ldrb(10, 24, 0);
    a.cmpImm(10, ' ');
    size_t p2Sp = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(10, '\t');
    size_t p2Tab = a.bCondPlaceholder(Arm64Asm::EQ);
    size_t p2Tok = a.bPlaceholder();
    a.patch19(p2Sp, a.pos());
    a.patch19(p2Tab, a.pos());
    a.addImm(24, 24, 1);
    a.bTo(p2Skip);
    a.patch26(p2Tok, a.pos());

    a.cmpImm(10, '"');
    size_t p2NotQ = a.bCondPlaceholder(Arm64Asm::NE);
    a.addImm(24, 24, 1);
    a.movReg(25, 24); // start
    size_t p2QL = a.pos();
    a.ldrb(10, 24, 0);
    size_t p2QE = a.cbzPlaceholder(10);
    a.cmpImm(10, '"');
    size_t p2QE2 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.addImm(24, 24, 1);
    a.bTo(p2QL);
    a.patch19(p2QE, a.pos());
    a.patch19(p2QE2, a.pos());
    a.subReg(19, 24, 25); // x19 = tokLen
    a.cmpImm(10, '"');
    size_t p2QNoAdv = a.bCondPlaceholder(Arm64Asm::NE);
    a.addImm(24, 24, 1);
    a.patch19(p2QNoAdv, a.pos());
    size_t p2AllocTok = a.bPlaceholder();

    a.patch19(p2NotQ, a.pos());
    a.movReg(25, 24);
    size_t p2WL = a.pos();
    a.ldrb(10, 24, 0);
    size_t p2WE = a.cbzPlaceholder(10);
    a.cmpImm(10, ' ');
    size_t p2WS = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(10, '\t');
    size_t p2WT = a.bCondPlaceholder(Arm64Asm::EQ);
    a.addImm(24, 24, 1);
    a.bTo(p2WL);
    a.patch19(p2WE, a.pos());
    a.patch19(p2WS, a.pos());
    a.patch19(p2WT, a.pos());
    a.subReg(19, 24, 25);

    a.patch26(p2AllocTok, a.pos());
    a.addImm(0, 19, 9);
    a.blTo(rt.allocOff);
    a.str(19, 0, 0);
    a.addImm(9, 0, 8);
    a.movz(10, 0);
    size_t cpTok = a.pos();
    a.cmpReg(10, 19);
    size_t cpTokDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.ldrbReg(11, 25, 10);
    a.strbReg(11, 9, 10);
    a.addImm(10, 10, 1);
    a.bTo(cpTok);
    a.patch19(cpTokDone, a.pos());
    a.strbReg(Arm64Asm::XZR, 9, 10);
    a.lslImm(9, 23, 3);
    a.addReg(9, 22, 9);
    a.str(0, 9, 0);
    a.addImm(23, 23, 1);
    a.bTo(p2Loop);
    a.patch19(p2Done, a.pos());

    a.movz(0, 24);
    a.blTo(rt.allocOff);
    a.str(22, 0, 0);
    a.str(20, 0, 1);
    a.str(21, 0, 2);
    a.ldr(25, Arm64Asm::SP, 8);
    a.ldpOff(23, 24, Arm64Asm::SP, 48);
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 80);
    a.ret();

    // Finalize section RVAs from exact text/rdata sizes
    uint32_t expectedUserStart = alignUp(static_cast<uint32_t>(text.size()), 16);
    uint32_t expectedTextEnd = expectedUserStart + static_cast<uint32_t>(art.code.size());
    uint32_t textRawLen = alignUp(expectedTextEnd, peFileAlign);
    uint32_t textVirtLen = alignUp(expectedTextEnd, peSectAlign);

    uint32_t rdataRVA = textRVA + textVirtLen;
    uint32_t constRVA = rdataRVA + hdrArea;
    uint32_t rdataSectionBytes = hdrArea + static_cast<uint32_t>(rodata.size());
    uint32_t rdataRawLen = alignUp(rdataSectionBytes, peFileAlign);
    uint32_t rdataVirtLen = alignUp(rdataSectionBytes, peSectAlign);

    // .data layout: [art.globals (N*8)] [heapSlot (8)] [freeSlot (8)] [hStdout (8)]
    uint32_t dataRVA = rdataRVA + rdataVirtLen;
    uint32_t heapSlotRVA = dataRVA + static_cast<uint32_t>(art.globals.size() * 8u);
    uint32_t hStdoutRVA = heapSlotRVA + 16u;
    uint32_t dataSize = static_cast<uint32_t>(art.globals.size() * 8u) + 24u;
    uint32_t dataRawLen = alignUp(dataSize, peFileAlign);
    uint32_t dataVirtLen = alignUp(dataSize, peSectAlign);

    uint32_t bssRVA = dataRVA + dataVirtLen;
    uint32_t bssVirtLen = 0x1000000; // 16 MB heap

    std::map<std::string, uint32_t> iatMap;
    for (size_t i = 0; i < imports.size(); ++i) {
        iatMap[imports[i]] = rdataRVA + static_cast<uint32_t>(i * 8u);
    }

    for (const auto& f : iatFixups) {
        Arm64Asm::patchAdrpAddAt(text, f.pos, textBase + f.pos, imageBase + iatMap[f.symbol]);
    }
    for (size_t off : stdoutFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, imageBase + hStdoutRVA);
    }
    for (size_t off : bssInitFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, imageBase + bssRVA);
    }
    for (size_t off : newlineFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, imageBase + constRVA);
    }
    arm64::patchRuntimeAdrpFixups(text, textBase, imageBase + constRVA + 8, imageBase + heapSlotRVA, rt);

    uint32_t userCodeStart = 0;
    if (!arm64::appendAndPatchUserCode(text, textBase, imageBase + dataRVA, art, rt, userCodeStart)) {
        return false;
    }
    a.patch26(callMainPatch, userCodeStart + art.entryOffset);

    // Build .rdata section bytes
    std::vector<uint8_t> rdataSection(rdataSectionBytes, 0);
    for (size_t i = 0; i < imports.size(); ++i) {
        uint64_t v = rdataRVA + hintOffsets[i];
        std::memcpy(&rdataSection[i * 8], &v, 8);
        std::memcpy(&rdataSection[iltOffset + i * 8], &v, 8);
    }
    uint32_t idtILT = rdataRVA + iltOffset;
    uint32_t idtName = rdataRVA + dllNameOffset;
    uint32_t idtIAT = rdataRVA;
    std::memcpy(&rdataSection[idtOffset + 0], &idtILT, 4);
    std::memcpy(&rdataSection[idtOffset + 12], &idtName, 4);
    std::memcpy(&rdataSection[idtOffset + 16], &idtIAT, 4);
    std::memcpy(&rdataSection[dllNameOffset], dllName.c_str(), dllName.size() + 1);
    for (size_t i = 0; i < imports.size(); ++i) {
        std::memcpy(&rdataSection[hintOffsets[i] + 2], imports[i].c_str(), imports[i].size() + 1);
    }
    std::memcpy(&rdataSection[hdrArea], rodata.data(), rodata.size());

    // Assemble PE32+ image
    std::vector<uint8_t> pe;
    pe.insert(pe.end(), {'M', 'Z'});
    pe.resize(0x3C, 0);
    put32(pe, 0x40);
    pe.insert(pe.end(), {'P', 'E', 0, 0});

    // COFF Header (20 bytes)
    put16(pe, 0xAA64); // IMAGE_FILE_MACHINE_ARM64
    put16(pe, 4);      // .text, .rdata, .data, .bss
    put32(pe, 0);
    put32(pe, 0);
    put32(pe, 0);
    put16(pe, 0xF0);   // SizeOfOptionalHeader
    put16(pe, 0x0023); // RELOCS_STRIPPED | EXECUTABLE_IMAGE | LARGE_ADDRESS_AWARE

    // Optional Header (PE32+, 240 bytes)
    put16(pe, 0x020B);
    put16(pe, 0x0100);
    put32(pe, textRawLen);
    put32(pe, rdataRawLen + dataRawLen);
    put32(pe, bssVirtLen);
    put32(pe, textRVA);
    put32(pe, textRVA);
    put64(pe, imageBase);
    put32(pe, peSectAlign);
    put32(pe, peFileAlign);
    put16(pe, 10); put16(pe, 0); // OS Version 10.0 (Windows 10+ ARM64)
    put16(pe, 0);  put16(pe, 0);
    put16(pe, 10); put16(pe, 0); // Subsystem Version 10.0
    put32(pe, 0);
    put32(pe, bssRVA + bssVirtLen);
    put32(pe, 0x400);            // SizeOfHeaders
    put32(pe, 0);
    put16(pe, noConsole ? 2 : 3);
    put16(pe, 0x0120);           // NX_COMPAT | TERMINAL_SERVER_AWARE (fixed base)
    put64(pe, 0x100000);
    put64(pe, 0x10000);
    put64(pe, 0x100000);
    put64(pe, 0x10000);
    put32(pe, 0);
    put32(pe, 16);

    for (int i = 0; i < 16; ++i) {
        if (i == 1) {
            put32(pe, rdataRVA + idtOffset);
            put32(pe, idtSize);
        } else if (i == 12) {
            put32(pe, rdataRVA);
            put32(pe, iatSize);
        } else {
            put32(pe, 0);
            put32(pe, 0);
        }
    }

    uint32_t textRawOff = 0x400;
    uint32_t rdataRawOff = textRawOff + textRawLen;
    uint32_t dataRawOff = rdataRawOff + rdataRawLen;

    auto emitSecHdr = [&](const char* name, uint32_t vsize, uint32_t rva,
                          uint32_t rsize, uint32_t roff, uint32_t chars) {
        emitSectionName(pe, name);
        put32(pe, vsize);
        put32(pe, rva);
        put32(pe, rsize);
        put32(pe, roff);
        put32(pe, 0); put32(pe, 0); put16(pe, 0); put16(pe, 0);
        put32(pe, chars);
    };

    emitSecHdr(".text",  textVirtLen,  textRVA,  textRawLen,  textRawOff,  0x60000020);
    emitSecHdr(".rdata", rdataVirtLen, rdataRVA, rdataRawLen, rdataRawOff, 0x40000040);
    emitSecHdr(".data",  dataVirtLen,  dataRVA,  dataRawLen,  dataRawOff,  0xC0000040);
    emitSecHdr(".bss",   bssVirtLen,   bssRVA,   0,           0,           0xC0000080);

    while (pe.size() < textRawOff) pe.push_back(0);
    pe.insert(pe.end(), text.begin(), text.end());
    while (pe.size() < rdataRawOff) pe.push_back(0);
    pe.insert(pe.end(), rdataSection.begin(), rdataSection.end());
    while (pe.size() < dataRawOff) pe.push_back(0);
    for (const auto& g : art.globals) put64(pe, g.initValue);
    put64(pe, 0); // heapSlot (initialized in _start)
    put64(pe, 0); // freeSlot
    put64(pe, 0); // hStdout
    while (pe.size() < dataRawOff + dataRawLen) pe.push_back(0);

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(pe.data()), pe.size());
    return true;
}

} // namespace ulang::link::pe_arm64
