// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/elf/elf64_arm64_writer.h"
#include "link/arm64_helpers.h"
#include "codegen/arm64/codegen.h"
#include <fstream>
#include <vector>
#include <cstring>
#include <cstdint>

namespace ulang::link::elf_arm64 {

namespace {

using arm64::Arm64Asm;
using arm64::Arm64RuntimeTable;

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
inline uint32_t alignUp(uint32_t v, uint32_t a) { return (v + a - 1) / a * a; }
inline uint64_t alignUp64(uint64_t v, uint64_t a) { return (v + a - 1) / a * a; }

void emitLinuxPrintHelpers(Arm64Asm& a, Arm64RuntimeTable& rt,
                           std::vector<size_t>& newlineFixups) {
    // ulang_print(x0 = string handle)
    a.align16();
    rt.printOff = static_cast<uint32_t>(a.pos());
    arm64::emitNormalizeString(a, 0, 0, &rt.rodataStrBaseFixups);
    a.ldr(1, 0, 0);          // x1 = len
    a.addImm(2, 0, 8);        // x2 = data ptr
    // Linux write(fd=1, buf=x2, count=x1)
    a.movReg(9, 1);           // x9 = len
    a.movReg(1, 2);           // x1 = buf
    a.movReg(2, 9);           // x2 = len
    a.movz(0, 1);             // x0 = stdout (1)
    a.movz(8, 64);            // x8 = __NR_write
    a.svc(0);
    a.ret();

    // ulang_println(x0 = string handle)
    a.align16();
    rt.printlnOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.printOff);
    newlineFixups.push_back(a.pos());
    a.adrpAdd(1, 0);          // x1 = rodataBase (points to "\n")
    a.movz(0, 1);             // fd = 1
    a.movz(2, 1);             // len = 1
    a.movz(8, 64);            // __NR_write
    a.svc(0);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();
}

void emitUartPrintHelpers(Arm64Asm& a, Arm64RuntimeTable& rt) {
    // QEMU virt PL011 UART0 at 0x09000000 (DR = +0x00, FR = +0x18 bit 5 TXFF)
    constexpr uint64_t kUartBase = 0x09000000ULL;

    a.align16();
    rt.printOff = static_cast<uint32_t>(a.pos());
    arm64::emitNormalizeString(a, 0, 0, &rt.rodataStrBaseFixups);
    a.ldr(9, 0, 0);           // x9 = len
    a.addImm(10, 0, 8);       // x10 = ptr
    a.movImm64(11, kUartBase);
    size_t loop = a.pos();
    size_t cbzDone = a.cbzPlaceholder(9);
    size_t waitTx = a.pos();
    a.ldr32(12, 11, 6);       // ldr w12, [x11, #0x18] (UARTFR)
    a.movz(13, 0x20);         // TXFF bit 5
    a.andReg(12, 12, 13);
    size_t cbnzWait = a.cbnzPlaceholder(12);
    a.patch19(cbnzWait, waitTx);
    a.ldrb(12, 10, 0);
    a.strb(12, 11, 0);        // UARTDR
    a.addImm(10, 10, 1);
    a.subImm(9, 9, 1);
    a.bTo(loop);
    a.patch19(cbzDone, a.pos());
    a.ret();

    a.align16();
    rt.printlnOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.printOff);
    a.movImm64(11, kUartBase);
    size_t waitNl = a.pos();
    a.ldr32(12, 11, 6);
    a.movz(13, 0x20);
    a.andReg(12, 12, 13);
    size_t cbnzNl = a.cbnzPlaceholder(12);
    a.patch19(cbnzNl, waitNl);
    a.movz(12, '\n');
    a.strb(12, 11, 0);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();
}

} // namespace

bool linkELF64_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath) {
    constexpr uint64_t elfBaseAddr = 0x0;
    constexpr uint64_t textBase = elfBaseAddr + 0x1000;

    std::vector<uint8_t> rodata;
    rodata.push_back('\n');
    for (int i = 0; i < 7; ++i) rodata.push_back(0); // 8-byte align rodata payload for strict ARM64 alignment
    rodata.insert(rodata.end(), art.readOnlyData.begin(), art.readOnlyData.end());

    std::vector<uint8_t> text;
    Arm64Asm a(text, textBase);
    Arm64RuntimeTable rt;
    std::vector<size_t> newlineFixups;

    // _start: capture argc/argv from initial stack, allocate 64MB heap via mmap (syscall 222)
    a.ldr(10, Arm64Asm::SP, 0);         // x10 = argc
    a.addImm(11, Arm64Asm::SP, 8);      // x11 = argv
    size_t startArgsFixup = a.pos();
    a.adrpAdd(12, 0);                   // x12 = &heapSlot ([0]=heap, [8]=free, [16]=argc, [24]=argv)
    a.str(10, 12, 2);                   // *argcSlot = argc
    a.str(11, 12, 3);                   // *argvSlot = argv

    a.movz(0, 0);                       // addr = 0
    a.movImm64(1, 0x4000000ULL);        // 64 MB
    a.movz(2, 3);                       // PROT_READ | PROT_WRITE
    a.movz(3, 0x22);                    // MAP_PRIVATE | MAP_ANONYMOUS
    a.movn(4, 0);                       // fd = -1
    a.movz(5, 0);                       // offset = 0
    a.movz(8, 222);                     // __NR_mmap
    a.svc(0);
    size_t startHeapFixup = a.pos();
    a.adrpAdd(9, 0);                    // x9 = &heapSlot
    a.str(0, 9, 0);                     // *heapSlot = mmap base
    a.str(Arm64Asm::XZR, 9, 1);         // *freeSlot = 0
    a.movz(0, 0);
    size_t callMainPatch = a.blPlaceholder();
    a.movz(8, 93);                      // __NR_exit
    a.svc(0);

    emitLinuxPrintHelpers(a, rt, newlineFixups);
    arm64::emitHeapHelpers(a, 0, rt);
    arm64::emitStringHelpers(a, 0, rt);
    arm64::emitMathHelpers(a, rt);

    // Linux AArch64 File I/O & CLI arguments
    // ulang_file_exists(x0 = path) -> x0 (0/1)
    a.align16();
    rt.fileExistsOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.strPtrOff);
    a.addImm(1, 0, 8);                  // pathname
    a.movn(0, 99);                      // AT_FDCWD (-100)
    a.movz(2, 0);                       // O_RDONLY
    a.movz(3, 0);
    a.movz(8, 56);                      // __NR_openat
    a.svc(0);
    a.cmpImm(0, 0);
    size_t feFail = a.bCondPlaceholder(Arm64Asm::LT);
    a.movz(8, 57);                      // __NR_close
    a.svc(0);
    a.movz(0, 1);
    size_t feDone = a.bPlaceholder();
    a.patch19(feFail, a.pos());
    a.movz(0, 0);
    a.patch26(feDone, a.pos());
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();

    // ulang_file_size(x0 = path) -> x0 (size or -1)
    a.align16();
    rt.fileSizeOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -32);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.blTo(rt.strPtrOff);
    a.addImm(1, 0, 8);
    a.movn(0, 99);
    a.movz(2, 0);
    a.movz(3, 0);
    a.movz(8, 56);                      // openat
    a.svc(0);
    a.cmpImm(0, 0);
    size_t fsFail = a.bCondPlaceholder(Arm64Asm::LT);
    a.movReg(19, 0);                    // fd
    a.movz(1, 0);
    a.movz(2, 2);                       // SEEK_END
    a.movz(8, 62);                      // __NR_lseek
    a.svc(0);
    a.movReg(20, 0);                    // size
    a.movReg(0, 19);
    a.movz(8, 57);                      // close
    a.svc(0);
    a.movReg(0, 20);
    size_t fsDone = a.bPlaceholder();
    a.patch19(fsFail, a.pos());
    a.movn(0, 0);
    a.patch26(fsDone, a.pos());
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 32);
    a.ret();

    // ulang_read_file(x0 = path) -> x0 (ulang string)
    a.align16();
    rt.readFileOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -48);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.blTo(rt.strPtrOff);
    a.addImm(1, 0, 8);
    a.movn(0, 99);
    a.movz(2, 0);
    a.movz(3, 0);
    a.movz(8, 56);                      // openat
    a.svc(0);
    a.cmpImm(0, 0);
    size_t rfFail = a.bCondPlaceholder(Arm64Asm::LT);
    a.movReg(19, 0);                    // fd
    a.movz(1, 0);
    a.movz(2, 2);                       // SEEK_END
    a.movz(8, 62);                      // lseek
    a.svc(0);
    a.movReg(20, 0);                    // size
    a.movReg(0, 19);
    a.movz(1, 0);
    a.movz(2, 0);                       // SEEK_SET
    a.movz(8, 62);
    a.svc(0);
    a.addImm(0, 20, 9);
    a.blTo(rt.allocOff);
    a.movReg(21, 0);                    // strBuf
    a.str(20, 21, 0);
    a.movz(22, 0);                      // totalRead
    size_t rfLoop = a.pos();
    a.cmpReg(22, 20);
    size_t rfLoopDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.movReg(0, 19);
    a.addImm(1, 21, 8);
    a.addReg(1, 1, 22);
    a.subReg(2, 20, 22);
    a.movz(8, 63);                      // __NR_read
    a.svc(0);
    a.cmpImm(0, 0);
    size_t rfEof = a.bCondPlaceholder(Arm64Asm::LE);
    a.addReg(22, 22, 0);
    a.bTo(rfLoop);
    a.patch19(rfLoopDone, a.pos());
    a.patch19(rfEof, a.pos());
    a.str(22, 21, 0);
    a.addImm(9, 21, 8);
    a.strbReg(Arm64Asm::XZR, 9, 22);
    a.movReg(0, 19);
    a.movz(8, 57);                      // close
    a.svc(0);
    a.movReg(0, 21);
    size_t rfDone = a.bPlaceholder();
    a.patch19(rfFail, a.pos());
    a.movz(0, 16);
    a.blTo(rt.allocOff);
    a.str(Arm64Asm::XZR, 0, 0);
    a.strb(Arm64Asm::XZR, 0, 8);
    a.patch26(rfDone, a.pos());
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 48);
    a.ret();

    auto emitArm64LinuxWriteOrAppend = [&](bool append) -> uint32_t {
        a.align16();
        uint32_t off = static_cast<uint32_t>(a.pos());
        a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -48);
        a.movFromSp(Arm64Asm::FP);
        a.stpOff(19, 20, Arm64Asm::SP, 16);
        a.stpOff(21, 22, Arm64Asm::SP, 32);
        a.movReg(19, 0);
        a.movReg(0, 1);
        a.blTo(rt.strPtrOff);
        a.movReg(20, 0);                // content ptr
        a.movReg(0, 19);
        a.blTo(rt.strPtrOff);
        a.addImm(1, 0, 8);              // pathname
        a.movn(0, 99);                  // AT_FDCWD
        a.movz(2, append ? 0x441u : 0x241u);
        a.movz(3, 0x1A4u);              // 0644
        a.movz(8, 56);                  // openat
        a.svc(0);
        a.cmpImm(0, 0);
        size_t wFail = a.bCondPlaceholder(Arm64Asm::LT);
        a.movReg(19, 0);                // fd
        a.ldr(21, 20, 0);               // len
        a.movz(22, 0);                  // written
        size_t wLoop = a.pos();
        a.cmpReg(22, 21);
        size_t wDone = a.bCondPlaceholder(Arm64Asm::HS);
        a.movReg(0, 19);
        a.addImm(1, 20, 8);
        a.addReg(1, 1, 22);
        a.subReg(2, 21, 22);
        a.movz(8, 64);                  // __NR_write
        a.svc(0);
        a.cmpImm(0, 0);
        size_t wErr = a.bCondPlaceholder(Arm64Asm::LE);
        a.addReg(22, 22, 0);
        a.bTo(wLoop);
        a.patch19(wDone, a.pos());
        a.movReg(0, 19);
        a.movz(8, 57);
        a.svc(0);
        a.movz(0, 1);
        size_t wOk = a.bPlaceholder();
        a.patch19(wErr, a.pos());
        a.movReg(0, 19);
        a.movz(8, 57);
        a.svc(0);
        a.patch19(wFail, a.pos());
        a.movz(0, 0);
        a.patch26(wOk, a.pos());
        a.ldpOff(21, 22, Arm64Asm::SP, 32);
        a.ldpOff(19, 20, Arm64Asm::SP, 16);
        a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 48);
        a.ret();
        return off;
    };
    rt.writeFileOff = emitArm64LinuxWriteOrAppend(false);
    rt.appendFileOff = emitArm64LinuxWriteOrAppend(true);

    // ulang_get_args() -> x0 (list[string])
    a.align16();
    rt.getArgsOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -80);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.stpOff(23, 24, Arm64Asm::SP, 48);
    a.str(25, Arm64Asm::SP, 8);
    size_t argsSlotsFixup = a.pos();
    a.adrpAdd(9, 0);
    a.ldr(19, 9, 2);                    // x19 = argc
    a.ldr(20, 9, 3);                    // x20 = argv
    a.movReg(21, 19);
    a.cmpImm(21, 4);
    size_t capOk = a.bCondPlaceholder(Arm64Asm::GE);
    a.movz(21, 4);
    a.patch19(capOk, a.pos());
    a.lslImm(0, 21, 3);
    a.blTo(rt.allocOff);
    a.movReg(22, 0);                    // data array
    a.movz(23, 0);                      // i = 0
    size_t argLoop = a.pos();
    a.cmpReg(23, 19);
    size_t argDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.lslImm(9, 23, 3);
    a.addReg(9, 20, 9);
    a.ldr(24, 9, 0);                    // x24 = argv[i]
    a.movz(25, 0);                      // x25 = len
    size_t slLoop = a.pos();
    a.ldrbReg(10, 24, 25);
    size_t slDone = a.cbzPlaceholder(10);
    a.addImm(25, 25, 1);
    a.bTo(slLoop);
    a.patch19(slDone, a.pos());
    a.addImm(0, 25, 9);
    a.blTo(rt.allocOff);
    a.str(25, 0, 0);
    a.addImm(9, 0, 8);
    a.movz(10, 0);
    size_t cpLoop = a.pos();
    a.cmpReg(10, 25);
    size_t cpDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.ldrbReg(11, 24, 10);
    a.strbReg(11, 9, 10);
    a.addImm(10, 10, 1);
    a.bTo(cpLoop);
    a.patch19(cpDone, a.pos());
    a.strbReg(Arm64Asm::XZR, 9, 10);
    a.lslImm(9, 23, 3);
    a.addReg(9, 22, 9);
    a.str(0, 9, 0);
    a.addImm(23, 23, 1);
    a.bTo(argLoop);
    a.patch19(argDone, a.pos());
    a.movz(0, 24);
    a.blTo(rt.allocOff);
    a.str(22, 0, 0);
    a.str(19, 0, 1);
    a.str(21, 0, 2);
    a.ldr(25, Arm64Asm::SP, 8);
    a.ldpOff(23, 24, Arm64Asm::SP, 48);
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 80);
    a.ret();

    // Compute exact page-aligned offsets now that helper size is known
    uint32_t expectedUserStart = alignUp(static_cast<uint32_t>(text.size()), 16);
    uint32_t expectedTextEnd = expectedUserStart + static_cast<uint32_t>(art.code.size());
    const uint32_t rodataFileOff = alignUp(0x1000u + expectedTextEnd, 0x1000u);
    const uint64_t rodataBase = elfBaseAddr + rodataFileOff;
    const uint32_t dataFileOff = alignUp(rodataFileOff + static_cast<uint32_t>(rodata.size()), 0x1000u);
    const uint64_t dataBase = elfBaseAddr + dataFileOff;
    const uint64_t heapSlotVa = dataBase + art.globals.size() * 8ULL;
    const uint64_t dataSize = (art.globals.size() + 4ULL) * 8ULL;

    // Patch runtime ADRP+ADD fixups
    Arm64Asm::patchAdrpAddAt(text, startArgsFixup, textBase + startArgsFixup, heapSlotVa);
    Arm64Asm::patchAdrpAddAt(text, startHeapFixup, textBase + startHeapFixup, heapSlotVa);
    Arm64Asm::patchAdrpAddAt(text, argsSlotsFixup, textBase + argsSlotsFixup, heapSlotVa);
    for (size_t off : newlineFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, rodataBase);
    }
    arm64::patchRuntimeAdrpFixups(text, textBase, rodataBase + 8, heapSlotVa, rt);

    uint32_t userCodeStart = 0;
    if (!arm64::appendAndPatchUserCode(text, textBase, dataBase, art, rt, userCodeStart)) {
        return false;
    }
    a.patch26(callMainPatch, userCodeStart + art.entryOffset);

    uint64_t textFileSize = text.size();
    uint64_t rodataFileSize = rodata.size();

    // Dynamic tables for Android/Termux Bionic + Linux compatibility
    std::vector<uint8_t> dynstr{0};
    std::vector<uint8_t> dynsym(24, 0);
    std::vector<uint8_t> hashSec;
    put32(hashSec, 1);
    put32(hashSec, 1);
    put32(hashSec, 0);
    put32(hashSec, 0);

    std::vector<uint8_t> shstrtab;
    shstrtab.push_back(0);
    auto addShStr = [&](const char* s) -> uint32_t {
        uint32_t off = static_cast<uint32_t>(shstrtab.size());
        for (const char* p = s; *p; ++p) shstrtab.push_back(static_cast<uint8_t>(*p));
        shstrtab.push_back(0);
        return off;
    };
    uint32_t shstr_shstrtab = addShStr(".shstrtab");
    uint32_t shstr_text = addShStr(".text");
    uint32_t shstr_rodata = addShStr(".rodata");
    uint32_t shstr_data = addShStr(".data");
    uint32_t shstr_dynamic = addShStr(".dynamic");
    uint32_t shstr_dynstr = addShStr(".dynstr");
    uint32_t shstr_dynsym = addShStr(".dynsym");
    uint32_t shstr_hash = addShStr(".hash");

    uint64_t loadRwBase = dataBase;
    uint64_t loadRwFileOff = dataFileOff;
    uint64_t curFileOff = alignUp64(loadRwFileOff + dataSize, 8);
    uint64_t dynFileOff = curFileOff;
    uint64_t dynBase = loadRwBase + (dynFileOff - loadRwFileOff);
    uint64_t dynSize = 6 * 16;
    curFileOff = alignUp64(dynFileOff + dynSize, 8);
    uint64_t dynstrFileOff = curFileOff;
    uint64_t dynstrBase = loadRwBase + (dynstrFileOff - loadRwFileOff);
    uint64_t dynstrSize = dynstr.size();
    curFileOff = alignUp64(dynstrFileOff + dynstrSize, 8);
    uint64_t dynsymFileOff = curFileOff;
    uint64_t dynsymBase = loadRwBase + (dynsymFileOff - loadRwFileOff);
    uint64_t dynsymSize = dynsym.size();
    curFileOff = alignUp64(dynsymFileOff + dynsymSize, 8);
    uint64_t hashFileOff = curFileOff;
    uint64_t hashBase = loadRwBase + (hashFileOff - loadRwFileOff);
    uint64_t hashSize = hashSec.size();
    uint64_t loadRwSize = (hashFileOff - loadRwFileOff) + hashSize;

    std::vector<uint8_t> dynamicSec;
    put64(dynamicSec, 4);  put64(dynamicSec, hashBase);
    put64(dynamicSec, 5);  put64(dynamicSec, dynstrBase);
    put64(dynamicSec, 10); put64(dynamicSec, dynstrSize);
    put64(dynamicSec, 6);  put64(dynamicSec, dynsymBase);
    put64(dynamicSec, 11); put64(dynamicSec, 24);
    put64(dynamicSec, 0);  put64(dynamicSec, 0);

    uint16_t phnum = 5;
    uint16_t sh_dynstr_idx = 6;
    uint16_t sh_dynsym_idx = 7;
    uint16_t shnum = 9;
    uint16_t shstrndx = 1;

    uint64_t shstrtabFileOff = alignUp64(loadRwFileOff + loadRwSize, 8);
    uint64_t shstrtabSize = shstrtab.size();
    uint64_t shoff = alignUp64(shstrtabFileOff + shstrtabSize, 8);

    std::vector<uint8_t> elf;
    elf.insert(elf.end(), {0x7F, 'E', 'L', 'F', 2, 1, 1, 0});
    elf.resize(16, 0);
    put16(elf, 3);          // ET_DYN
    put16(elf, 183);        // EM_AARCH64
    put32(elf, 1);
    put64(elf, textBase);
    put64(elf, 64);
    put64(elf, shoff);
    put32(elf, 0);
    put16(elf, 64);
    put16(elf, 56);
    put16(elf, phnum);
    put16(elf, 64);
    put16(elf, shnum);
    put16(elf, shstrndx);

    uint64_t phdrTableSize = phnum * 56;
    put32(elf, 6); put32(elf, 4); // PT_PHDR
    put64(elf, 64); put64(elf, elfBaseAddr + 64); put64(elf, elfBaseAddr + 64);
    put64(elf, phdrTableSize); put64(elf, phdrTableSize); put64(elf, 8);

    put32(elf, 1); put32(elf, 5); // PT_LOAD text (covers headers + .text)
    put64(elf, 0); put64(elf, elfBaseAddr); put64(elf, elfBaseAddr);
    put64(elf, 0x1000 + textFileSize); put64(elf, 0x1000 + textFileSize); put64(elf, 0x1000);

    put32(elf, 1); put32(elf, 4); // PT_LOAD rodata
    put64(elf, rodataFileOff); put64(elf, rodataBase); put64(elf, rodataBase);
    put64(elf, rodataFileSize); put64(elf, rodataFileSize); put64(elf, 0x1000);

    put32(elf, 1); put32(elf, 6); // PT_LOAD rw
    put64(elf, loadRwFileOff); put64(elf, loadRwBase); put64(elf, loadRwBase);
    put64(elf, loadRwSize); put64(elf, loadRwSize); put64(elf, 0x1000);

    put32(elf, 2); put32(elf, 6); // PT_DYNAMIC
    put64(elf, dynFileOff); put64(elf, dynBase); put64(elf, dynBase);
    put64(elf, dynSize); put64(elf, dynSize); put64(elf, 8);

    while (elf.size() < 0x1000) elf.push_back(0);
    elf.insert(elf.end(), text.begin(), text.end());

    while (elf.size() < rodataFileOff) elf.push_back(0);
    elf.insert(elf.end(), rodata.begin(), rodata.end());

    while (elf.size() < loadRwFileOff) elf.push_back(0);
    for (const auto& g : art.globals) put64(elf, g.initValue);
    put64(elf, 0);
    put64(elf, 0);
    put64(elf, 0);
    put64(elf, 0);

    while (elf.size() < dynFileOff) elf.push_back(0);
    elf.insert(elf.end(), dynamicSec.begin(), dynamicSec.end());
    while (elf.size() < dynstrFileOff) elf.push_back(0);
    elf.insert(elf.end(), dynstr.begin(), dynstr.end());
    while (elf.size() < dynsymFileOff) elf.push_back(0);
    elf.insert(elf.end(), dynsym.begin(), dynsym.end());
    while (elf.size() < hashFileOff) elf.push_back(0);
    elf.insert(elf.end(), hashSec.begin(), hashSec.end());

    while (elf.size() < shstrtabFileOff) elf.push_back(0);
    elf.insert(elf.end(), shstrtab.begin(), shstrtab.end());
    while (elf.size() < shoff) elf.push_back(0);

    auto emitSh = [&](uint32_t name, uint32_t type, uint64_t flags, uint64_t addr,
                      uint64_t off, uint64_t size, uint32_t link, uint32_t info,
                      uint64_t align, uint64_t entsize) {
        put32(elf, name); put32(elf, type); put64(elf, flags); put64(elf, addr);
        put64(elf, off); put64(elf, size); put32(elf, link); put32(elf, info);
        put64(elf, align); put64(elf, entsize);
    };

    emitSh(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    emitSh(shstr_shstrtab, 3, 0, 0, shstrtabFileOff, shstrtabSize, 0, 0, 1, 0);
    emitSh(shstr_text, 1, 6, textBase, 0x1000, textFileSize, 0, 0, 16, 0);
    emitSh(shstr_rodata, 1, 2, rodataBase, rodataFileOff, rodataFileSize, 0, 0, 8, 0);
    emitSh(shstr_data, 1, 3, dataBase, dataFileOff, dataSize, 0, 0, 8, 0);
    emitSh(shstr_dynamic, 6, 3, dynBase, dynFileOff, dynSize, sh_dynstr_idx, 0, 8, 16);
    emitSh(shstr_dynstr, 3, 2, dynstrBase, dynstrFileOff, dynstrSize, 0, 0, 1, 0);
    emitSh(shstr_dynsym, 11, 2, dynsymBase, dynsymFileOff, dynsymSize, sh_dynstr_idx, 1, 8, 24);
    emitSh(shstr_hash, 5, 2, hashBase, hashFileOff, hashSize, sh_dynsym_idx, 0, 4, 4);

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), elf.size());
    return true;
}

bool linkFreestandingELF_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath) {
    // QEMU `virt` loads ELF64 kernels into RAM starting at 0x40000000.
    constexpr uint64_t loadBase = 0x40100000ULL;
    constexpr uint64_t textBase = loadBase + 0x1000ULL;
    constexpr uint64_t stackTop = 0x40800000ULL;

    std::vector<uint8_t> rodata;
    rodata.push_back('\n');
    for (int i = 0; i < 7; ++i) rodata.push_back(0); // 8-byte align rodata payload for strict ARM64 alignment
    rodata.insert(rodata.end(), art.readOnlyData.begin(), art.readOnlyData.end());

    std::vector<uint8_t> text;
    Arm64Asm a(text, textBase);
    Arm64RuntimeTable rt;

    // _start (EL1): set SP, enable FP/SIMD in CPACR_EL1, init heap, call kernel_main/entry
    a.movImm64(9, stackTop);
    a.movToSp(9);
    // MRS X0, CPACR_EL1; ORR X0, X0, #(3<<20); MSR CPACR_EL1, X0; ISB
    a.e32(0xD5381040u);
    a.movImm64(1, 3ULL << 20);
    a.orrReg(0, 0, 1);
    a.e32(0xD5181040u);
    a.e32(0xD5033FDFu);

    size_t heapInitFixup = a.pos();
    a.adrpAdd(9, 0);             // x9 = &heapSlot
    size_t heapBaseFixup = a.pos();
    a.adrpAdd(10, 0);            // x10 = initial heap base (page after .data)
    a.str(10, 9, 0);             // *heapSlot = heapBase
    a.str(Arm64Asm::XZR, 9, 1);  // *freeSlot = 0

    size_t callKernelPatch = a.blPlaceholder();
    size_t haltLoop = a.pos();
    a.wfi();
    a.bTo(haltLoop);

    emitUartPrintHelpers(a, rt);
    arm64::emitHeapHelpers(a, 0, rt);
    arm64::emitStringHelpers(a, 0, rt);
    arm64::emitMathHelpers(a, rt);
    arm64::emitFreestandingIoStubs(a, rt);

    uint32_t expectedUserStart = alignUp(static_cast<uint32_t>(text.size()), 16);
    uint32_t expectedTextEnd = expectedUserStart + static_cast<uint32_t>(art.code.size());
    const uint32_t rodataFileOff = alignUp(0x1000u + expectedTextEnd, 0x1000u);
    const uint64_t rodataBase = loadBase + rodataFileOff;
    const uint32_t dataFileOff = alignUp(rodataFileOff + static_cast<uint32_t>(rodata.size()), 0x1000u);
    const uint64_t dataBase = loadBase + dataFileOff;
    const uint64_t heapSlotVa = dataBase + art.globals.size() * 8ULL;
    const uint64_t dataSize = (art.globals.size() + 2ULL) * 8ULL;
    const uint64_t heapStartVa = alignUp64(dataBase + dataSize, 0x1000ULL);

    Arm64Asm::patchAdrpAddAt(text, heapInitFixup, textBase + heapInitFixup, heapSlotVa);
    Arm64Asm::patchAdrpAddAt(text, heapBaseFixup, textBase + heapBaseFixup, heapStartVa);
    arm64::patchRuntimeAdrpFixups(text, textBase, rodataBase + 8, heapSlotVa, rt);

    uint32_t userCodeStart = 0;
    if (!arm64::appendAndPatchUserCode(text, textBase, dataBase, art, rt, userCodeStart)) {
        return false;
    }

    uint32_t entryOff = art.entryOffset;
    auto itKernel = art.functionRVAs.find("kernel_main");
    if (itKernel != art.functionRVAs.end()) {
        entryOff = itKernel->second;
    }
    a.patch26(callKernelPatch, userCodeStart + entryOff);

    uint64_t textFileSize = text.size();
    uint64_t rodataFileSize = rodata.size();

    std::vector<uint8_t> elf;
    elf.insert(elf.end(), {0x7F, 'E', 'L', 'F', 2, 1, 1, 0});
    elf.resize(16, 0);
    put16(elf, 2);          // ET_EXEC
    put16(elf, 183);        // EM_AARCH64
    put32(elf, 1);
    put64(elf, textBase);
    put64(elf, 64);
    put64(elf, 0);
    put32(elf, 0);
    put16(elf, 64);
    put16(elf, 56);
    put16(elf, 3);          // .text, .rodata, .data
    put16(elf, 64);
    put16(elf, 0);
    put16(elf, 0);

    // .text (RX)
    put32(elf, 1); put32(elf, 5);
    put64(elf, 0x1000); put64(elf, textBase); put64(elf, textBase);
    put64(elf, textFileSize); put64(elf, textFileSize); put64(elf, 0x1000);

    // .rodata (R)
    put32(elf, 1); put32(elf, 4);
    put64(elf, rodataFileOff); put64(elf, rodataBase); put64(elf, rodataBase);
    put64(elf, rodataFileSize); put64(elf, rodataFileSize); put64(elf, 0x1000);

    // .data (RW)
    put32(elf, 1); put32(elf, 6);
    put64(elf, dataFileOff); put64(elf, dataBase); put64(elf, dataBase);
    put64(elf, dataSize); put64(elf, dataSize + 0x100000ULL); put64(elf, 0x1000);

    while (elf.size() < 0x1000) elf.push_back(0);
    elf.insert(elf.end(), text.begin(), text.end());
    while (elf.size() < rodataFileOff) elf.push_back(0);
    elf.insert(elf.end(), rodata.begin(), rodata.end());
    while (elf.size() < dataFileOff) elf.push_back(0);
    for (const auto& g : art.globals) put64(elf, g.initValue);
    put64(elf, 0);
    put64(elf, 0);

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), elf.size());
    return true;
}

bool linkRawBinary_ARM64(const codegen::arm64::CompiledArtifact& art, const std::string& outputPath) {
    std::vector<uint8_t> bin;
    if (art.entryOffset > 0) {
        int32_t rel = static_cast<int32_t>(art.entryOffset + 4) / 4;
        uint32_t br = 0x14000000u | (static_cast<uint32_t>(rel) & 0x03FFFFFFu);
        put32(bin, br);
    }
    bin.insert(bin.end(), art.code.begin(), art.code.end());

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bin.data()), bin.size());
    return true;
}

} // namespace ulang::link::elf_arm64
