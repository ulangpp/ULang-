// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "link/elf/elf_writer.h"
#include "link/async_helpers.h"
#include "link/heap_helpers.h"
#include "link/x64_helpers.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <unordered_map>
#include <vector>
#include <cstring>

namespace ulang::link::elf {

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

// Emits ulang_str_eq (RDI = s1, RSI = s2) -> RAX = 0/1 in machine bytes.
std::vector<uint8_t> emitStrEqHelper(uint64_t rodataBase) {
    std::vector<uint8_t> b;
    b.insert(b.end(), {0x48, 0x89, 0xF8});                     // mov rax, rdi
    b.insert(b.end(), {0x49, 0xC7, 0xC0, 0, 0, 0x10, 0});      // mov r8, 0x100000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                     // cmp rax, r8
    b.push_back(0x73);                                         // jae .Ls1_heap
    size_t j1 = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0xB8}); put64(b, rodataBase + 2); // movabs rax, literal base
    b.insert(b.end(), {0x48, 0x01, 0xF8});                     // add rax, rdi
    size_t s1Heap = b.size();
    b[j1] = static_cast<uint8_t>(s1Heap - (j1 + 1));
    b.insert(b.end(), {0x49, 0x89, 0xC2});                     // mov r10, rax

    b.insert(b.end(), {0x48, 0x89, 0xF0});                     // mov rax, rsi
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                     // cmp rax, r8
    b.push_back(0x73);                                         // jae .Ls2_heap
    size_t j2 = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0xB8}); put64(b, rodataBase + 2); // movabs rax, literal base
    b.insert(b.end(), {0x48, 0x01, 0xF0});                     // add rax, rsi
    size_t s2Heap = b.size();
    b[j2] = static_cast<uint8_t>(s2Heap - (j2 + 1));
    b.insert(b.end(), {0x49, 0x89, 0xC3});                     // mov r11, rax

    b.insert(b.end(), {0x49, 0x8B, 0x0A});                     // mov rcx, [r10]
    b.insert(b.end(), {0x49, 0x3B, 0x0B});                     // cmp rcx, [r11]
    b.push_back(0x75);                                         // jne .Lneq
    size_t jNe = b.size(); b.push_back(0);
    b.insert(b.end(), {0x49, 0x8D, 0x72, 0x08});               // lea rsi, [r10 + 8]
    b.insert(b.end(), {0x49, 0x8D, 0x7B, 0x08});               // lea rdi, [r11 + 8]
    b.insert(b.end(), {0x31, 0xC0});                           // xor eax, eax
    b.insert(b.end(), {0xF3, 0xA6});                           // repe cmpsb
    b.insert(b.end(), {0x0F, 0x94, 0xC0});                     // sete al
    b.insert(b.end(), {0x0F, 0xB6, 0xC0});                     // movzx eax, al
    b.push_back(0xEB);                                         // jmp .Ldone
    size_t jDone = b.size(); b.push_back(0);
    size_t neq = b.size();
    b[jNe] = static_cast<uint8_t>(neq - (jNe + 1));
    b.insert(b.end(), {0x31, 0xC0});                           // xor eax, eax
    size_t done = b.size();
    b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    b.push_back(0xC3);                                         // ret
    return b;
}

// Emits ulang_str_ptr (RDI = literal offset or heap pointer) -> RAX = real pointer.
std::vector<uint8_t> emitStrPtrHelper(uint64_t rodataBase) {
    std::vector<uint8_t> b;
    b.insert(b.end(), {0x48, 0x89, 0xF8});                // mov rax, rdi
    b.insert(b.end(), {0x49, 0xC7, 0xC0, 0, 0, 0x10, 0}); // mov r8, 0x100000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                // cmp rax, r8
    b.push_back(0x73);                                    // jae done
    size_t jDone = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0xB8}); put64(b, rodataBase + 2); // movabs rax, literal base
    b.insert(b.end(), {0x48, 0x01, 0xF8});                // add rax, rdi
    size_t done = b.size();
    b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    b.push_back(0xC3);                                    // ret
    return b;
}

// Emits a freestanding print/println helper.  RDI is a string handle: either a
// literal offset (< 0x10000000) or a heap pointer.  The string layout is
// { u64 length; bytes... }.  Output goes to the VGA text buffer and COM1 so it
// is visible both on screen and in QEMU's serial log.  R10/R11 hold the string
// pointer and the VGA cursor slot; a separate slot at payloadVa+8 keeps the
// cursor across calls.  strBase is patched to rodataVa+2 after layout.
std::vector<uint8_t> emitRawPrintHelper(uint64_t strBase, uint64_t cursorVa, bool newline) {
    std::vector<uint8_t> b;
    auto e = [&](std::initializer_list<uint8_t> xs) {
        b.insert(b.end(), xs.begin(), xs.end());
    };
    auto mark = [&]() { return static_cast<int>(b.size()); };
    auto patch8 = [&](int at, int target) {
        int32_t rel = target - (at + 1);
        b[at] = static_cast<uint8_t>(static_cast<int8_t>(rel));
    };

    e({0x48, 0x89, 0xF8});                                // mov rax, rdi
    e({0x49, 0xC7, 0xC0, 0, 0, 0x10, 0});                 // mov r8, 0x100000
    e({0x4C, 0x39, 0xC0});                                // cmp rax, r8
    e({0x73, 0}); int jHeap = mark() - 1;                  // jae .Lheap
    e({0x49, 0xBA}); for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(strBase >> (i * 8)));
    e({0x4C, 0x01, 0xD0});                                // add rax, r10
    int heap = mark(); b[jHeap] = static_cast<uint8_t>(heap - (jHeap + 1));

    e({0x49, 0x89, 0xC2});                                // mov r10, rax (string ptr)
    e({0x49, 0x8B, 0x0A});                                // mov rcx, [r10] (len)
    e({0x49, 0x8D, 0x42, 0x08});                          // lea rax, [r10+8] (data ptr)
    e({0x48, 0x85, 0xC9});                                // test rcx, rcx
    e({0x74, 0}); int jDone = mark() - 1;                  // jz .Ldone
    int loopStart = mark();

    e({0x44, 0x0F, 0xB6, 0x08});                          // movzx r9d, byte [rax]
    e({0x48, 0xFF, 0xC0});                                // inc rax
    // --- VGA text buffer (r10 reused as the cell address) ---
    e({0x49, 0xBB}); for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(cursorVa >> (i * 8)));
    e({0x4F, 0x8B, 0x03});                                // mov r8, [r11] (cursor)
    e({0x49, 0x81, 0xF8, 0xD0, 0x07, 0x00, 0x00});        // cmp r8, 2000
    e({0x73, 0}); int jNoVga = mark() - 1;                // jae .Lno_vga
    e({0x49, 0xBA, 0x00, 0x80, 0x0B, 0, 0, 0, 0, 0});     // movabs r10, 0xB8000
    e({0x49, 0xD1, 0xE0});                                // shl r8, 1
    e({0x4D, 0x01, 0xC2});                                // add r10, r8
    e({0x45, 0x88, 0x0A});                                // mov [r10], r9b
    e({0x41, 0xC6, 0x42, 0x01, 0x0F});                    // mov byte [r10+1], 0x0F
    e({0x49, 0xFF, 0x03});                                // inc qword [r11]
    int noVga = mark(); b[jNoVga] = static_cast<uint8_t>(noVga - (jNoVga + 1));

    // --- COM1 serial port (DX is now free; AL keeps only the low byte) ---
    e({0x66, 0xBA, 0xF8, 0x03});                          // mov dx, 0x3F8
    e({0x50});                                            // push rax (save data ptr)
    e({0x44, 0x88, 0xC8});                                // mov al, r9b
    e({0xEE});                                            // out dx, al
    e({0x58});                                            // pop rax
    e({0x48, 0xFF, 0xC9});                                // dec rcx
    e({0x75, 0}); int jLoop = mark() - 1;                  // jnz .Lloop
    patch8(jLoop, loopStart);
    int done = mark(); b[jDone] = static_cast<uint8_t>(done - (jDone + 1));

    if (newline) {
        e({0x66, 0xBA, 0xF8, 0x03});                      // mov dx, 0x3F8
        e({0xB8, 0x0A, 0, 0, 0});                         // mov eax, 10
        e({0xEE});                                        // out dx, al
        e({0x49, 0xBB}); for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(cursorVa >> (i * 8)));
        e({0x4F, 0x8B, 0x03});                            // mov rax, [r11]
        e({0x31, 0xD2});                                  // xor edx, edx
        e({0xB9, 0x50, 0x00, 0x00, 0x00});                // mov ecx, 80
        e({0x48, 0xF7, 0xF1});                            // div rcx
        e({0x48, 0x29, 0xD0});                            // sub rax, rdx
        e({0x48, 0x83, 0xC0, 0x50});                      // add rax, 80
        e({0x48, 0x3D, 0xD0, 0x07, 0x00, 0x00});          // cmp rax, 2000
        e({0x72, 0}); int jWrap = mark() - 1;             // jb .Lok
        e({0x31, 0xC0});                                  // xor eax, eax
        int ok = mark(); b[jWrap] = static_cast<uint8_t>(ok - (jWrap + 1));
        e({0x4F, 0x89, 0x03});                            // mov [r11], rax
    }
    e({0xC3});                                            // ret
    return b;
}

// Emits ulang_str_to_int (RDI = string) -> RAX = parsed integer.
std::vector<uint8_t> emitStrToIntHelper(uint64_t rodataBase) {
    std::vector<uint8_t> b;
    b.insert(b.end(), {0x48, 0x89, 0xF8});                 // mov rax, rdi
    b.insert(b.end(), {0x49, 0xC7, 0xC0, 0, 0, 0x10, 0});  // mov r8, 0x100000
    b.insert(b.end(), {0x4C, 0x39, 0xC0});                 // cmp rax, r8
    b.push_back(0x73);                                     // jae .Lheap
    size_t jHeap = b.size(); b.push_back(0);
    b.insert(b.end(), {0x48, 0xB8}); put64(b, rodataBase + 2); // movabs rax, literal base
    b.insert(b.end(), {0x48, 0x01, 0xF8});                 // add rax, rdi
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
    b[jLoop] = static_cast<uint8_t>(static_cast<int32_t>(digits) - static_cast<int32_t>(jLoop + 1));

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
    b.push_back(0xC3);                                     // ret
    return b;
}

uint32_t elfSysVHash(const std::string& name) {
    uint32_t h = 0;
    for (unsigned char c : name) {
        h = (h << 4) + c;
        uint32_t g = h & 0xF0000000u;
        if (g != 0) h ^= (g >> 24);
        h &= ~g;
    }
    return h;
}

bool linkELFStatic(const codegen::x64::CompiledArtifact& art, const std::string& outputPath) {
    constexpr uint64_t elfBaseAddr = 0x400000;

    std::vector<uint8_t> rodata;
    rodata.push_back('\n');
    rodata.push_back(0);
    rodata.insert(rodata.end(), art.readOnlyData.begin(), art.readOnlyData.end());

    const uint32_t rodataFileOff = alignUp(0x1000u + 0x2000u + static_cast<uint32_t>(art.code.size()), 0x1000u);
    const uint32_t dataFileOff = alignUp(static_cast<uint32_t>(rodataFileOff + (rodata.empty() ? 1u : rodata.size())), 0x1000u);

    uint64_t textBase = elfBaseAddr + 0x1000;
    uint64_t rodataBase = elfBaseAddr + rodataFileOff;

    std::vector<uint8_t> text;

    const uint64_t dataBase = elfBaseAddr + dataFileOff;
    // Ten hidden slots at the end: heap_cur, free_head, heap_end, heap_lock, argc, argv, 4 async sched slots.
    const uint64_t heapSlotVa = dataBase + art.globals.size() * 8;
    const uint64_t freeSlotVa = heapSlotVa + 8;
    const uint64_t heapEndSlotVa = freeSlotVa + 8;
    const uint64_t heapLockSlotVa = heapEndSlotVa + 8;
    const uint64_t argcSlotVa = heapLockSlotVa + 8;
    const uint64_t argvSlotVa = argcSlotVa + 8;
    const uint64_t schedSlotBaseVa = argvSlotVa + 8;
    const uint64_t dataSize = (art.globals.size() + 10) * 8;
    (void)heapLockSlotVa;

    // 1. _start: capture argc/argv, allocate 64MB heap via sys_brk
    text.insert(text.end(), {0x48, 0x8B, 0x34, 0x24});                   // mov rsi, [rsp] (argc)
    text.insert(text.end(), {0x48, 0x8D, 0x54, 0x24, 0x08});             // lea rdx, [rsp+8] (argv)
    text.insert(text.end(), {0x48, 0xB8}); put64(text, argcSlotVa);      // movabs rax, argcSlotVa
    text.insert(text.end(), {0x48, 0x89, 0x30});                         // mov [rax], rsi
    text.insert(text.end(), {0x48, 0xB8}); put64(text, argvSlotVa);      // movabs rax, argvSlotVa
    text.insert(text.end(), {0x48, 0x89, 0x10});                         // mov [rax], rdx
    // sys_brk(0) -> mov r15, rax
    text.insert(text.end(), {0x48, 0x31, 0xFF, 0xB8, 12, 0, 0, 0, 0x0F, 0x05, 0x49, 0x89, 0xC7});
    // sys_brk(current + 64MB)
    text.insert(text.end(), {0x48, 0x89, 0xC7, 0x48, 0x81, 0xC7, 0, 0, 0, 4, 0xB8, 12, 0, 0, 0, 0x0F, 0x05});
    // xor r14, r14
    text.insert(text.end(), {0x4D, 0x31, 0xF6});
    // heap_cur = r15 (old brk), heap_end = rax (new brk)
    text.insert(text.end(), {0x48, 0xB9}); put64(text, heapSlotVa); // movabs rcx, heapSlotVa
    text.insert(text.end(), {0x4C, 0x89, 0x39}); // mov [rcx], r15
    text.insert(text.end(), {0x48, 0xB9}); put64(text, heapEndSlotVa); // movabs rcx, heapEndSlotVa
    text.insert(text.end(), {0x48, 0x89, 0x01}); // mov [rcx], rax
    // call main
    text.push_back(0xE8);
    size_t callMainPatch = text.size();
    put32(text, 0);
    // sys_exit(eax)
    text.insert(text.end(), {0x48, 0x89, 0xC7, 0xB8, 60, 0, 0, 0, 0x0F, 0x05});

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 2. ulang_print(str_ptr in RDI)
    uint32_t printOff = static_cast<uint32_t>(text.size());
    text.insert(text.end(), {0x48, 0x89, 0xF8}); // mov rax, rdi
    text.insert(text.end(), {0x49, 0xC7, 0xC0, 0, 0, 0x10, 0}); // mov r8, 0x100000
    text.insert(text.end(), {0x4C, 0x39, 0xC0}); // cmp rax, r8
    text.insert(text.end(), {0x73, 0x0D});       // jae .Lheap (+13 bytes)
    text.insert(text.end(), {0x48, 0xB8});       // movabs rax, imm64
    put64(text, rodataBase + 2);
    text.insert(text.end(), {0x48, 0x01, 0xF8}); // add rax, rdi
    // .Lheap:
    text.insert(text.end(), {0x48, 0x8B, 0x10}); // mov rdx, [rax] (len)
    text.insert(text.end(), {0x48, 0x83, 0xC0, 0x08}); // add rax, 8
    text.insert(text.end(), {0x48, 0x89, 0xC6}); // mov rsi, rax
    text.insert(text.end(), {0xBF, 1, 0, 0, 0}); // mov edi, 1 (stdout)
    text.insert(text.end(), {0xB8, 1, 0, 0, 0}); // mov eax, 1 (sys_write)
    text.insert(text.end(), {0x0F, 0x05, 0xC3}); // syscall; ret

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 3. ulang_println(str_ptr in RDI)
    uint32_t printlnOff = static_cast<uint32_t>(text.size());
    text.insert(text.end(), {0x57});             // push rdi
    text.push_back(0xE8);                        // call ulang_print
    int32_t relP = static_cast<int32_t>(printOff) - static_cast<int32_t>(text.size() + 4);
    put32(text, static_cast<uint32_t>(relP));
    text.insert(text.end(), {0x5F});             // pop rdi
    // write newline
    text.insert(text.end(), {0x48, 0xBE});       // movabs rsi, rodataBase
    put64(text, rodataBase);
    text.insert(text.end(), {0xBA, 1, 0, 0, 0}); // mov edx, 1
    text.insert(text.end(), {0xBF, 1, 0, 0, 0}); // mov edi, 1
    text.insert(text.end(), {0xB8, 1, 0, 0, 0}); // mov eax, 1
    text.insert(text.end(), {0x0F, 0x05, 0xC3}); // syscall; ret

    while (text.size() % 16 != 0) text.push_back(0x90);

    x64::X64Asm a(text, static_cast<uint32_t>(textBase));

    // 4. ulang_alloc(size in RDI) -> RAX (thread-safe, bounds-checked, OS-growable)
    a.align16();
    uint32_t allocOff = static_cast<uint32_t>(a.pos());
    a.movImm64(x64::X64Asm::R8, heapSlotVa);
    size_t staticHeapGrowPatch = 0;
    emitHostedHeapAlloc(a, false, staticHeapGrowPatch);

    // 4b. ulang_free(ptr in RDI)
    a.align16();
    uint32_t freeOff = static_cast<uint32_t>(a.pos());
    a.movImm64(x64::X64Asm::R8, heapSlotVa);
    emitHostedHeapFree(a);

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 6. ulang_str_eq(s1 in RDI, s2 in RSI) -> RAX
    uint32_t strEqOff = static_cast<uint32_t>(text.size());
    auto strEqBytes = emitStrEqHelper(rodataBase);
    text.insert(text.end(), strEqBytes.begin(), strEqBytes.end());

    // 7. ulang_str_ptr(s in RDI) -> RAX
    uint32_t strPtrOff = static_cast<uint32_t>(text.size());
    auto strPtrBytes = emitStrPtrHelper(rodataBase);
    text.insert(text.end(), strPtrBytes.begin(), strPtrBytes.end());

    // 8. ulang_str_to_int(s in RDI) -> RAX
    uint32_t strToIntOff = static_cast<uint32_t>(text.size());
    auto strToIntBytes = emitStrToIntHelper(rodataBase);
    text.insert(text.end(), strToIntBytes.begin(), strToIntBytes.end());

    // 5. ulang_concat_str(s1 in RDI, s2 in RSI) -> RAX (calls allocOff)
    a.align16();
    uint32_t concatOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.push(x64::X64Asm::R15);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::R13, x64::X64Asm::RBX, 0);
    a.movLoad(x64::X64Asm::R14, x64::X64Asm::R12, 0);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDI, x64::X64Asm::R14);
    a.addRI(x64::X64Asm::RDI, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R15, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::R15, 0, x64::X64Asm::RAX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t scc1 = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R13);
    size_t scc1Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RBX, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(scc1);
    a.patchRel32(scc1Done, a.pos());
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t scc2 = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R14);
    size_t scc2Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R12, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(scc2);
    a.patchRel32(scc2Done, a.pos());
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.movStoreByteImm(x64::X64Asm::RDX, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R15);
    a.pop(x64::X64Asm::R15);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // 9. ulang_int_to_str(n in RDI) -> RAX (calls allocOff)
    a.align16();
    uint32_t intToStrOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.subRI(x64::X64Asm::RSP, 40);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RSP, 32);
    a.movStoreByteImm(x64::X64Asm::RSI, 0, 0);
    a.xorRR(x64::X64Asm::R13, x64::X64Asm::R13); // isNeg = 0
    a.xorRR(x64::X64Asm::R12, x64::X64Asm::R12); // len = 0
    a.cmpRI(x64::X64Asm::RDI, 0);
    size_t sitsNonNeg = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R13, 1);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.subRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RAX);
    a.patchRel32(sitsNonNeg, a.pos());
    a.testRR(x64::X64Asm::RDI, x64::X64Asm::RDI);
    size_t sitsNonZero = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.subRI(x64::X64Asm::RSI, 1);
    a.movStoreByteImm(x64::X64Asm::RSI, 0, 0x30);
    a.addRI(x64::X64Asm::R12, 1);
    size_t sitsSign = a.jmpPlaceholder();
    a.patchRel32(sitsNonZero, a.pos());
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.movImm32(x64::X64Asm::RBX, 10);
    size_t sitsLoop = a.pos();
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.divR(x64::X64Asm::RBX);
    a.addRI(x64::X64Asm::RDX, 48);
    a.subRI(x64::X64Asm::RSI, 1);
    a.movStoreByte(x64::X64Asm::RSI, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::R12, 1);
    a.testRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t sitsNext = a.jccPlaceholder(x64::X64Asm::CC_NE);
    size_t sitsSignCheck = a.jmpPlaceholder();
    a.patchRel32(sitsNext, sitsLoop);
    a.patchRel32(sitsSign, a.pos());
    a.patchRel32(sitsSignCheck, a.pos());
    a.testRR(x64::X64Asm::R13, x64::X64Asm::R13);
    size_t sitsDoneDigits = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.subRI(x64::X64Asm::RSI, 1);
    a.movStoreByteImm(x64::X64Asm::RSI, 0, 0x2D);
    a.addRI(x64::X64Asm::R12, 1);
    a.patchRel32(sitsDoneDigits, a.pos());
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RSI);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::R12);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t sitsCp = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    size_t sitsCpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RBX);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::R8, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RDX, 0, x64::X64Asm::R8);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(sitsCp);
    a.patchRel32(sitsCpDone, a.pos());
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R12);
    a.movStoreByteImm(x64::X64Asm::RDX, 0, 0);
    a.addRI(x64::X64Asm::RSP, 40);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // ulang_float_to_str(xmm0 = value) -> RAX
    uint32_t floatToStrOff = x64::emitFloatToStrHelper(a, allocOff, x64::X64Asm::RDI);

    // ulang_str_to_float(rdi = string) -> rax (double bits)
    uint32_t strToFloatOff = x64::emitStrToFloatHelper(a, strPtrOff);

    // 11. Linux File I/O & CLI arguments (SysV x86-64 syscalls)
    // ulang_file_exists(rdi = path) -> rax (0/1)
    a.align16();
    uint32_t fileExistsOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI); // O_RDONLY
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2);             // sys_open
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t feFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RAX);
    a.movImm32(x64::X64Asm::RAX, 3);             // sys_close
    a.syscall();
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(feFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    // ulang_file_size(rdi = path) -> rax (size or -1)
    a.align16();
    uint32_t fileSizeOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2); // sys_open
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t fsFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RDX, 2); // SEEK_END
    a.movImm32(x64::X64Asm::RAX, 8); // sys_lseek
    a.syscall();
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RAX, 3); // sys_close
    a.syscall();
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R12);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();
    a.patchRel32(fsFail, a.pos());
    a.movImm64(x64::X64Asm::RAX, static_cast<uint64_t>(-1));
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // ulang_read_file(rdi = path) -> rax (string)
    a.align16();
    uint32_t readFileOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2); // sys_open
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t rfFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RDX, 2); // SEEK_END
    a.movImm32(x64::X64Asm::RAX, 8); // sys_lseek
    a.syscall();
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX); // SEEK_SET
    a.movImm32(x64::X64Asm::RAX, 8);
    a.syscall();
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R12);
    a.xorRR(x64::X64Asm::R14, x64::X64Asm::R14);
    size_t rfLoop = a.pos();
    a.cmpRR(x64::X64Asm::R14, x64::X64Asm::R12);
    size_t rfDoneRd = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::R14);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::R12);
    a.subRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX); // sys_read = 0
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t rfEof = a.jccPlaceholder(x64::X64Asm::CC_LE);
    a.addRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.jmpTo(rfLoop);
    a.patchRel32(rfDoneRd, a.pos());
    a.patchRel32(rfEof, a.pos());
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R14);
    a.leaMem(x64::X64Asm::RAX, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.movStoreByteImm(x64::X64Asm::RAX, 0, 0);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RAX, 3);
    a.syscall();
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    size_t rfOut = a.jmpPlaceholder();
    a.patchRel32(rfFail, a.pos());
    a.movImm32(x64::X64Asm::RDI, 16);
    a.callTo(allocOff);
    a.movStoreImm64ToMem(x64::X64Asm::RAX, 0, 0);
    a.movStoreByteImm(x64::X64Asm::RAX, 8, 0);
    a.patchRel32(rfOut, a.pos());
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    auto emitLinuxWriteOrAppend = [&](bool append) -> uint32_t {
        a.align16();
        uint32_t off = static_cast<uint32_t>(a.pos());
        a.push(x64::X64Asm::RBX);
        a.push(x64::X64Asm::R12);
        a.push(x64::X64Asm::R13);
        a.push(x64::X64Asm::R14);
        a.push(x64::X64Asm::R15);
        a.movRR(x64::X64Asm::R12, x64::X64Asm::RDI);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSI);
        a.callTo(strPtrOff);
        a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
        a.callTo(strPtrOff);
        a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
        a.movImm32(x64::X64Asm::RSI, append ? 0x441u : 0x241u);
        a.movImm32(x64::X64Asm::RDX, 0x1A4u); // 0644
        a.movImm32(x64::X64Asm::RAX, 2);      // sys_open
        a.syscall();
        a.cmpRI(x64::X64Asm::RAX, 0);
        size_t wFail = a.jccPlaceholder(x64::X64Asm::CC_L);
        a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
        a.movLoad(x64::X64Asm::R14, x64::X64Asm::R13, 0);
        a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15);
        size_t wLoop = a.pos();
        a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R14);
        size_t wDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
        a.addRR(x64::X64Asm::RSI, x64::X64Asm::R15);
        a.movRR(x64::X64Asm::RDX, x64::X64Asm::R14);
        a.subRR(x64::X64Asm::RDX, x64::X64Asm::R15);
        a.movImm32(x64::X64Asm::RAX, 1); // sys_write
        a.syscall();
        a.cmpRI(x64::X64Asm::RAX, 0);
        size_t wErr = a.jccPlaceholder(x64::X64Asm::CC_LE);
        a.addRR(x64::X64Asm::R15, x64::X64Asm::RAX);
        a.jmpTo(wLoop);
        a.patchRel32(wDone, a.pos());
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.movImm32(x64::X64Asm::RAX, 3);
        a.syscall();
        a.movImm32(x64::X64Asm::RAX, 1);
        size_t wOut = a.jmpPlaceholder();
        a.patchRel32(wErr, a.pos());
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.movImm32(x64::X64Asm::RAX, 3);
        a.syscall();
        a.patchRel32(wFail, a.pos());
        a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
        a.patchRel32(wOut, a.pos());
        a.pop(x64::X64Asm::R15);
        a.pop(x64::X64Asm::R14);
        a.pop(x64::X64Asm::R13);
        a.pop(x64::X64Asm::R12);
        a.pop(x64::X64Asm::RBX);
        a.ret();
        return off;
    };
    uint32_t writeFileOff = emitLinuxWriteOrAppend(false);
    uint32_t appendFileOff = emitLinuxWriteOrAppend(true);

    // ulang_get_args() -> rax (list[string])
    a.align16();
    uint32_t getArgsOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.push(x64::X64Asm::R15);
    a.movImm64(x64::X64Asm::RAX, argcSlotVa);
    a.movLoad(x64::X64Asm::R12, x64::X64Asm::RAX, 0); // argc
    a.movImm64(x64::X64Asm::RAX, argvSlotVa);
    a.movLoad(x64::X64Asm::RBX, x64::X64Asm::RAX, 0); // argv
    a.movRR(x64::X64Asm::R13, x64::X64Asm::R12);
    a.cmpRI(x64::X64Asm::R13, 4);
    size_t capOk = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R13, 4);
    a.patchRel32(capOk, a.pos());
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R13);
    a.shlRI(x64::X64Asm::RDI, 3);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R14, x64::X64Asm::RAX); // data array
    a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15); // i
    size_t argLoop = a.pos();
    a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R12);
    size_t argDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R15);
    a.shlRI(x64::X64Asm::RAX, 3);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    a.movLoad(x64::X64Asm::RDI, x64::X64Asm::RAX, 0); // argv[i]
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);      // len = 0
    size_t slLoop = a.pos();
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RDI);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t slDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(slLoop);
    a.patchRel32(slDone, a.pos());
    a.push(x64::X64Asm::RDI);
    a.push(x64::X64Asm::RCX);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RCX, 9);
    a.callTo(allocOff);
    a.pop(x64::X64Asm::RCX);
    a.pop(x64::X64Asm::RDI);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::RCX);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    size_t cpLoop = a.pos();
    a.cmpRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    size_t cpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RDI);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RDX);
    a.movzxByte(x64::X64Asm::RSI, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RDX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RSI);
    a.addRI(x64::X64Asm::RDX, 1);
    a.jmpTo(cpLoop);
    a.patchRel32(cpDone, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::R15);
    a.shlRI(x64::X64Asm::RDX, 3);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::R15, 1);
    a.jmpTo(argLoop);
    a.patchRel32(argDone, a.pos());
    a.movImm32(x64::X64Asm::RDI, 24);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RAX, 8, x64::X64Asm::R12);
    a.movStore(x64::X64Asm::RAX, 16, x64::X64Asm::R13);
    a.pop(x64::X64Asm::R15);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // 11. OS / Time / Virtual Memory helpers (Linux x86-64 syscalls)
    // ulang_time_ms() -> rax (Unix epoch ms)
    a.align16();
    uint32_t timeMsOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 32);
    a.xorRR(x64::X64Asm::RDI, x64::X64Asm::RDI); // CLOCK_REALTIME = 0
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RSP);
    a.movImm32(x64::X64Asm::RAX, 228); // sys_clock_gettime
    a.syscall();
    a.movLoad(x64::X64Asm::RAX, x64::X64Asm::RSP, 0); // tv_sec
    a.movImm32(x64::X64Asm::RCX, 1000);
    a.imulRR(x64::X64Asm::RAX, x64::X64Asm::RCX);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::RAX, x64::X64Asm::RSP, 8); // tv_nsec
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RCX, 1000000);
    a.divR(x64::X64Asm::RCX);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R8);
    a.addRI(x64::X64Asm::RSP, 32);
    a.ret();

    // ulang_sleep_ms(rdi = ms) -> 0
    a.align16();
    uint32_t sleepMsOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 32);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RCX, 1000);
    a.divR(x64::X64Asm::RCX);
    a.movStore(x64::X64Asm::RSP, 0, x64::X64Asm::RAX); // tv_sec
    a.movImm32(x64::X64Asm::RCX, 1000000);
    a.imulRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStore(x64::X64Asm::RSP, 8, x64::X64Asm::RDX); // tv_nsec
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSP);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RAX, 35); // sys_nanosleep
    a.syscall();
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RSP, 32);
    a.ret();

    // ulang_getpid() -> rax
    a.align16();
    uint32_t getPidOff = static_cast<uint32_t>(a.pos());
    a.movImm32(x64::X64Asm::RAX, 39); // sys_getpid
    a.syscall();
    a.ret();

    // ulang_dlopen / ulang_dlsym / ulang_dlclose (no dynamic linker in static ELF64)
    a.align16();
    uint32_t dlopenOff = static_cast<uint32_t>(a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();
    uint32_t dlsymOff = dlopenOff;
    uint32_t dlcloseOff = dlopenOff;

    // ulang_mmap_anon(rdi = len, rsi = prot) -> rax
    a.align16();
    uint32_t mmapAnonOff = static_cast<uint32_t>(a.pos());
    a.patchRel32(staticHeapGrowPatch, mmapAnonOff);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RSI);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RDI); // length
    a.xorRR(x64::X64Asm::RDI, x64::X64Asm::RDI); // addr = NULL
    a.movImm32(x64::X64Asm::RDX, 3);             // PROT_READ | PROT_WRITE
    a.testImm32(x64::X64Asm::R8, 4);
    size_t elfMmNoExec = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RDX, 7);             // PROT_READ | PROT_WRITE | PROT_EXEC
    a.patchRel32(elfMmNoExec, a.pos());
    a.movImm32(x64::X64Asm::R10, 0x22);          // MAP_PRIVATE | MAP_ANONYMOUS
    a.movImm64(x64::X64Asm::R8, static_cast<uint64_t>(-1));
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
    a.movImm32(x64::X64Asm::RAX, 9);             // sys_mmap
    a.syscall();
    a.ret();

    // ulang_munmap(rdi = addr, rsi = len) -> rax
    a.align16();
    uint32_t munmapOff = static_cast<uint32_t>(a.pos());
    a.movImm32(x64::X64Asm::RAX, 11); // sys_munmap
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t umFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(umFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    // ulang_delete_file(rdi = path) -> rax (bool)
    a.align16();
    uint32_t deleteFileOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RAX, 87); // sys_unlink
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t dfFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(dfFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    // ulang_make_dir(rdi = path) -> rax (bool)
    a.align16();
    uint32_t makeDirOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RSI, 0x1ED); // 0755
    a.movImm32(x64::X64Asm::RAX, 83);    // sys_mkdir
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t mdFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(mdFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    // ulang_chdir(rdi = path) -> rax
    a.align16();
    uint32_t chdirOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RAX, 80); // sys_chdir
    a.syscall();
    a.ret();

    // ulang_getcwd() -> rax (string)
    a.align16();
    uint32_t getcwdOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RDI, 528);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RBX, 8);
    a.movImm32(x64::X64Asm::RSI, 512);
    a.movImm32(x64::X64Asm::RAX, 79); // sys_getcwd
    a.syscall();
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t gcwLoop = a.pos();
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RBX);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 8);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t gcwDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(gcwLoop);
    a.patchRel32(gcwDone, a.pos());
    a.movStore(x64::X64Asm::RBX, 0, x64::X64Asm::RCX);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // ulang_getenv(rdi = name) -> empty string
    a.align16();
    uint32_t getenvOff = static_cast<uint32_t>(a.pos());
    a.movImm32(x64::X64Asm::RDI, 16);
    a.callTo(allocOff);
    a.movStoreImm64ToMem(x64::X64Asm::RAX, 0, 0);
    a.movStoreByteImm(x64::X64Asm::RAX, 8, 0);
    a.ret();
    uint32_t setenvOff = dlopenOff;

    uint64_t sErrValVa = 0, sErrFlagVa = 0, sErrTypeVa = 0;
    bool sHasVal = false, sHasFlag = false, sHasType = false;
    for (size_t gi = 0; gi < art.globals.size(); ++gi) {
        if (art.globals[gi].name == "__ulang_error") { sErrValVa = dataBase + gi * 8; sHasVal = true; }
        else if (art.globals[gi].name == "__ulang_error_flag") { sErrFlagVa = dataBase + gi * 8; sHasFlag = true; }
        else if (art.globals[gi].name == "__ulang_error_type") { sErrTypeVa = dataBase + gi * 8; sHasType = true; }
    }
    auto staticMovRip = [&](uint8_t opcode, uint8_t reg, uint64_t va) {
        a.e8(a.rexByte(true, reg, 0, 0));
        a.e8(opcode);
        a.e8(static_cast<uint8_t>(0x05 | ((reg & 7) << 3)));
        size_t p = a.pos();
        a.e32(0);
        int32_t d = static_cast<int32_t>(static_cast<int64_t>(va) - static_cast<int64_t>(textBase + p + 4));
        std::memcpy(&text[p], &d, 4);
    };
    AsyncHelperConfig staticAsyncCfg;
    staticAsyncCfg.isWin64 = false;
    staticAsyncCfg.allocOff = allocOff;
    staticAsyncCfg.mmapAnonOff = mmapAnonOff;
    staticAsyncCfg.munmapOff = munmapOff;
    staticAsyncCfg.timeMsOff = timeMsOff;
    staticAsyncCfg.sleepMsOff = sleepMsOff;
    staticAsyncCfg.hasErrSlots = (sHasVal && sHasFlag && sHasType);
    staticAsyncCfg.loadSchedSlot = [schedSlotBaseVa, &staticMovRip](x64::X64Asm&, uint8_t reg, int idx) {
        staticMovRip(0x8B, reg, schedSlotBaseVa + static_cast<uint64_t>(idx) * 8);
    };
    staticAsyncCfg.storeSchedSlot = [schedSlotBaseVa, &staticMovRip](x64::X64Asm&, int idx, uint8_t reg) {
        staticMovRip(0x89, reg, schedSlotBaseVa + static_cast<uint64_t>(idx) * 8);
    };
    staticAsyncCfg.loadErrSlot = [sErrValVa, sErrFlagVa, sErrTypeVa, &staticMovRip](x64::X64Asm&, uint8_t reg, int idx) {
        uint64_t va = (idx == 0) ? sErrValVa : ((idx == 1) ? sErrFlagVa : sErrTypeVa);
        staticMovRip(0x8B, reg, va);
    };
    staticAsyncCfg.storeErrSlot = [sErrValVa, sErrFlagVa, sErrTypeVa, &staticMovRip](x64::X64Asm&, int idx, uint8_t reg) {
        uint64_t va = (idx == 0) ? sErrValVa : ((idx == 1) ? sErrFlagVa : sErrTypeVa);
        staticMovRip(0x89, reg, va);
    };
    AsyncRuntimeOffsets staticAsyncOff = emitAsyncRuntimeHelpers(a, staticAsyncCfg);

    while (text.size() % 16 != 0) text.push_back(0x90);

    // 7. User code
    std::vector<uint8_t> userCodeCopy = art.code;
    uint32_t userCodeStart = static_cast<uint32_t>(text.size());
    uint32_t mainTarget = userCodeStart + art.entryOffset;
    int32_t relMain = static_cast<int32_t>(mainTarget) - static_cast<int32_t>(callMainPatch + 4);
    std::memcpy(&text[callMainPatch], &relMain, 4);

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
        else if (fix.funcName == "ulang_async_spawn") targetHelper = staticAsyncOff.spawnOff;
        else if (fix.funcName == "ulang_async_yield") targetHelper = staticAsyncOff.yieldOff;
        else if (fix.funcName == "ulang_async_wait") targetHelper = staticAsyncOff.waitOff;
        else if (fix.funcName == "ulang_async_wait_all") targetHelper = staticAsyncOff.waitAllOff;
        else if (fix.funcName == "ulang_async_get_result") targetHelper = staticAsyncOff.getResultOff;
        else if (fix.funcName == "ulang_async_sleep") targetHelper = staticAsyncOff.sleepOff;
        else if (fix.funcName == "ulang_async_is_done") targetHelper = staticAsyncOff.isDoneOff;
        else if (fix.funcName == "ulang_async_cancel") targetHelper = staticAsyncOff.cancelOff;
        else if (fix.funcName == "ulang_async_task_id") targetHelper = staticAsyncOff.taskIdOff;
        else return false;

        uint32_t absCallSite = userCodeStart + static_cast<uint32_t>(fix.insEnd);
        int32_t rel32 = static_cast<int32_t>(targetHelper) - static_cast<int32_t>(absCallSite);
        std::memcpy(&userCodeCopy[fix.patchOffset], &rel32, 4);
    }
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        uint64_t codeVa = textBase + userCodeStart + fix.insEnd;
        uint64_t globVa = dataBase + 8ull * fix.globalIndex;
        int32_t disp = static_cast<int32_t>(globVa - codeVa);
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    for (const auto& fix : art.rodataFixups) {
        uint64_t codeVa = textBase + userCodeStart + fix.insEnd;
        uint64_t strVa = rodataBase + 2ull + fix.rodataOffset;
        int32_t disp = static_cast<int32_t>(strVa - codeVa);
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    text.insert(text.end(), userCodeCopy.begin(), userCodeCopy.end());

    // PT_LOAD segments: .text (RX), .rodata (R), optional .data (RW)
    uint64_t textFileSize = text.size();
    uint64_t rodataFileSize = rodata.size();

    std::vector<uint8_t> elf;

    // ELF Header (64 bytes)
    elf.insert(elf.end(), {0x7F, 'E', 'L', 'F', 2, 1, 1, 0}); // 64-bit, LittleEndian, version 1, System V
    elf.resize(16, 0);
    put16(elf, 2);      // ET_EXEC
    put16(elf, 0x3E);   // EM_X86_64
    put32(elf, 1);      // EV_CURRENT
    put64(elf, textBase); // Entry point
    put64(elf, 64);     // e_phoff (immediately after ELF header)
    put64(elf, 0);      // e_shoff
    put32(elf, 0);      // e_flags
    put16(elf, 64);     // e_ehsize
    put16(elf, 56);     // e_phentsize
    put16(elf, 3); // e_phnum
    put16(elf, 64);     // e_shentsize
    put16(elf, 0);      // e_shnum
    put16(elf, 0);      // e_shstrndx

    // Program Header 1: .text (RX)
    put32(elf, 1);      // PT_LOAD
    put32(elf, 5);      // PF_R | PF_X
    put64(elf, 0x1000); // p_offset
    put64(elf, textBase); // p_vaddr
    put64(elf, textBase); // p_paddr
    put64(elf, textFileSize); // p_filesz
    put64(elf, textFileSize); // p_memsz
    put64(elf, 0x1000); // p_align

    // Program Header 2: .rodata (R)
    put32(elf, 1);      // PT_LOAD
    put32(elf, 4);      // PF_R
    put64(elf, rodataFileOff); // p_offset
    put64(elf, rodataBase); // p_vaddr
    put64(elf, rodataBase); // p_paddr
    put64(elf, rodataFileSize); // p_filesz
    put64(elf, rodataFileSize); // p_memsz
    put64(elf, 0x1000); // p_align

    if (!art.globals.empty()) {
        // Program Header 3: .data (RW)
        put32(elf, 1);      // PT_LOAD
        put32(elf, 6);      // PF_R | PF_W
        put64(elf, dataFileOff);
        put64(elf, dataBase);
        put64(elf, dataBase);
        put64(elf, dataSize);
        put64(elf, dataSize);
        put64(elf, 0x1000);
    }

    // Pad to 0x1000
    while (elf.size() < 0x1000) elf.push_back(0);
    elf.insert(elf.end(), text.begin(), text.end());

    // Pad to rodataFileOff
    while (elf.size() < rodataFileOff) elf.push_back(0);
    elf.insert(elf.end(), rodata.begin(), rodata.end());

    if (!art.globals.empty()) {
        while (elf.size() < dataFileOff) elf.push_back(0);
        for (const auto& g : art.globals) put64(elf, g.initValue);
        put64(elf, 0); // heap slot is initialized from brk in _start
        put64(elf, 0); // free list head
        put64(elf, 0); // heap_end
        put64(elf, 0); // heap_lock
        put64(elf, 0); // argc
        put64(elf, 0); // argv
        put64(elf, 0); put64(elf, 0); put64(elf, 0); put64(elf, 0); // async sched slots
    }

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), elf.size());
    return true;
}

bool linkELFDynamicImpl(const codegen::x64::CompiledArtifact& art,
                        const std::string& outputPath,
                        bool isShared,
                        const std::vector<ELFExport>& exports,
                        const std::string& metadataText) {
    constexpr uint32_t pageAlign = 0x1000;
    constexpr uint32_t textVirtReserve = 0x100000;
    const uint64_t baseAddr = isShared ? 0ULL : 0x400000ULL;

    std::vector<ELFExport> validExports;
    if (isShared) {
        for (const auto& ex : exports) {
            if (art.functionRVAs.count(ex.irFuncName)) {
                validExports.push_back(ex);
            }
        }
        std::sort(validExports.begin(), validExports.end(),
                  [](const ELFExport& a, const ELFExport& b) { return a.exportName < b.exportName; });
    }

    std::vector<std::string> neededLibs = {"libc.so.6", "libdl.so.2"};
    std::vector<std::string> importSyms = {"dlopen", "dlsym", "dlclose", "getenv", "setenv"};
    std::unordered_map<std::string, ir::ExternImport> extMap;
    for (const auto& imp : art.externImports) {
        extMap[imp.symbolName] = imp;
    }
    std::unordered_map<std::string, uint32_t> symToGotIdx;
    for (size_t i = 0; i < importSyms.size(); ++i) {
        symToGotIdx[importSyms[i]] = static_cast<uint32_t>(i);
    }
    for (const auto& fix : art.callFixups) {
        auto it = extMap.find(fix.funcName);
        if (it != extMap.end()) {
            std::string libName = it->second.dllName;
            if (libName.size() >= 4 && libName.compare(libName.size() - 4, 4, ".dll") == 0) {
                libName = libName.substr(0, libName.size() - 4) + ".so";
            }
            if (std::find(neededLibs.begin(), neededLibs.end(), libName) == neededLibs.end()) {
                neededLibs.push_back(libName);
            }
            if (!symToGotIdx.count(it->second.exportName)) {
                uint32_t gIdx = static_cast<uint32_t>(importSyms.size());
                symToGotIdx[it->second.exportName] = gIdx;
                importSyms.push_back(it->second.exportName);
            }
        }
    }

    std::string dynstr;
    dynstr.push_back('\0');
    auto addDynStr = [&](const std::string& s) -> uint32_t {
        uint32_t off = static_cast<uint32_t>(dynstr.size());
        dynstr += s;
        dynstr.push_back('\0');
        return off;
    };
    std::vector<uint32_t> neededStrOffs;
    for (const auto& l : neededLibs) neededStrOffs.push_back(addDynStr(l));

    struct DynSymDesc {
        uint32_t nameOff{0};
        std::string name;
        bool isExport{false};
        std::string irFuncName;
    };
    std::vector<DynSymDesc> dynSyms;
    dynSyms.push_back({}); // 0: STN_UNDEF
    for (const auto& ex : validExports) {
        dynSyms.push_back({addDynStr(ex.exportName), ex.exportName, true, ex.irFuncName});
    }
    uint32_t firstImportSymIdx = static_cast<uint32_t>(dynSyms.size());
    for (const auto& im : importSyms) {
        dynSyms.push_back({addDynStr(im), im, false, ""});
    }

    uint32_t nbucket = std::max<uint32_t>(1, static_cast<uint32_t>(dynSyms.size()) | 1u);
    uint32_t nchain = static_cast<uint32_t>(dynSyms.size());
    std::vector<uint32_t> hashBuckets(nbucket, 0);
    std::vector<uint32_t> hashChains(nchain, 0);
    for (uint32_t i = 1; i < nchain; ++i) {
        uint32_t h = elfSysVHash(dynSyms[i].name) % nbucket;
        hashChains[i] = hashBuckets[h];
        hashBuckets[h] = i;
    }

    const uint16_t numPhdrs = isShared ? 5 : 6;
    uint32_t roCursor = 64 + static_cast<uint32_t>(numPhdrs) * 56;
    uint32_t interpOff = 0, interpSize = 0;
    const std::string interpPath = "/lib64/ld-linux-x86-64.so.2";
    if (!isShared) {
        interpOff = roCursor;
        interpSize = static_cast<uint32_t>(interpPath.size() + 1);
        roCursor += interpSize;
    }
    uint32_t dynstrOff = roCursor;
    uint32_t dynstrSize = static_cast<uint32_t>(dynstr.size());
    roCursor += dynstrSize;
    roCursor = alignUp(roCursor, 8u);
    uint32_t dynsymOff = roCursor;
    uint32_t dynsymSize = static_cast<uint32_t>(dynSyms.size()) * 24u;
    roCursor += dynsymSize;
    roCursor = alignUp(roCursor, 4u);
    uint32_t hashOff = roCursor;
    uint32_t hashSize = (2u + nbucket + nchain) * 4u;
    roCursor += hashSize;
    roCursor = alignUp(roCursor, 8u);
    uint32_t relaOff = roCursor;
    uint32_t relaSize = static_cast<uint32_t>(importSyms.size()) * 24u;
    roCursor += relaSize;
    roCursor = alignUp(roCursor, 8u);

    std::vector<uint8_t> rodata;
    rodata.push_back('\n');
    rodata.push_back(0);
    rodata.insert(rodata.end(), art.readOnlyData.begin(), art.readOnlyData.end());
    uint32_t rodataOff = roCursor;
    uint32_t rodataSize = static_cast<uint32_t>(rodata.size());
    roCursor += rodataSize;

    const uint32_t roSegSize = roCursor;
    const uint32_t textFileOff = alignUp(roSegSize, pageAlign);
    const uint64_t rodataBase = baseAddr + rodataOff;
    const uint64_t textBase = baseAddr + textFileOff;

    const uint64_t rwVirtBase = textBase + textVirtReserve;
    const uint64_t dataBase = rwVirtBase;
    const uint64_t heapSlotVa = dataBase + art.globals.size() * 8;
    const uint64_t freeSlotVa = heapSlotVa + 8;
    const uint64_t heapEndSlotVa = freeSlotVa + 8;
    const uint64_t heapLockSlotVa = heapEndSlotVa + 8;
    const uint64_t argcSlotVa = heapLockSlotVa + 8;
    const uint64_t argvSlotVa = argcSlotVa + 8;
    const uint64_t schedSlotBaseVa = argvSlotVa + 8;
    const uint32_t dataAreaSize = static_cast<uint32_t>((art.globals.size() + 10) * 8);
    (void)heapLockSlotVa;

    const uint32_t gotOffInRW = alignUp(dataAreaSize, 8u);
    const uint64_t gotVA = rwVirtBase + gotOffInRW;
    const uint32_t gotSize = static_cast<uint32_t>(importSyms.size()) * 8u;

    const uint32_t dynOffInRW = alignUp(gotOffInRW + gotSize, 8u);
    const uint64_t dynamicVA = rwVirtBase + dynOffInRW;
    const uint32_t numDynEntries = static_cast<uint32_t>(neededLibs.size()) + 9u;
    const uint32_t dynamicSize = numDynEntries * 16u;
    const uint32_t rwTotalSize = dynOffInRW + dynamicSize;

    auto gotSlotVa = [&](uint32_t idx) -> uint64_t { return gotVA + idx * 8ull; };
    const uint32_t dlopenGotIdx = 0;
    const uint32_t dlsymGotIdx = 1;
    const uint32_t dlcloseGotIdx = 2;
    const uint32_t getenvGotIdx = 3;
    const uint32_t setenvGotIdx = 4;

    std::vector<uint8_t> text;
    x64::X64Asm a(text, static_cast<uint32_t>(textBase));
    auto ripDispTo = [&](uint64_t targetVa, uint32_t insEndOff) -> int32_t {
        return static_cast<int32_t>(static_cast<int64_t>(targetVa) - static_cast<int64_t>(textBase + insEndOff));
    };
    auto leaRip64 = [&](uint8_t reg, uint64_t targetVa) {
        a.e8(a.rexByte(true, reg, 0, 0));
        a.e8(0x8D);
        a.e8(static_cast<uint8_t>(0x05 | ((reg & 7) << 3)));
        size_t p = a.pos();
        a.e32(0);
        int32_t d = ripDispTo(targetVa, static_cast<uint32_t>(p + 4));
        std::memcpy(&text[p], &d, 4);
    };
    auto callRip64 = [&](uint64_t slotVa) {
        a.e8(0xFF);
        a.e8(0x15);
        size_t p = a.pos();
        a.e32(0);
        int32_t d = ripDispTo(slotVa, static_cast<uint32_t>(p + 4));
        std::memcpy(&text[p], &d, 4);
    };
    auto jmpRip64 = [&](uint64_t slotVa) {
        a.e8(0xFF);
        a.e8(0x25);
        size_t p = a.pos();
        a.e32(0);
        int32_t d = ripDispTo(slotVa, static_cast<uint32_t>(p + 4));
        std::memcpy(&text[p], &d, 4);
    };
    auto movStoreRip64 = [&](uint64_t memVa, uint8_t reg) {
        a.e8(a.rexByte(true, reg, 0, 0));
        a.e8(0x89);
        a.e8(static_cast<uint8_t>(0x05 | ((reg & 7) << 3)));
        size_t p = a.pos();
        a.e32(0);
        int32_t d = ripDispTo(memVa, static_cast<uint32_t>(p + 4));
        std::memcpy(&text[p], &d, 4);
    };
    auto movLoadRip64 = [&](uint8_t reg, uint64_t memVa) {
        a.e8(a.rexByte(true, reg, 0, 0));
        a.e8(0x8B);
        a.e8(static_cast<uint8_t>(0x05 | ((reg & 7) << 3)));
        size_t p = a.pos();
        a.e32(0);
        int32_t d = ripDispTo(memVa, static_cast<uint32_t>(p + 4));
        std::memcpy(&text[p], &d, 4);
    };

    size_t callMainPatch = 0;
    if (!isShared) {
        a.movLoad(x64::X64Asm::RSI, x64::X64Asm::RSP, 0);
        a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RSP, 8);
        movStoreRip64(argcSlotVa, x64::X64Asm::RSI);
        movStoreRip64(argvSlotVa, x64::X64Asm::RDX);
        a.xorRR(x64::X64Asm::RDI, x64::X64Asm::RDI);
        a.movImm32(x64::X64Asm::RSI, 0x2000000);
        a.movImm32(x64::X64Asm::RDX, 3);
        a.movImm32(x64::X64Asm::R10, 0x22);
        a.movImm64(x64::X64Asm::R8, static_cast<uint64_t>(-1));
        a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
        a.movImm32(x64::X64Asm::RAX, 9);
        a.syscall();
        a.movImm64(x64::X64Asm::RCX, static_cast<uint64_t>(-4095));
        a.cmpRR(x64::X64Asm::RAX, x64::X64Asm::RCX);
        size_t mmapOk = a.jccPlaceholder(x64::X64Asm::CC_B);
        a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
        size_t mmapStore = a.jmpPlaceholder();
        a.patchRel32(mmapOk, a.pos());
        movStoreRip64(heapSlotVa, x64::X64Asm::RAX);
        a.addRI(x64::X64Asm::RAX, 0x2000000);
        movStoreRip64(heapEndSlotVa, x64::X64Asm::RAX);
        a.patchRel32(mmapStore, a.pos());
        a.xorRR(x64::X64Asm::R14, x64::X64Asm::R14);
        a.e8(0xE8);
        callMainPatch = a.pos();
        a.e32(0);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RAX);
        a.movImm32(x64::X64Asm::RAX, 60);
        a.syscall();
    } else {
        a.movImm32(x64::X64Asm::RAX, 1);
        a.ret();
    }

    a.align16();
    uint32_t strPtrOff = static_cast<uint32_t>(a.pos());
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.movImm32(x64::X64Asm::R8, 0x100000);
    a.cmpRR(x64::X64Asm::RAX, x64::X64Asm::R8);
    size_t spDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    leaRip64(x64::X64Asm::RAX, rodataBase + 2);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.patchRel32(spDone, a.pos());
    a.ret();

    a.align16();
    uint32_t printOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.movLoad(x64::X64Asm::RDX, x64::X64Asm::RAX, 0);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RDI, 1);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.syscall();
    a.ret();

    a.align16();
    uint32_t printlnOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 8);
    a.callTo(printOff);
    leaRip64(x64::X64Asm::RSI, rodataBase);
    a.movImm32(x64::X64Asm::RDX, 1);
    a.movImm32(x64::X64Asm::RDI, 1);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.syscall();
    a.addRI(x64::X64Asm::RSP, 8);
    a.ret();

    a.align16();
    uint32_t allocOff = static_cast<uint32_t>(a.pos());
    leaRip64(x64::X64Asm::R8, heapSlotVa);
    size_t dynHeapGrowPatch = 0;
    emitHostedHeapAlloc(a, false, dynHeapGrowPatch);

    a.align16();
    uint32_t freeOff = static_cast<uint32_t>(a.pos());
    leaRip64(x64::X64Asm::R8, heapSlotVa);
    emitHostedHeapFree(a);

    a.align16();
    uint32_t concatOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.push(x64::X64Asm::R15);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::R13, x64::X64Asm::RBX, 0);
    a.movLoad(x64::X64Asm::R14, x64::X64Asm::R12, 0);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDI, x64::X64Asm::R14);
    a.addRI(x64::X64Asm::RDI, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R15, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::R15, 0, x64::X64Asm::RAX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t cc1 = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R13);
    size_t cc1Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RBX, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(cc1);
    a.patchRel32(cc1Done, a.pos());
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t cc2 = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R14);
    size_t cc2Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R12, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(cc2);
    a.patchRel32(cc2Done, a.pos());
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R15, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.movStoreByteImm(x64::X64Asm::RDX, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R15);
    a.pop(x64::X64Asm::R15);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t strEqOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::RCX, x64::X64Asm::RBX, 0);
    a.movLoad(x64::X64Asm::RDX, x64::X64Asm::R12, 0);
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::RDX);
    size_t seNeq = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RBX, 8);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 8);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.e8(0xF3); a.e8(0xA6);
    a.e8(0x0F); a.e8(0x94); a.e8(0xC0);
    a.e8(0x0F); a.e8(0xB6); a.e8(0xC0);
    size_t seEnd = a.jmpPlaceholder();
    a.patchRel32(seNeq, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.patchRel32(seEnd, a.pos());
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t strToIntOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.movLoad(x64::X64Asm::RCX, x64::X64Asm::RAX, 0);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.xorRR(x64::X64Asm::R8, x64::X64Asm::R8);
    a.testRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t siEmpty = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movzxByte(x64::X64Asm::R9, x64::X64Asm::RDX, 0);
    a.cmpRI(x64::X64Asm::R9, '-');
    size_t siDig = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::R8, 1);
    a.addRI(x64::X64Asm::RDX, 1);
    a.subRI(x64::X64Asm::RCX, 1);
    a.patchRel32(siDig, a.pos());
    size_t siLoop = a.pos();
    a.testRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t siEndLoop = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movzxByte(x64::X64Asm::R9, x64::X64Asm::RDX, 0);
    a.subRI(x64::X64Asm::R9, '0');
    a.cmpRI(x64::X64Asm::R9, 9);
    size_t siBad = a.jccPlaceholder(x64::X64Asm::CC_G);
    a.cmpRI(x64::X64Asm::R9, 0);
    size_t siBad2 = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movImm32(x64::X64Asm::R10, 10);
    a.imulRR(x64::X64Asm::RAX, x64::X64Asm::R10);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R9);
    a.addRI(x64::X64Asm::RDX, 1);
    a.subRI(x64::X64Asm::RCX, 1);
    a.jmpTo(siLoop);
    a.patchRel32(siEndLoop, a.pos());
    a.patchRel32(siBad, a.pos());
    a.patchRel32(siBad2, a.pos());
    a.testRR(x64::X64Asm::R8, x64::X64Asm::R8);
    size_t siPos = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.e8(0x48); a.e8(0xF7); a.e8(0xD8);
    a.patchRel32(siPos, a.pos());
    a.patchRel32(siEmpty, a.pos());
    a.ret();

    a.align16();
    uint32_t intToStrOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.subRI(x64::X64Asm::RSP, 40);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.xorRR(x64::X64Asm::R13, x64::X64Asm::R13);
    a.xorRR(x64::X64Asm::R12, x64::X64Asm::R12);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t itNonNeg = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R13, 1);
    a.e8(0x48); a.e8(0xF7); a.e8(0xD8);
    a.patchRel32(itNonNeg, a.pos());
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t itNonZero = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movStoreByteImm(x64::X64Asm::RSP, 31, '0');
    a.movImm32(x64::X64Asm::R12, 1);
    size_t itAfterDig = a.jmpPlaceholder();
    a.patchRel32(itNonZero, a.pos());
    size_t itLoop = a.pos();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t itDoneDig = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RBX, 10);
    a.divR(x64::X64Asm::RBX);
    a.addRI(x64::X64Asm::RDX, '0');
    a.movImm32(x64::X64Asm::RCX, 31);
    a.subRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    a.addRR(x64::X64Asm::RCX, x64::X64Asm::RSP);
    a.movStoreByte(x64::X64Asm::RCX, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::R12, 1);
    a.jmpTo(itLoop);
    a.patchRel32(itDoneDig, a.pos());
    a.testRR(x64::X64Asm::R13, x64::X64Asm::R13);
    size_t itNoSign = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RCX, 31);
    a.subRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    a.addRR(x64::X64Asm::RCX, x64::X64Asm::RSP);
    a.movStoreByteImm(x64::X64Asm::RCX, 0, '-');
    a.addRI(x64::X64Asm::R12, 1);
    a.patchRel32(itNoSign, a.pos());
    a.patchRel32(itAfterDig, a.pos());
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.movStore(x64::X64Asm::R14, 0, x64::X64Asm::R12);
    a.movImm32(x64::X64Asm::RSI, 32);
    a.subRR(x64::X64Asm::RSI, x64::X64Asm::R12);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RSP);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t itCp = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    size_t itCpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RSI);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::R14, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(itCp);
    a.patchRel32(itCpDone, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::R14, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::R12);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.addRI(x64::X64Asm::RSP, 40);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // ulang_float_to_str(xmm0 = value) -> RAX
    uint32_t floatToStrOff = x64::emitFloatToStrHelper(a, allocOff, x64::X64Asm::RDI);

    // ulang_str_to_float(rdi = string) -> rax (double bits)
    uint32_t strToFloatOff = x64::emitStrToFloatHelper(a, strPtrOff);

    a.align16();
    uint32_t fileExistsOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t feFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RAX);
    a.movImm32(x64::X64Asm::RAX, 3);
    a.syscall();
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(feFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    a.align16();
    uint32_t fileSizeOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t fsFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RDX, 2);
    a.movImm32(x64::X64Asm::RAX, 8);
    a.syscall();
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RAX, 3);
    a.syscall();
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R12);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();
    a.patchRel32(fsFail, a.pos());
    a.movImm64(x64::X64Asm::RAX, static_cast<uint64_t>(-1));
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t readFileOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 2);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t rfFail = a.jccPlaceholder(x64::X64Asm::CC_L);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RDX, 2);
    a.movImm32(x64::X64Asm::RAX, 8);
    a.syscall();
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RAX, 8);
    a.syscall();
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R12);
    a.xorRR(x64::X64Asm::R14, x64::X64Asm::R14);
    size_t rfLoop = a.pos();
    a.cmpRR(x64::X64Asm::R14, x64::X64Asm::R12);
    size_t rfDoneRd = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::R14);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::R12);
    a.subRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t rfEof = a.jccPlaceholder(x64::X64Asm::CC_LE);
    a.addRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.jmpTo(rfLoop);
    a.patchRel32(rfDoneRd, a.pos());
    a.patchRel32(rfEof, a.pos());
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R14);
    a.leaMem(x64::X64Asm::RAX, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R14);
    a.movStoreByteImm(x64::X64Asm::RAX, 0, 0);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RAX, 3);
    a.syscall();
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    size_t rfOut = a.jmpPlaceholder();
    a.patchRel32(rfFail, a.pos());
    a.movImm32(x64::X64Asm::RDI, 16);
    a.callTo(allocOff);
    a.movStoreImm64ToMem(x64::X64Asm::RAX, 0, 0);
    a.movStoreByteImm(x64::X64Asm::RAX, 8, 0);
    a.patchRel32(rfOut, a.pos());
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    auto emitLinuxWriteOrAppend = [&](bool append) -> uint32_t {
        a.align16();
        uint32_t off = static_cast<uint32_t>(a.pos());
        a.push(x64::X64Asm::RBX);
        a.push(x64::X64Asm::R12);
        a.push(x64::X64Asm::R13);
        a.push(x64::X64Asm::R14);
        a.push(x64::X64Asm::R15);
        a.movRR(x64::X64Asm::R12, x64::X64Asm::RDI);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSI);
        a.callTo(strPtrOff);
        a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
        a.callTo(strPtrOff);
        a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
        a.movImm32(x64::X64Asm::RSI, append ? 0x441u : 0x241u);
        a.movImm32(x64::X64Asm::RDX, 0x1A4u);
        a.movImm32(x64::X64Asm::RAX, 2);
        a.syscall();
        a.cmpRI(x64::X64Asm::RAX, 0);
        size_t wFail = a.jccPlaceholder(x64::X64Asm::CC_L);
        a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
        a.movLoad(x64::X64Asm::R14, x64::X64Asm::R13, 0);
        a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15);
        size_t wLoop = a.pos();
        a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R14);
        size_t wDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
        a.addRR(x64::X64Asm::RSI, x64::X64Asm::R15);
        a.movRR(x64::X64Asm::RDX, x64::X64Asm::R14);
        a.subRR(x64::X64Asm::RDX, x64::X64Asm::R15);
        a.movImm32(x64::X64Asm::RAX, 1);
        a.syscall();
        a.cmpRI(x64::X64Asm::RAX, 0);
        size_t wErr = a.jccPlaceholder(x64::X64Asm::CC_LE);
        a.addRR(x64::X64Asm::R15, x64::X64Asm::RAX);
        a.jmpTo(wLoop);
        a.patchRel32(wDone, a.pos());
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.movImm32(x64::X64Asm::RAX, 3);
        a.syscall();
        a.movImm32(x64::X64Asm::RAX, 1);
        size_t wOut = a.jmpPlaceholder();
        a.patchRel32(wErr, a.pos());
        a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
        a.movImm32(x64::X64Asm::RAX, 3);
        a.syscall();
        a.patchRel32(wFail, a.pos());
        a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
        a.patchRel32(wOut, a.pos());
        a.pop(x64::X64Asm::R15);
        a.pop(x64::X64Asm::R14);
        a.pop(x64::X64Asm::R13);
        a.pop(x64::X64Asm::R12);
        a.pop(x64::X64Asm::RBX);
        a.ret();
        return off;
    };
    uint32_t writeFileOff = emitLinuxWriteOrAppend(false);
    uint32_t appendFileOff = emitLinuxWriteOrAppend(true);

    a.align16();
    uint32_t getArgsOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.push(x64::X64Asm::R15);
    movLoadRip64(x64::X64Asm::R12, argcSlotVa);
    movLoadRip64(x64::X64Asm::RBX, argvSlotVa);
    a.movRR(x64::X64Asm::R13, x64::X64Asm::R12);
    a.cmpRI(x64::X64Asm::R13, 4);
    size_t capOk = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R13, 4);
    a.patchRel32(capOk, a.pos());
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R13);
    a.shlRI(x64::X64Asm::RDI, 3);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.xorRR(x64::X64Asm::R15, x64::X64Asm::R15);
    size_t argLoop = a.pos();
    a.cmpRR(x64::X64Asm::R15, x64::X64Asm::R12);
    size_t argDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R15);
    a.shlRI(x64::X64Asm::RAX, 3);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    a.movLoad(x64::X64Asm::RDI, x64::X64Asm::RAX, 0);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t slLoop = a.pos();
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RDI);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 0);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t slDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(slLoop);
    a.patchRel32(slDone, a.pos());
    a.push(x64::X64Asm::RDI);
    a.push(x64::X64Asm::RCX);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RCX, 9);
    a.callTo(allocOff);
    a.pop(x64::X64Asm::RCX);
    a.pop(x64::X64Asm::RDI);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::RCX);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    size_t cpLoop = a.pos();
    a.cmpRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    size_t cpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RDI);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RDX);
    a.movzxByte(x64::X64Asm::RSI, x64::X64Asm::RSI, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RDX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RSI);
    a.addRI(x64::X64Asm::RDX, 1);
    a.jmpTo(cpLoop);
    a.patchRel32(cpDone, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::R15);
    a.shlRI(x64::X64Asm::RDX, 3);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RDX, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::R15, 1);
    a.jmpTo(argLoop);
    a.patchRel32(argDone, a.pos());
    a.movImm32(x64::X64Asm::RDI, 24);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::R14);
    a.movStore(x64::X64Asm::RAX, 8, x64::X64Asm::R12);
    a.movStore(x64::X64Asm::RAX, 16, x64::X64Asm::R13);
    a.pop(x64::X64Asm::R15);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t timeMsOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 32);
    a.xorRR(x64::X64Asm::RDI, x64::X64Asm::RDI);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RSP);
    a.movImm32(x64::X64Asm::RAX, 228);
    a.syscall();
    a.movLoad(x64::X64Asm::RAX, x64::X64Asm::RSP, 0);
    a.movImm32(x64::X64Asm::RCX, 1000);
    a.imulRR(x64::X64Asm::RAX, x64::X64Asm::RCX);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::RAX, x64::X64Asm::RSP, 8);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RCX, 1000000);
    a.divR(x64::X64Asm::RCX);
    a.addRR(x64::X64Asm::RAX, x64::X64Asm::R8);
    a.addRI(x64::X64Asm::RSP, 32);
    a.ret();

    a.align16();
    uint32_t sleepMsOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 32);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movImm32(x64::X64Asm::RCX, 1000);
    a.divR(x64::X64Asm::RCX);
    a.movStore(x64::X64Asm::RSP, 0, x64::X64Asm::RAX);
    a.movImm32(x64::X64Asm::RCX, 1000000);
    a.imulRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movStore(x64::X64Asm::RSP, 8, x64::X64Asm::RDX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSP);
    a.xorRR(x64::X64Asm::RSI, x64::X64Asm::RSI);
    a.movImm32(x64::X64Asm::RAX, 35);
    a.syscall();
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RSP, 32);
    a.ret();

    a.align16();
    uint32_t getPidOff = static_cast<uint32_t>(a.pos());
    a.movImm32(x64::X64Asm::RAX, 39);
    a.syscall();
    a.ret();

    a.align16();
    uint32_t dlopenOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 8);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RSI, 1);
    callRip64(gotSlotVa(dlopenGotIdx));
    a.addRI(x64::X64Asm::RSP, 8);
    a.ret();

    a.align16();
    uint32_t dlsymOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RDI);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RAX, 8);
    a.pop(x64::X64Asm::RDI);
    jmpRip64(gotSlotVa(dlsymGotIdx));

    a.align16();
    uint32_t dlcloseOff = static_cast<uint32_t>(a.pos());
    a.subRI(x64::X64Asm::RSP, 8);
    callRip64(gotSlotVa(dlcloseGotIdx));
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.e8(0x0F); a.e8(0x94); a.e8(0xC0);
    a.e8(0x0F); a.e8(0xB6); a.e8(0xC0);
    a.addRI(x64::X64Asm::RSP, 8);
    a.ret();

    a.align16();
    uint32_t mmapAnonOff = static_cast<uint32_t>(a.pos());
    a.patchRel32(dynHeapGrowPatch, mmapAnonOff);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RSI);
    a.movRR(x64::X64Asm::RSI, x64::X64Asm::RDI);
    a.xorRR(x64::X64Asm::RDI, x64::X64Asm::RDI);
    a.movImm32(x64::X64Asm::RDX, 3);
    a.testImm32(x64::X64Asm::R8, 4);
    size_t elfMmNoExec = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movImm32(x64::X64Asm::RDX, 7);
    a.patchRel32(elfMmNoExec, a.pos());
    a.movImm32(x64::X64Asm::R10, 0x22);
    a.movImm64(x64::X64Asm::R8, static_cast<uint64_t>(-1));
    a.xorRR(x64::X64Asm::R9, x64::X64Asm::R9);
    a.movImm32(x64::X64Asm::RAX, 9);
    a.syscall();
    a.ret();

    a.align16();
    uint32_t munmapOff = static_cast<uint32_t>(a.pos());
    a.movImm32(x64::X64Asm::RAX, 11);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t umFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(umFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    a.align16();
    uint32_t deleteFileOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RAX, 87);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t dfFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(dfFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    a.align16();
    uint32_t makeDirOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RSI, 0x1EDu);
    a.movImm32(x64::X64Asm::RAX, 83);
    a.syscall();
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t mdFail = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.movImm32(x64::X64Asm::RAX, 1);
    a.ret();
    a.patchRel32(mdFail, a.pos());
    a.xorRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.ret();

    a.align16();
    uint32_t chdirOff = static_cast<uint32_t>(a.pos());
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    a.movImm32(x64::X64Asm::RAX, 80);
    a.syscall();
    a.ret();

    a.align16();
    uint32_t getcwdOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RDI, 4112);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RBX, 8);
    a.movImm32(x64::X64Asm::RSI, 4096);
    a.movImm32(x64::X64Asm::RAX, 79);
    a.syscall();
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t gcwLoop = a.pos();
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RBX);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 8);
    a.cmpRI(x64::X64Asm::RAX, 0);
    size_t gcwDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(gcwLoop);
    a.patchRel32(gcwDone, a.pos());
    a.movStore(x64::X64Asm::RBX, 0, x64::X64Asm::RCX);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RBX);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t getenvOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RAX, 8);
    callRip64(gotSlotVa(getenvGotIdx));
    a.testRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t geNull = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RAX);
    a.xorRR(x64::X64Asm::R12, x64::X64Asm::R12);
    size_t geLen = a.pos();
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RBX);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R12);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 0);
    a.testRR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    size_t geLenDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.addRI(x64::X64Asm::R12, 1);
    a.jmpTo(geLen);
    a.patchRel32(geLenDone, a.pos());
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::R12, 9);
    a.callTo(allocOff);
    a.movRR(x64::X64Asm::R13, x64::X64Asm::RAX);
    a.movStore(x64::X64Asm::R13, 0, x64::X64Asm::R12);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t geCp = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R12);
    size_t geCpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RBX);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RAX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::RSI, 0, x64::X64Asm::RAX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(geCp);
    a.patchRel32(geCpDone, a.pos());
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::R13, 8);
    a.addRR(x64::X64Asm::RSI, x64::X64Asm::R12);
    a.movStoreByteImm(x64::X64Asm::RSI, 0, 0);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::R13);
    size_t geEnd = a.jmpPlaceholder();
    a.patchRel32(geNull, a.pos());
    a.movImm32(x64::X64Asm::RDI, 16);
    a.callTo(allocOff);
    a.movStoreImm64ToMem(x64::X64Asm::RAX, 0, 0);
    a.movStoreByteImm(x64::X64Asm::RAX, 8, 0);
    a.patchRel32(geEnd, a.pos());
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    a.align16();
    uint32_t setenvOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.subRI(x64::X64Asm::RSP, 8);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RBX, x64::X64Asm::RAX, 8);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::R12);
    a.callTo(strPtrOff);
    a.leaMem(x64::X64Asm::RSI, x64::X64Asm::RAX, 8);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.movImm32(x64::X64Asm::RDX, 1);
    callRip64(gotSlotVa(setenvGotIdx));
    a.test32RR(x64::X64Asm::RAX, x64::X64Asm::RAX);
    a.e8(0x0F); a.e8(0x94); a.e8(0xC0);
    a.e8(0x0F); a.e8(0xB6); a.e8(0xC0);
    a.addRI(x64::X64Asm::RSP, 8);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    uint64_t dErrValVa = 0, dErrFlagVa = 0, dErrTypeVa = 0;
    bool dHasVal = false, dHasFlag = false, dHasType = false;
    for (size_t gi = 0; gi < art.globals.size(); ++gi) {
        if (art.globals[gi].name == "__ulang_error") { dErrValVa = dataBase + gi * 8; dHasVal = true; }
        else if (art.globals[gi].name == "__ulang_error_flag") { dErrFlagVa = dataBase + gi * 8; dHasFlag = true; }
        else if (art.globals[gi].name == "__ulang_error_type") { dErrTypeVa = dataBase + gi * 8; dHasType = true; }
    }
    AsyncHelperConfig dynAsyncCfg;
    dynAsyncCfg.isWin64 = false;
    dynAsyncCfg.allocOff = allocOff;
    dynAsyncCfg.mmapAnonOff = mmapAnonOff;
    dynAsyncCfg.munmapOff = munmapOff;
    dynAsyncCfg.timeMsOff = timeMsOff;
    dynAsyncCfg.sleepMsOff = sleepMsOff;
    dynAsyncCfg.hasErrSlots = (dHasVal && dHasFlag && dHasType);
    dynAsyncCfg.loadSchedSlot = [schedSlotBaseVa, &movLoadRip64](x64::X64Asm&, uint8_t reg, int idx) {
        movLoadRip64(reg, schedSlotBaseVa + static_cast<uint64_t>(idx) * 8);
    };
    dynAsyncCfg.storeSchedSlot = [schedSlotBaseVa, &movStoreRip64](x64::X64Asm&, int idx, uint8_t reg) {
        movStoreRip64(schedSlotBaseVa + static_cast<uint64_t>(idx) * 8, reg);
    };
    dynAsyncCfg.loadErrSlot = [dErrValVa, dErrFlagVa, dErrTypeVa, &movLoadRip64](x64::X64Asm&, uint8_t reg, int idx) {
        uint64_t va = (idx == 0) ? dErrValVa : ((idx == 1) ? dErrFlagVa : dErrTypeVa);
        movLoadRip64(reg, va);
    };
    dynAsyncCfg.storeErrSlot = [dErrValVa, dErrFlagVa, dErrTypeVa, &movStoreRip64](x64::X64Asm&, int idx, uint8_t reg) {
        uint64_t va = (idx == 0) ? dErrValVa : ((idx == 1) ? dErrFlagVa : dErrTypeVa);
        movStoreRip64(va, reg);
    };
    AsyncRuntimeOffsets dynAsyncOff = emitAsyncRuntimeHelpers(a, dynAsyncCfg);

    while (text.size() % 16 != 0) text.push_back(0x90);

    uint32_t userCodeStart = static_cast<uint32_t>(text.size());
    if (!isShared) {
        uint32_t mainTarget = userCodeStart + art.entryOffset;
        int32_t relMain = static_cast<int32_t>(mainTarget) - static_cast<int32_t>(callMainPatch + 4);
        std::memcpy(&text[callMainPatch], &relMain, 4);
    }

    std::vector<uint8_t> userCodeCopy = art.code;
    std::unordered_map<std::string, uint32_t> soThunkOffset;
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
        else if (fix.funcName == "ulang_async_spawn") targetHelper = dynAsyncOff.spawnOff;
        else if (fix.funcName == "ulang_async_yield") targetHelper = dynAsyncOff.yieldOff;
        else if (fix.funcName == "ulang_async_wait") targetHelper = dynAsyncOff.waitOff;
        else if (fix.funcName == "ulang_async_wait_all") targetHelper = dynAsyncOff.waitAllOff;
        else if (fix.funcName == "ulang_async_get_result") targetHelper = dynAsyncOff.getResultOff;
        else if (fix.funcName == "ulang_async_sleep") targetHelper = dynAsyncOff.sleepOff;
        else if (fix.funcName == "ulang_async_is_done") targetHelper = dynAsyncOff.isDoneOff;
        else if (fix.funcName == "ulang_async_cancel") targetHelper = dynAsyncOff.cancelOff;
        else if (fix.funcName == "ulang_async_task_id") targetHelper = dynAsyncOff.taskIdOff;
        else {
            auto itExt = extMap.find(fix.funcName);
            if (itExt != extMap.end()) {
                auto itT = soThunkOffset.find(fix.funcName);
                if (itT != soThunkOffset.end()) {
                    targetHelper = itT->second;
                } else {
                    uint32_t gIdx = symToGotIdx[itExt->second.exportName];
                    uint32_t thunkOff = userCodeStart + static_cast<uint32_t>(userCodeCopy.size());
                    int32_t dispGot = static_cast<int32_t>(static_cast<int64_t>(gotSlotVa(gIdx)) -
                                                           static_cast<int64_t>(textBase + thunkOff + 6));
                    userCodeCopy.push_back(0xFF);
                    userCodeCopy.push_back(0x25);
                    put32(userCodeCopy, static_cast<uint32_t>(dispGot));
                    soThunkOffset[fix.funcName] = thunkOff;
                    targetHelper = thunkOff;
                }
            } else {
                return false;
            }
        }
        uint32_t absCallSite = userCodeStart + static_cast<uint32_t>(fix.insEnd);
        int32_t rel32 = static_cast<int32_t>(targetHelper) - static_cast<int32_t>(absCallSite);
        std::memcpy(&userCodeCopy[fix.patchOffset], &rel32, 4);
    }
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        int32_t disp = static_cast<int32_t>(static_cast<int64_t>(dataBase + 8ull * fix.globalIndex) -
                                            static_cast<int64_t>(textBase + userCodeStart + fix.insEnd));
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    for (const auto& fix : art.rodataFixups) {
        int32_t disp = static_cast<int32_t>(static_cast<int64_t>(rodataBase + 2ull + fix.rodataOffset) -
                                            static_cast<int64_t>(textBase + userCodeStart + fix.insEnd));
        std::memcpy(&userCodeCopy[fix.patchOffset], &disp, 4);
    }
    text.insert(text.end(), userCodeCopy.begin(), userCodeCopy.end());
    if (text.size() > textVirtReserve) return false;

    const uint32_t textSize = static_cast<uint32_t>(text.size());
    const uint32_t rwFileOff = alignUp(textFileOff + textSize, pageAlign);

    const bool hasMeta = !metadataText.empty();
    const uint32_t metaFileOff = rwFileOff + rwTotalSize;
    const uint32_t metaSize = hasMeta ? static_cast<uint32_t>(metadataText.size()) : 0u;

    std::string shstrtab;
    shstrtab.push_back('\0');
    auto addShStr = [&](const std::string& s) -> uint32_t {
        uint32_t off = static_cast<uint32_t>(shstrtab.size());
        shstrtab += s;
        shstrtab.push_back('\0');
        return off;
    };
    const uint32_t shDynsymNm  = addShStr(".dynsym");
    const uint32_t shDynstrNm  = addShStr(".dynstr");
    const uint32_t shHashNm    = addShStr(".hash");
    const uint32_t shRelaNm    = addShStr(".rela.dyn");
    const uint32_t shTextNm    = addShStr(".text");
    const uint32_t shRodataNm  = addShStr(".rodata");
    const uint32_t shDataNm    = addShStr(".data");
    const uint32_t shDynamicNm = addShStr(".dynamic");
    const uint32_t shMetaNm    = hasMeta ? addShStr(".ulmeta") : 0u;
    const uint32_t shStrtabNm  = addShStr(".shstrtab");

    const uint32_t shstrFileOff = metaFileOff + metaSize;
    const uint32_t shstrSize = static_cast<uint32_t>(shstrtab.size());
    const uint32_t shoff = alignUp(shstrFileOff + shstrSize, 8u);
    const uint16_t numSections = hasMeta ? 11 : 10;
    const uint16_t shstrndx = hasMeta ? 10 : 9;

    std::vector<uint8_t> elf;
    elf.insert(elf.end(), {0x7F, 'E', 'L', 'F', 2, 1, 1, 0});
    elf.resize(16, 0);
    put16(elf, isShared ? 3 : 2);
    put16(elf, 0x3E);
    put32(elf, 1);
    put64(elf, isShared ? 0ULL : textBase);
    put64(elf, 64);
    put64(elf, shoff);
    put32(elf, 0);
    put16(elf, 64);
    put16(elf, 56);
    put16(elf, numPhdrs);
    put16(elf, 64);
    put16(elf, numSections);
    put16(elf, shstrndx);

    auto emitPhdr = [&](uint32_t ptype, uint32_t pflags, uint64_t poff, uint64_t pva, uint64_t pfsz, uint64_t pmsz, uint64_t palign) {
        put32(elf, ptype); put32(elf, pflags); put64(elf, poff); put64(elf, pva);
        put64(elf, pva); put64(elf, pfsz); put64(elf, pmsz); put64(elf, palign);
    };
    emitPhdr(6, 4, 64, baseAddr + 64, numPhdrs * 56ull, numPhdrs * 56ull, 8);
    if (!isShared) {
        emitPhdr(3, 4, interpOff, baseAddr + interpOff, interpSize, interpSize, 1);
    }
    emitPhdr(1, 4, 0, baseAddr, roSegSize, roSegSize, pageAlign);
    emitPhdr(1, 5, textFileOff, textBase, textSize, textSize, pageAlign);
    emitPhdr(1, 6, rwFileOff, rwVirtBase, rwTotalSize, rwTotalSize, pageAlign);
    emitPhdr(2, 6, rwFileOff + dynOffInRW, dynamicVA, dynamicSize, dynamicSize, 8);

    if (!isShared) {
        elf.insert(elf.end(), interpPath.begin(), interpPath.end());
        elf.push_back(0);
    }
    elf.insert(elf.end(), dynstr.begin(), dynstr.end());
    while (elf.size() < dynsymOff) elf.push_back(0);
    for (const auto& ds : dynSyms) {
        if (ds.name.empty() && !ds.isExport && ds.nameOff == 0) {
            for (int z = 0; z < 24; ++z) elf.push_back(0);
        } else {
            put32(elf, ds.nameOff);
            elf.push_back(0x12);
            elf.push_back(0);
            if (ds.isExport) {
                put16(elf, 5);
                uint32_t fnOff = art.functionRVAs.at(ds.irFuncName);
                put64(elf, textBase + userCodeStart + fnOff);
            } else {
                put16(elf, 0);
                put64(elf, 0);
            }
            put64(elf, 0);
        }
    }
    while (elf.size() < hashOff) elf.push_back(0);
    put32(elf, nbucket);
    put32(elf, nchain);
    for (uint32_t b : hashBuckets) put32(elf, b);
    for (uint32_t c : hashChains) put32(elf, c);
    while (elf.size() < relaOff) elf.push_back(0);
    for (uint32_t i = 0; i < importSyms.size(); ++i) {
        put64(elf, gotSlotVa(i));
        uint64_t symIdx = firstImportSymIdx + i;
        put64(elf, (symIdx << 32) | 6ULL);
        put64(elf, 0);
    }
    while (elf.size() < rodataOff) elf.push_back(0);
    elf.insert(elf.end(), rodata.begin(), rodata.end());

    while (elf.size() < textFileOff) elf.push_back(0);
    elf.insert(elf.end(), text.begin(), text.end());

    while (elf.size() < rwFileOff) elf.push_back(0);
    for (const auto& g : art.globals) put64(elf, g.initValue);
    put64(elf, 0); put64(elf, 0); put64(elf, 0); put64(elf, 0);
    put64(elf, 0); put64(elf, 0); put64(elf, 0); put64(elf, 0);
    while (elf.size() < rwFileOff + gotOffInRW) elf.push_back(0);
    for (size_t i = 0; i < importSyms.size(); ++i) put64(elf, 0);
    while (elf.size() < rwFileOff + dynOffInRW) elf.push_back(0);

    auto emitDyn = [&](uint64_t tag, uint64_t val) { put64(elf, tag); put64(elf, val); };
    for (uint32_t off : neededStrOffs) emitDyn(1, off);
    emitDyn(4, baseAddr + hashOff);
    emitDyn(5, baseAddr + dynstrOff);
    emitDyn(6, baseAddr + dynsymOff);
    emitDyn(7, baseAddr + relaOff);
    emitDyn(8, relaSize);
    emitDyn(9, 24);
    emitDyn(10, dynstrSize);
    emitDyn(11, 24);
    emitDyn(0, 0);

    while (elf.size() < metaFileOff) elf.push_back(0);
    if (hasMeta) {
        elf.insert(elf.end(), metadataText.begin(), metadataText.end());
    }
    while (elf.size() < shstrFileOff) elf.push_back(0);
    elf.insert(elf.end(), shstrtab.begin(), shstrtab.end());
    while (elf.size() < shoff) elf.push_back(0);

    auto emitShdr = [&](uint32_t name, uint32_t type, uint64_t flags, uint64_t addr,
                        uint64_t off, uint64_t sz, uint32_t link, uint32_t info,
                        uint64_t align, uint64_t entsz) {
        put32(elf, name); put32(elf, type); put64(elf, flags); put64(elf, addr);
        put64(elf, off); put64(elf, sz); put32(elf, link); put32(elf, info);
        put64(elf, align); put64(elf, entsz);
    };
    emitShdr(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    emitShdr(shDynsymNm, 11, 2, baseAddr + dynsymOff, dynsymOff, dynsymSize, 2, 1, 8, 24);
    emitShdr(shDynstrNm, 3, 2, baseAddr + dynstrOff, dynstrOff, dynstrSize, 0, 0, 1, 0);
    emitShdr(shHashNm, 5, 2, baseAddr + hashOff, hashOff, hashSize, 1, 0, 4, 4);
    emitShdr(shRelaNm, 4, 2, baseAddr + relaOff, relaOff, relaSize, 1, 0, 8, 24);
    emitShdr(shTextNm, 1, 6, textBase, textFileOff, textSize, 0, 0, 16, 0);
    emitShdr(shRodataNm, 1, 2, rodataBase, rodataOff, rodataSize, 0, 0, 8, 0);
    emitShdr(shDataNm, 1, 3, dataBase, rwFileOff, dataAreaSize, 0, 0, 8, 0);
    emitShdr(shDynamicNm, 6, 3, dynamicVA, rwFileOff + dynOffInRW, dynamicSize, 2, 0, 8, 16);
    if (hasMeta) {
        emitShdr(shMetaNm, 1, 0, 0, metaFileOff, metaSize, 0, 0, 1, 0);
    }
    emitShdr(shStrtabNm, 3, 0, 0, shstrFileOff, shstrSize, 0, 0, 1, 0);

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), elf.size());
    return true;
}

} // namespace

bool linkELF(const codegen::x64::CompiledArtifact& art, const std::string& outputPath) {
    bool needsDyn = !art.externImports.empty();
    if (!needsDyn) {
        for (const auto& fix : art.callFixups) {
            if (fix.funcName == "ulang_dlopen" || fix.funcName == "ulang_dlsym" ||
                fix.funcName == "ulang_dlclose" || fix.funcName == "ulang_getenv" ||
                fix.funcName == "ulang_setenv") {
                needsDyn = true;
                break;
            }
        }
    }
    const bool ok = needsDyn
        ? linkELFDynamicImpl(art, outputPath, false, {}, "")
        : linkELFStatic(art, outputPath);
    if (ok) {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::permissions(
            outputPath,
            fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                fs::perms::others_read | fs::perms::others_exec,
            fs::perm_options::add,
            ec
        );
    }
    return ok;
}

bool linkELFSO(const codegen::x64::CompiledArtifact& art,
               const std::string& outputPath,
               const std::string&,
               const std::vector<ELFExport>& exports,
               const std::string& metadataText) {
    return linkELFDynamicImpl(art, outputPath, true, exports, metadataText);
}

bool linkRawBinary(const codegen::x64::CompiledArtifact& art, const std::string& outputPath) {
    std::vector<uint8_t> bin;
    if (art.entryOffset > 0) {
        bin.push_back(0xE9);
        int32_t rel = static_cast<int32_t>(art.entryOffset) - 5;
        put32(bin, static_cast<uint32_t>(rel));
    }
    bin.insert(bin.end(), art.code.begin(), art.code.end());

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bin.data()), bin.size());
    return true;
}

bool linkMultibootELF(const codegen::x64::CompiledArtifact& art, const std::string& outputPath,
                      const std::string& arch) {
    // QEMU -kernel rejects ELFCLASS64. Emit ELF32 (EM_386) + Multiboot2 header +
    // a 32-bit trampoline that enters long mode, then runs 64-bit ULang++ code.
    if (arch == "x86_32") {
        std::cerr << "ulang++ link: --arch x86_32 is not yet implemented\n";
        return false;
    }
    if (arch != "x86_64") {
        std::cerr << "ulang++ link: unknown --arch '" << arch << "' (expected x86_64 or x86_32)\n";
        return false;
    }

    constexpr uint32_t loadBase = 0x100000;
    constexpr uint32_t fileOff = 0x1000;

    constexpr uint32_t offGdt = 0x100;
    constexpr uint32_t offGdtr = 0x118;
    constexpr uint32_t offTramp = 0x120;
    constexpr uint32_t offLong = 0x200;
    constexpr uint32_t offPml4 = 0x1000;
    constexpr uint32_t offPdpt = 0x2000;
    constexpr uint32_t offPd = 0x3000;
    constexpr uint32_t offPayload = 0x7000;

    const uint32_t gdtVa = loadBase + offGdt;
    const uint32_t gdtrVa = loadBase + offGdtr;
    const uint32_t trampVa = loadBase + offTramp;
    const uint32_t longVa = loadBase + offLong;
    const uint32_t pml4Va = loadBase + offPml4;
    const uint32_t pdptVa = loadBase + offPdpt;
    const uint32_t pdVa = loadBase + offPd;
    const uint32_t payloadVa = loadBase + offPayload;

    auto ensure = [](std::vector<uint8_t>& b, size_t n) {
        if (b.size() < n) b.resize(n, 0);
    };
    auto put8At = [&](std::vector<uint8_t>& b, size_t off, uint8_t v) {
        ensure(b, off + 1);
        b[off] = v;
    };
    auto put16At = [&](std::vector<uint8_t>& b, size_t off, uint16_t v) {
        put8At(b, off, static_cast<uint8_t>(v));
        put8At(b, off + 1, static_cast<uint8_t>(v >> 8));
    };
    auto put32At = [&](std::vector<uint8_t>& b, size_t off, uint32_t v) {
        for (int i = 0; i < 4; ++i) put8At(b, off + i, static_cast<uint8_t>(v >> (i * 8)));
    };
    auto put64At = [&](std::vector<uint8_t>& b, size_t off, uint64_t v) {
        for (int i = 0; i < 8; ++i) put8At(b, off + i, static_cast<uint8_t>(v >> (i * 8)));
    };
    auto putBytesAt = [&](std::vector<uint8_t>& b, size_t off, const std::vector<uint8_t>& bytes) {
        ensure(b, off + bytes.size());
        std::memcpy(b.data() + off, bytes.data(), bytes.size());
    };

    std::vector<uint8_t> img(offPayload, 0);

    // ---- Multiboot1 (QEMU -kernel only recognizes MB1, not MB2) ----
    // Must sit within the first 8192 bytes of the file (here: file off 0x1000).
    {
        constexpr uint32_t mb1Magic = 0x1BADB002u;
        constexpr uint32_t mb1Flags = 0;
        put32At(img, 0, mb1Magic);
        put32At(img, 4, mb1Flags);
        put32At(img, 8, static_cast<uint32_t>(-(mb1Magic + mb1Flags)));
    }

    // ---- Multiboot2 header (GRUB2 / modern bootloaders; magic 0xE85250D6) ----
    size_t addrLoadEndOff = 0;
    size_t addrBssEndOff = 0;
    {
        // 8-byte aligned, after Multiboot1
        size_t mb2Off = 16;
        std::vector<uint8_t> hdr;
        put32(hdr, 0xE85250D6);
        put32(hdr, 0); // i386
        put32(hdr, 0); // length
        put32(hdr, 0); // checksum

        // Tag 1: information request (cmdline, bootloader name, mmap)
        put16(hdr, 1);
        put16(hdr, 0);
        put32(hdr, 20);
        put32(hdr, 1);
        put32(hdr, 2);
        put32(hdr, 6);
        while (hdr.size() % 8 != 0) hdr.push_back(0);

        // Tag 2: address
        put16(hdr, 2);
        put16(hdr, 0);
        put32(hdr, 24);
        put32(hdr, loadBase + static_cast<uint32_t>(mb2Off)); // header_addr
        put32(hdr, loadBase); // load_addr
        addrLoadEndOff = mb2Off + hdr.size();
        put32(hdr, 0); // load_end_addr
        addrBssEndOff = mb2Off + hdr.size();
        put32(hdr, 0); // bss_end_addr
        while (hdr.size() % 8 != 0) hdr.push_back(0);

        // Tag 3: entry address
        put16(hdr, 3);
        put16(hdr, 0);
        put32(hdr, 12);
        put32(hdr, trampVa);
        while (hdr.size() % 8 != 0) hdr.push_back(0);

        // Tag 4: console flags (EGA text preferred)
        put16(hdr, 4);
        put16(hdr, 0);
        put32(hdr, 12);
        put32(hdr, 1);
        while (hdr.size() % 8 != 0) hdr.push_back(0);

        // Tag 0: end
        put16(hdr, 0);
        put16(hdr, 0);
        put32(hdr, 8);

        uint32_t hdrLen = static_cast<uint32_t>(hdr.size());
        std::memcpy(&hdr[8], &hdrLen, 4);
        uint32_t checksum = static_cast<uint32_t>(-(0xE85250D6u + 0u + hdrLen));
        std::memcpy(&hdr[12], &checksum, 4);
        putBytesAt(img, mb2Off, hdr);
    }

    // ---- GDT + GDTR ----
    put64At(img, offGdt + 0, 0);
    put64At(img, offGdt + 8, 0x00AF9A000000FFFFull);  // 64-bit code
    put64At(img, offGdt + 16, 0x00CF92000000FFFFull); // data
    put16At(img, offGdtr, 23);
    put32At(img, offGdtr + 2, gdtVa);

    // ---- Page tables: identity-map full 0..4GiB with 2MiB pages (RAM + APIC + PCI MMIO) ----
    put64At(img, offPml4, static_cast<uint64_t>(pdptVa) | 0x03);
    for (uint32_t g = 0; g < 4; ++g) {
        uint64_t thisPdVa = static_cast<uint64_t>(pdVa) + static_cast<uint64_t>(g) * 0x1000ull;
        put64At(img, offPdpt + g * 8, thisPdVa | 0x03);
        for (uint32_t i = 0; i < 512; ++i) {
            uint64_t phys = (static_cast<uint64_t>(g) * 512ull + i) << 21;
            put64At(img, offPd + (g * 512 + i) * 8, phys | 0x83);
        }
    }

    // ---- 32-bit trampoline ----
    {
        std::vector<uint8_t> t;
        t.insert(t.end(), {0x0F, 0x01, 0x15});
        put32(t, gdtrVa); // lgdt [gdtr]
        t.insert(t.end(), {0x0F, 0x20, 0xE0}); // mov eax, cr4
        t.insert(t.end(), {0x83, 0xC8, 0x20}); // or eax, PAE
        t.insert(t.end(), {0x0F, 0x22, 0xE0}); // mov cr4, eax
        t.push_back(0xB8);
        put32(t, pml4Va); // mov eax, pml4
        t.insert(t.end(), {0x0F, 0x22, 0xD8}); // mov cr3, eax
        t.push_back(0xB9);
        put32(t, 0xC0000080u); // mov ecx, EFER
        t.insert(t.end(), {0x0F, 0x32}); // rdmsr
        t.insert(t.end(), {0x0D, 0x00, 0x01, 0x00, 0x00}); // or eax, LME
        t.insert(t.end(), {0x0F, 0x30}); // wrmsr
        t.insert(t.end(), {0x0F, 0x20, 0xC0}); // mov eax, cr0
        t.insert(t.end(), {0x0D, 0x01, 0x00, 0x00, 0x80}); // or eax, PG|PE
        t.insert(t.end(), {0x0F, 0x22, 0xC0}); // mov cr0, eax
        t.push_back(0xEA);
        put32(t, longVa);
        put16(t, 0x08); // jmp 0x08:long
        putBytesAt(img, offTramp, t);
    }

    // ---- Freestanding payload: helpers + user code + rodata ----
    std::vector<uint8_t> payload;
    auto alignPad = [&](size_t a, uint8_t fill = 0x90) {
        while (payload.size() % a != 0) payload.push_back(fill);
    };

    put64(payload, 0); // heap_ptr slot
    put64(payload, 0); // VGA cursor slot
    put64(payload, 0); // free-list head slot
    const uint32_t heapPtrVa = payloadVa;
    const uint32_t cursorVa = payloadVa + 8;
    const uint32_t freePtrVa = payloadVa + 16;

    auto appendHelper = [&](const std::vector<uint8_t>& bytes) -> uint32_t {
        alignPad(16);
        uint32_t off = static_cast<uint32_t>(payload.size());
        payload.insert(payload.end(), bytes.begin(), bytes.end());
        return off;
    };

    // Helpers use rodataBase+2 convention; emit with base 0 then patch immediates (==2).
    uint32_t strPtrOff = appendHelper(emitStrPtrHelper(0));
    uint32_t strEqOff = appendHelper(emitStrEqHelper(0));
    uint32_t strToIntOff = appendHelper(emitStrToIntHelper(0));

    alignPad(16);
    uint32_t allocOff = static_cast<uint32_t>(payload.size());
    {
        auto ab = emitHeapAllocHelper(heapPtrVa, freePtrVa);
        payload.insert(payload.end(), ab.begin(), ab.end());
    }

    alignPad(16);
    uint32_t freeOff = static_cast<uint32_t>(payload.size());
    {
        auto fb = emitHeapFreeHelper(freePtrVa);
        payload.insert(payload.end(), fb.begin(), fb.end());
    }

    auto emitRet0 = [&]() -> uint32_t {
        alignPad(16);
        uint32_t off = static_cast<uint32_t>(payload.size());
        payload.insert(payload.end(), {0x48, 0x31, 0xC0, 0xC3});
        return off;
    };
    uint32_t printOff = appendHelper(emitRawPrintHelper(2, cursorVa, false));
    uint32_t printlnOff = appendHelper(emitRawPrintHelper(2, cursorVa, true));

    x64::X64Asm a(payload, payloadVa);
    // ulang_concat_str(rdi = s1, rsi = s2) -> rax
    a.align16();
    uint32_t concatOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.push(x64::X64Asm::R14);
    a.push(x64::X64Asm::R15);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::RSI);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::R12, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::R13, x64::X64Asm::R12, 0);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RBX);
    a.callTo(strPtrOff);
    a.movRR(x64::X64Asm::R14, x64::X64Asm::RAX);
    a.movLoad(x64::X64Asm::R15, x64::X64Asm::R14, 0);
    a.movRR(x64::X64Asm::RBX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RBX, x64::X64Asm::R15);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RBX, 9);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t c1Loop = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R13);
    size_t c1Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R12, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RDX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(c1Loop);
    a.patchRel32(c1Done, a.pos());
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t c2Loop = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::R15);
    size_t c2Done = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.leaMem(x64::X64Asm::RDX, x64::X64Asm::R14, 8);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RDX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(c2Loop);
    a.patchRel32(c2Done, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RBX);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.pop(x64::X64Asm::R15);
    a.pop(x64::X64Asm::R14);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    // ulang_int_to_str(rdi = n) -> rax
    a.align16();
    uint32_t intToStrOff = static_cast<uint32_t>(a.pos());
    a.push(x64::X64Asm::RBX);
    a.push(x64::X64Asm::R12);
    a.push(x64::X64Asm::R13);
    a.subRI(x64::X64Asm::RSP, 40);
    a.xorRR(x64::X64Asm::R12, x64::X64Asm::R12);
    a.cmpRI(x64::X64Asm::RDI, 0);
    size_t iPos = a.jccPlaceholder(x64::X64Asm::CC_GE);
    a.movImm32(x64::X64Asm::R12, 1);
    a.e8(0x48); a.e8(0xF7); a.e8(0xDF); // neg rdi
    a.patchRel32(iPos, a.pos());
    a.movImm32(x64::X64Asm::R13, 32);
    a.cmpRI(x64::X64Asm::RDI, 0);
    size_t iNotZero = a.jccPlaceholder(x64::X64Asm::CC_NE);
    a.subRI(x64::X64Asm::R13, 1);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RSP);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::R13);
    a.movStoreByteImm(x64::X64Asm::R8, 0, '0');
    size_t iAfterDigits = a.jmpPlaceholder();
    a.patchRel32(iNotZero, a.pos());
    size_t iDivLoop = a.pos();
    a.xorRR(x64::X64Asm::RDX, x64::X64Asm::RDX);
    a.movRR(x64::X64Asm::RAX, x64::X64Asm::RDI);
    a.movImm32(x64::X64Asm::RCX, 10);
    a.e8(0x48); a.e8(0xF7); a.e8(0xF1); // div rcx
    a.addRI(x64::X64Asm::RDX, '0');
    a.subRI(x64::X64Asm::R13, 1);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RSP);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::R13);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RDX);
    a.movRR(x64::X64Asm::RDI, x64::X64Asm::RAX);
    a.testRR(x64::X64Asm::RDI, x64::X64Asm::RDI);
    size_t iDivDone = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.jmpTo(iDivLoop);
    a.patchRel32(iDivDone, a.pos());
    a.patchRel32(iAfterDigits, a.pos());
    a.testRR(x64::X64Asm::R12, x64::X64Asm::R12);
    size_t iNoSign = a.jccPlaceholder(x64::X64Asm::CC_E);
    a.subRI(x64::X64Asm::R13, 1);
    a.movRR(x64::X64Asm::R8, x64::X64Asm::RSP);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::R13);
    a.movStoreByteImm(x64::X64Asm::R8, 0, '-');
    a.patchRel32(iNoSign, a.pos());
    a.movImm32(x64::X64Asm::RBX, 32);
    a.subRR(x64::X64Asm::RBX, x64::X64Asm::R13);
    a.leaMem(x64::X64Asm::RDI, x64::X64Asm::RBX, 9);
    a.callTo(allocOff);
    a.movStore(x64::X64Asm::RAX, 0, x64::X64Asm::RBX);
    a.xorRR(x64::X64Asm::RCX, x64::X64Asm::RCX);
    size_t iCpLoop = a.pos();
    a.cmpRR(x64::X64Asm::RCX, x64::X64Asm::RBX);
    size_t iCpDone = a.jccPlaceholder(x64::X64Asm::CC_AE);
    a.movRR(x64::X64Asm::RDX, x64::X64Asm::RSP);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::R13);
    a.addRR(x64::X64Asm::RDX, x64::X64Asm::RCX);
    a.movzxByte(x64::X64Asm::RDX, x64::X64Asm::RDX, 0);
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RCX);
    a.movStoreByte(x64::X64Asm::R8, 0, x64::X64Asm::RDX);
    a.addRI(x64::X64Asm::RCX, 1);
    a.jmpTo(iCpLoop);
    a.patchRel32(iCpDone, a.pos());
    a.leaMem(x64::X64Asm::R8, x64::X64Asm::RAX, 8);
    a.addRR(x64::X64Asm::R8, x64::X64Asm::RBX);
    a.movStoreByteImm(x64::X64Asm::R8, 0, 0);
    a.addRI(x64::X64Asm::RSP, 40);
    a.pop(x64::X64Asm::R13);
    a.pop(x64::X64Asm::R12);
    a.pop(x64::X64Asm::RBX);
    a.ret();

    uint32_t fileExistsOff = emitRet0();
    uint32_t fileSizeOff = emitRet0();
    uint32_t readFileOff = emitRet0();
    uint32_t writeFileOff = emitRet0();
    uint32_t appendFileOff = emitRet0();
    uint32_t getArgsOff = emitRet0();

    alignPad(16);
    uint32_t userCodeOff = static_cast<uint32_t>(payload.size());
    std::vector<uint8_t> userCode = art.code;
    for (const auto& fix : art.callFixups) {
        uint32_t helper = 0;
        if (fix.funcName == "ulang_print") helper = printOff;
        else if (fix.funcName == "ulang_println") helper = printlnOff;
        else if (fix.funcName == "ulang_alloc") helper = allocOff;
        else if (fix.funcName == "ulang_free") helper = freeOff;
        else if (fix.funcName == "ulang_concat_str") helper = concatOff;
        else if (fix.funcName == "ulang_str_eq") helper = strEqOff;
        else if (fix.funcName == "ulang_str_ptr") helper = strPtrOff;
        else if (fix.funcName == "ulang_str_to_int") helper = strToIntOff;
        else if (fix.funcName == "ulang_int_to_str") helper = intToStrOff;
        else if (fix.funcName == "ulang_file_exists") helper = fileExistsOff;
        else if (fix.funcName == "ulang_file_size") helper = fileSizeOff;
        else if (fix.funcName == "ulang_read_file") helper = readFileOff;
        else if (fix.funcName == "ulang_write_file") helper = writeFileOff;
        else if (fix.funcName == "ulang_append_file") helper = appendFileOff;
        else if (fix.funcName == "ulang_get_args") helper = getArgsOff;
        else {
            std::cerr << "ulang++ link: unresolved runtime '" << fix.funcName << "'\n";
            return false;
        }
        int32_t rel32 = static_cast<int32_t>(helper) -
                        static_cast<int32_t>(userCodeOff + static_cast<uint32_t>(fix.insEnd));
        std::memcpy(&userCode[fix.patchOffset], &rel32, 4);
    }
    const uint32_t dataOff = alignUp(userCodeOff + static_cast<uint32_t>(userCode.size()), 8u);
    const uint64_t dataVa = payloadVa + dataOff;
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        uint64_t codeVa = payloadVa + userCodeOff + fix.insEnd;
        uint64_t globVa = dataVa + 8ull * fix.globalIndex;
        int32_t disp = static_cast<int32_t>(globVa - codeVa);
        std::memcpy(&userCode[fix.patchOffset], &disp, 4);
    }
    payload.insert(payload.end(), userCode.begin(), userCode.end());

    alignPad(8, 0);
    for (const auto& g : art.globals) put64(payload, g.initValue);

    alignPad(8, 0);
    uint32_t rodataOff = static_cast<uint32_t>(payload.size());
    payload.push_back('\n');
    payload.push_back(0);
    payload.insert(payload.end(), art.readOnlyData.begin(), art.readOnlyData.end());
    const uint64_t rodataVa = payloadVa + rodataOff;

    auto patchHelperBases = [&](uint32_t helperOff, uint32_t helperEnd) {
        for (size_t i = helperOff; i + 10 <= helperEnd && i + 10 <= payload.size(); ++i) {
            if (payload[i] == 0x48 && payload[i + 1] == 0xB8) {
                uint64_t cur = 0;
                std::memcpy(&cur, &payload[i + 2], 8);
                if (cur == 2) {
                    uint64_t val = rodataVa + 2;
                    std::memcpy(&payload[i + 2], &val, 8);
                }
            }
        }
    };
    patchHelperBases(strPtrOff, strEqOff);
    patchHelperBases(strEqOff, strToIntOff);
    patchHelperBases(strToIntOff, allocOff);

    // print/println carry their literal base in `movabs r10, imm64` (49 BA).
    auto patchPrintBases = [&](uint32_t helperOff, uint32_t helperEnd) {
        for (size_t i = helperOff; i + 10 <= helperEnd && i + 10 <= payload.size(); ++i) {
            if (payload[i] == 0x49 && payload[i + 1] == 0xBA) {
                uint64_t cur = 0;
                std::memcpy(&cur, &payload[i + 2], 8);
                if (cur == 2) {
                    uint64_t val = rodataVa + 2;
                    std::memcpy(&payload[i + 2], &val, 8);
                }
            }
        }
    };
    patchPrintBases(printOff, printlnOff);
    patchPrintBases(printlnOff, concatOff);

    uint64_t heapEnd = static_cast<uint64_t>((payloadVa + payload.size() + 15) & ~15ull);
    uint64_t stackTop = static_cast<uint64_t>((heapEnd + 0x80000ull + 0xFFFull) & ~0xFFFull);
    uint32_t stackVa = (stackTop > 0x200000ull) ? static_cast<uint32_t>(stackTop) : 0x200000u;
    uint64_t heapInit = static_cast<uint64_t>(stackVa);
    for (int i = 0; i < 8; ++i) {
        payload[i] = static_cast<uint8_t>((heapInit >> (i * 8)) & 0xFF);
    }

    uint32_t kernelOff = art.entryOffset;
    auto itKm = art.functionRVAs.find("kernel_main");
    if (itKm != art.functionRVAs.end()) {
        kernelOff = itKm->second;
    } else {
        auto itMain = art.functionRVAs.find("main");
        if (itMain != art.functionRVAs.end()) kernelOff = itMain->second;
    }
    const uint32_t kernelVa = payloadVa + userCodeOff + kernelOff;

    // ---- 64-bit long-mode stub ----
    {
        std::vector<uint8_t> s;
        s.insert(s.end(), {0x66, 0xB8, 0x10, 0x00}); // mov ax, 0x10
        s.insert(s.end(), {0x8E, 0xD8});             // mov ds, ax
        s.insert(s.end(), {0x8E, 0xC0});             // mov es, ax
        s.insert(s.end(), {0x8E, 0xD0});             // mov ss, ax
        s.insert(s.end(), {0x8E, 0xE0});             // mov fs, ax
        s.insert(s.end(), {0x8E, 0xE8});             // mov gs, ax
        s.insert(s.end(), {0x48, 0xBC});
        put64(s, stackVa); // mov rsp, stack
        s.insert(s.end(), {0x31, 0xED}); // xor ebp, ebp
        s.push_back(0xE8);
        size_t callPatch = s.size();
        put32(s, 0);
        s.push_back(0xF4);
        s.push_back(0xEB);
        s.push_back(0xFD);
        int32_t rel = static_cast<int32_t>(kernelVa) - static_cast<int32_t>(longVa + callPatch + 4);
        std::memcpy(&s[callPatch], &rel, 4);
        putBytesAt(img, offLong, s);
    }

    img.resize(offPayload, 0);
    img.insert(img.end(), payload.begin(), payload.end());

    put32At(img, addrLoadEndOff, loadBase + static_cast<uint32_t>(img.size()));
    put32At(img, addrBssEndOff, stackVa);

    // ---- ELF32 ET_EXEC ----
    std::vector<uint8_t> elf;
    elf.insert(elf.end(), {0x7F, 'E', 'L', 'F', 1, 1, 1, 0});
    elf.resize(16, 0);
    put16(elf, 2);       // ET_EXEC
    put16(elf, 3);       // EM_386
    put32(elf, 1);
    put32(elf, trampVa); // e_entry
    put32(elf, 52);
    put32(elf, 0);
    put32(elf, 0);
    put16(elf, 52);
    put16(elf, 32);
    put16(elf, 1);
    put16(elf, 40);
    put16(elf, 0);
    put16(elf, 0);

    put32(elf, 1); // PT_LOAD
    put32(elf, fileOff);
    put32(elf, loadBase);
    put32(elf, loadBase);
    put32(elf, static_cast<uint32_t>(img.size()));
    put32(elf, stackVa - loadBase);
    put32(elf, 7);
    put32(elf, 0x1000);

    while (elf.size() < fileOff) elf.push_back(0);
    elf.insert(elf.end(), img.begin(), img.end());

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(elf.data()), static_cast<std::streamsize>(elf.size()));
    return true;
}

} // namespace ulang::link::elf
