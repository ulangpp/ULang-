// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <vector>
#include "link/x64_helpers.h"

namespace ulang::link {

inline void heapPut64(std::vector<uint8_t>& b, uint64_t v) {
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

// First-fit free-list allocator.  Each chunk has a 16-byte header:
//   [size:u64][next:u64][ payload ... ]
// `heapVa` is a slot holding the bump pointer; `freeVa` holds the list head.
// RDI = requested size, RAX = aligned payload pointer.
inline std::vector<uint8_t> emitHeapAllocHelper(uint64_t heapVa, uint64_t freeVa) {
    std::vector<uint8_t> b;
    auto e = [&](std::initializer_list<uint8_t> xs) { b.insert(b.end(), xs); };
    auto mark = [&]() { return static_cast<int>(b.size()); };
    auto patch8 = [&](int at, int target) {
        b[at] = static_cast<uint8_t>(static_cast<int8_t>(target - (at + 1)));
    };

    e({0x48, 0x83, 0xC7, 0x1F}); // add rdi, 31 (16-byte header + round payload up to 16)
    e({0x48, 0x83, 0xE7, 0xF0}); // and rdi, -16

    // r8 = free list head
    e({0x48, 0xB8}); heapPut64(b, freeVa); // movabs rax, freeVa
    e({0x4C, 0x8B, 0x00});                 // mov r8, [rax]
    int scan = mark();
    e({0x4D, 0x85, 0xC0});                 // test r8, r8
    e({0x74, 0}); int jBump = mark() - 1;   // jz .Lbump
    e({0x4D, 0x8B, 0x10});                 // mov r10, [r8] (chunk size)
    e({0x49, 0x39, 0xFA});                 // cmp r10, rdi
    e({0x73, 0}); int jReuse = mark() - 1;  // jae .Lreuse
    e({0x4D, 0x8B, 0x40, 0x08});           // mov r8, [r8+8] (next)
    e({0xEB, 0}); int jScan = mark() - 1;   // jmp .Lscan
    patch8(jScan, scan);

    // Reuse: unlink r8 and return r8+16
    int reuse = mark(); b[jReuse] = static_cast<uint8_t>(reuse - (jReuse + 1));
    e({0x4D, 0x8B, 0x48, 0x08});           // mov r9, [r8+8]
    e({0x48, 0xB8}); heapPut64(b, freeVa); // movabs rax, freeVa
    e({0x4C, 0x89, 0x08});                 // mov [rax], r9
    e({0x49, 0x8D, 0x40, 0x10});           // lea rax, [r8+16]
    e({0xC3});                             // ret

    // Bump path: carve a new chunk from the heap
    int bump = mark(); b[jBump] = static_cast<uint8_t>(bump - (jBump + 1));
    e({0x48, 0xB8}); heapPut64(b, heapVa); // movabs rax, heapVa
    e({0x4C, 0x8B, 0x10});                 // mov r10, [rax] (old heap)
    e({0x4D, 0x89, 0xD3});                 // mov r11, r10
    e({0x49, 0x01, 0xFB});                 // add r11, rdi
    e({0x4C, 0x89, 0x18});                 // mov [rax], r11 (new heap)
    e({0x49, 0x89, 0x3A});                 // mov [r10], rdi (chunk size)
    e({0x49, 0x8D, 0x42, 0x10});           // lea rax, [r10+16]
    e({0xC3});                             // ret
    return b;
}

// RDI = payload pointer (0 is ignored).  Pushes its chunk onto the free list.
inline std::vector<uint8_t> emitHeapFreeHelper(uint64_t freeVa) {
    std::vector<uint8_t> b;
    auto e = [&](std::initializer_list<uint8_t> xs) { b.insert(b.end(), xs); };
    auto mark = [&]() { return static_cast<int>(b.size()); };

    e({0x48, 0x85, 0xFF});                 // test rdi, rdi
    e({0x74, 0}); int jDone = mark() - 1;   // jz .Ldone
    e({0x4C, 0x8D, 0x57, 0xF0});           // lea r10, [rdi-16]
    e({0x48, 0xB8}); heapPut64(b, freeVa); // movabs rax, freeVa
    e({0x4C, 0x8B, 0x18});                 // mov r11, [rax]
    e({0x4D, 0x89, 0x5A, 0x08});           // mov [r10+8], r11
    e({0x4C, 0x89, 0x10});                 // mov [rax], r10
    int done = mark(); b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    e({0xC3});                             // ret
    return b;
}

// Same allocator with R8 pointing at the two slot words [heap, free_head].
// Used by the PE writer, where image-relative addressing must be RIP-based.
inline std::vector<uint8_t> emitHeapAllocHelperSlotReg() {
    std::vector<uint8_t> b;
    auto e = [&](std::initializer_list<uint8_t> xs) { b.insert(b.end(), xs); };
    auto mark = [&]() { return static_cast<int>(b.size()); };

    e({0x48, 0x83, 0xC7, 0x1F});       // add rdi, 31 (16-byte header + round payload up to 16)
    e({0x48, 0x83, 0xE7, 0xF0});       // and rdi, -16
    e({0x4D, 0x8D, 0x58, 0x08});       // lea r11, [r8+8] (&free_head)
    e({0x4D, 0x8B, 0x0B});             // mov r9, [r11]
    int scan = mark();
    e({0x4D, 0x85, 0xC9});             // test r9, r9
    e({0x74, 0}); int jBump = mark() - 1;
    e({0x4D, 0x8B, 0x11});             // mov r10, [r9] (chunk size)
    e({0x49, 0x39, 0xFA});             // cmp r10, rdi
    e({0x73, 0}); int jReuse = mark() - 1;
    e({0x4D, 0x8D, 0x59, 0x08});       // lea r11, [r9+8] (&node->next)
    e({0x4D, 0x8B, 0x0B});             // mov r9, [r11] (next)
    e({0xEB, 0}); int jScan = mark() - 1;
    b[jScan] = static_cast<uint8_t>(static_cast<int8_t>(scan - (jScan + 1)));

    int reuse = mark(); b[jReuse] = static_cast<uint8_t>(reuse - (jReuse + 1));
    e({0x4D, 0x8B, 0x51, 0x08});       // mov r10, [r9+8]
    e({0x4D, 0x89, 0x13});             // mov [r11], r10
    e({0x49, 0x8D, 0x41, 0x10});       // lea rax, [r9+16]
    e({0xC3});

    int bump = mark(); b[jBump] = static_cast<uint8_t>(bump - (jBump + 1));
    e({0x4D, 0x8B, 0x10});             // mov r10, [r8] (old heap)
    e({0x4D, 0x89, 0xD3});             // mov r11, r10
    e({0x49, 0x01, 0xFB});             // add r11, rdi
    e({0x4D, 0x89, 0x18});             // mov [r8], r11
    e({0x49, 0x89, 0x3A});             // mov [r10], rdi
    e({0x49, 0x8D, 0x42, 0x10});       // lea rax, [r10+16]
    e({0xC3});
    return b;
}

inline std::vector<uint8_t> emitHeapFreeHelperSlotReg() {
    std::vector<uint8_t> b;
    auto e = [&](std::initializer_list<uint8_t> xs) { b.insert(b.end(), xs); };
    auto mark = [&]() { return static_cast<int>(b.size()); };

    e({0x48, 0x85, 0xFF});             // test rdi, rdi
    e({0x74, 0}); int jDone = mark() - 1;
    e({0x4C, 0x8D, 0x57, 0xF0});       // lea r10, [rdi-16]
    e({0x4D, 0x8B, 0x48, 0x08});       // mov r9, [r8+8]
    e({0x4D, 0x89, 0x4A, 0x08});       // mov [r10+8], r9
    e({0x4D, 0x89, 0x50, 0x08});       // mov [r8+8], r10
    int done = mark(); b[jDone] = static_cast<uint8_t>(done - (jDone + 1));
    e({0xC3});
    return b;
}

// Thread-safe, bounds-checked, OS-growable hosted allocator.
// RDI = requested payload bytes, R8 = 4-qword heap control block:
//   [+0]  heap_cur
//   [+8]  free_head
//   [+16] heap_end
//   [+24] heap_lock (spinlock)
// Returns RAX = 16-byte aligned payload pointer (or 0 on OOM / invalid size).
// `mmapCallPatchOut` receives the offset of the rel32 call to `ulang_mmap_anon`.
inline void emitHostedHeapAlloc(x64::X64Asm& a, bool isWin64, size_t& mmapCallPatchOut) {
    using A = x64::X64Asm;
    constexpr uint8_t CC_A = 0x7;

    // Reject negative / absurd sizes before alignment wraparound.
    a.movImm64(A::RAX, 0x00007FFFFFFFFFFFULL);
    a.cmpRR(A::RDI, A::RAX);
    size_t jBadSize = a.jccPlaceholder(CC_A);

    // Clamp minimum payload to 16 bytes -> minimum chunk is 32 bytes.
    a.cmpRI(A::RDI, 16);
    size_t jMinOk = a.jccPlaceholder(A::CC_AE);
    a.movImm32(A::RDI, 16);
    a.patchRel32(jMinOk, a.pos());

    a.addRI(A::RDI, 31);
    a.aluRI(4, A::RDI, -16); // and rdi, -16

    a.push(A::RBX);
    a.push(A::R12);
    a.push(A::R13);
    a.movRR(A::RBX, A::RDI); // rbx = aligned chunk size
    a.movRR(A::R12, A::R8);  // r12 = heap control block

    // Spinlock acquire: xchg [r12 + 24], eax
    size_t spinLbl = a.pos();
    a.movImm32(A::RAX, 1);
    a.e8(0x41); a.e8(0x87); a.e8(0x44); a.e8(0x24); a.e8(24); // xchg [r12+24], eax
    a.test32RR(A::RAX, A::RAX);
    size_t jLocked = a.jccPlaceholder(A::CC_E);
    a.e8(0xF3); a.e8(0x90); // pause
    a.jmpTo(spinLbl);
    a.patchRel32(jLocked, a.pos());

    // 1. Scan free list
    a.leaMem(A::R11, A::R12, 8);
    a.movLoad(A::R9, A::R11, 0);
    size_t scanLbl = a.pos();
    a.testRR(A::R9, A::R9);
    size_t jBump = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::R10, A::R9, 0);
    a.cmpRR(A::R10, A::RBX);
    size_t jReuse = a.jccPlaceholder(A::CC_AE);
    a.leaMem(A::R11, A::R9, 8);
    a.movLoad(A::R9, A::R11, 0);
    a.jmpTo(scanLbl);

    // Reuse free chunk (split if remainder >= 32 bytes)
    a.patchRel32(jReuse, a.pos());
    a.movRR(A::RAX, A::R10);
    a.subRR(A::RAX, A::RBX);
    a.cmpRI(A::RAX, 32);
    size_t jNoSplit = a.jccPlaceholder(A::CC_B);
    a.movRR(A::RDX, A::R9);
    a.addRR(A::RDX, A::RBX);
    a.movStore(A::RDX, 0, A::RAX);
    a.movLoad(A::RCX, A::R9, 8);
    a.movStore(A::RDX, 8, A::RCX);
    a.movStore(A::R11, 0, A::RDX);
    a.movStore(A::R9, 0, A::RBX);
    size_t jUnlockReuse = a.jmpPlaceholder();

    a.patchRel32(jNoSplit, a.pos());
    a.movLoad(A::RCX, A::R9, 8);
    a.movStore(A::R11, 0, A::RCX);

    a.patchRel32(jUnlockReuse, a.pos());
    a.movStoreImm64ToMem(A::R12, 24, 0);
    a.leaMem(A::RAX, A::R9, 16);
    a.pop(A::R13);
    a.pop(A::R12);
    a.pop(A::RBX);
    a.ret();

    // 2. Bump path with bounds & overflow checks
    a.patchRel32(jBump, a.pos());
    a.movLoad(A::R10, A::R12, 0);
    a.testRR(A::R10, A::R10);
    size_t jGrowNull = a.jccPlaceholder(A::CC_E);
    a.movRR(A::R11, A::R10);
    a.addRR(A::R11, A::RBX);
    size_t jGrowOv = a.jccPlaceholder(A::CC_B);
    a.movLoad(A::RAX, A::R12, 16);
    a.cmpRR(A::R11, A::RAX);
    size_t jGrowEnd = a.jccPlaceholder(CC_A);

    a.movStore(A::R12, 0, A::R11);
    a.movStore(A::R10, 0, A::RBX);
    a.movStoreImm64ToMem(A::R12, 24, 0);
    a.leaMem(A::RAX, A::R10, 16);
    a.pop(A::R13);
    a.pop(A::R12);
    a.pop(A::RBX);
    a.ret();

    // 3. Grow path: request a new >=16MB arena from OS via mmapAnonOff
    a.patchRel32(jGrowNull, a.pos());
    a.patchRel32(jGrowOv, a.pos());
    a.patchRel32(jGrowEnd, a.pos());
    a.movRR(A::R13, A::RBX);
    a.addRI(A::R13, 4095);
    a.aluRI(4, A::R13, -4096);
    a.movImm32(A::RAX, 0x1000000); // 16 MB
    a.cmpRR(A::R13, A::RAX);
    size_t jHaveArenaSz = a.jccPlaceholder(A::CC_AE);
    a.movRR(A::R13, A::RAX);
    a.patchRel32(jHaveArenaSz, a.pos());

    if (isWin64) {
        a.movRR(A::RCX, A::R13);
        a.movImm32(A::RDX, 3); // RW
        a.subRI(A::RSP, 32);
        a.e8(0xE8);
        mmapCallPatchOut = a.pos();
        a.e32(0);
        a.addRI(A::RSP, 32);
    } else {
        a.movRR(A::RDI, A::R13);
        a.movImm32(A::RSI, 3); // RW
        a.e8(0xE8);
        mmapCallPatchOut = a.pos();
        a.e32(0);
    }

    a.testRR(A::RAX, A::RAX);
    size_t jOomZero = a.jccPlaceholder(A::CC_E);
    size_t jOomErr = 0;
    if (!isWin64) {
        a.movImm64(A::RCX, static_cast<uint64_t>(-4095));
        a.cmpRR(A::RAX, A::RCX);
        jOomErr = a.jccPlaceholder(A::CC_AE);
    }

    a.movStore(A::RAX, 0, A::RBX);
    a.movRR(A::R11, A::RAX);
    a.addRR(A::R11, A::RBX);
    a.movStore(A::R12, 0, A::R11);
    a.addRR(A::R13, A::RAX);
    a.movStore(A::R12, 16, A::R13);
    a.movStoreImm64ToMem(A::R12, 24, 0);
    a.leaMem(A::RAX, A::RAX, 16);
    a.pop(A::R13);
    a.pop(A::R12);
    a.pop(A::RBX);
    a.ret();

    a.patchRel32(jOomZero, a.pos());
    if (!isWin64) a.patchRel32(jOomErr, a.pos());
    a.movStoreImm64ToMem(A::R12, 24, 0);
    a.xorRR(A::RAX, A::RAX);
    a.pop(A::R13);
    a.pop(A::R12);
    a.pop(A::RBX);
    a.ret();

    a.patchRel32(jBadSize, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.ret();
}

// Thread-safe hosted free: RDI = payload ptr (0 ignored), R8 = 4-qword heap control block.
inline void emitHostedHeapFree(x64::X64Asm& a) {
    using A = x64::X64Asm;
    a.testRR(A::RDI, A::RDI);
    size_t jDone = a.jccPlaceholder(A::CC_E);

    size_t spinLbl = a.pos();
    a.movImm32(A::RAX, 1);
    a.e8(0x41); a.e8(0x87); a.e8(0x40); a.e8(24); // xchg [r8+24], eax
    a.test32RR(A::RAX, A::RAX);
    size_t jLocked = a.jccPlaceholder(A::CC_E);
    a.e8(0xF3); a.e8(0x90); // pause
    a.jmpTo(spinLbl);
    a.patchRel32(jLocked, a.pos());

    a.leaMem(A::R10, A::RDI, -16);
    a.movLoad(A::R9, A::R8, 8);
    a.movStore(A::R10, 8, A::R9);
    a.movStore(A::R8, 8, A::R10);
    a.movStoreImm64ToMem(A::R8, 24, 0);

    a.patchRel32(jDone, a.pos());
    a.ret();
}

} // namespace ulang::link
