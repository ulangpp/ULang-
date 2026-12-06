// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Native x86-64 cooperative fiber scheduler and async runtime emitter
// shared between PE (Win64) and ELF (SysV static & dynamic) linkers.

#pragma once

#include <cstdint>
#include <functional>
#include <vector>
#include "link/x64_helpers.h"

namespace ulang::link {

struct AsyncRuntimeOffsets {
    uint32_t spawnOff{0};
    uint32_t yieldOff{0};
    uint32_t waitOff{0};
    uint32_t waitAllOff{0};
    uint32_t getResultOff{0};
    uint32_t sleepOff{0};
    uint32_t isDoneOff{0};
    uint32_t cancelOff{0};
    uint32_t taskIdOff{0};
};

// Task layout (128 bytes):
//   +0   id (u64)
//   +8   status (u64: 0=READY, 1=RUNNING, 2=WAITING, 3=FINISHED, 4=CANCELLED)
//   +16  saved_rsp (u64)
//   +24  stack_base (u64)
//   +32  entry_fn (u64)
//   +40  args_ptr (u64)
//   +48  result (u64)
//   +56  wake_time_ms (u64)
//   +64  wait_target (u64: Task*)
//   +72  next (u64: Task*)
//   +80  err_val (u64)
//   +88  err_flag (u64)
//   +96  err_type (u64)
//   +104 stack_size (u64)
//
// Scheduler slots (4 qwords):
//   0 = sched_head
//   1 = sched_tail
//   2 = sched_cur
//   3 = sched_next_id

struct AsyncHelperConfig {
    bool isWin64{false};
    uint32_t allocOff{0};
    uint32_t mmapAnonOff{0};
    uint32_t munmapOff{0};
    uint32_t timeMsOff{0};
    uint32_t sleepMsOff{0};
    bool hasErrSlots{false};
    std::function<void(x64::X64Asm&, uint8_t reg, int slotIdx)> loadSchedSlot;
    std::function<void(x64::X64Asm&, int slotIdx, uint8_t reg)> storeSchedSlot;
    std::function<void(x64::X64Asm&, uint8_t reg, int errIdx)> loadErrSlot;
    std::function<void(x64::X64Asm&, int errIdx, uint8_t reg)> storeErrSlot;
};

inline AsyncRuntimeOffsets emitAsyncRuntimeHelpers(x64::X64Asm& a, const AsyncHelperConfig& cfg) {
    using A = x64::X64Asm;
    AsyncRuntimeOffsets out;

    const uint8_t arg0 = cfg.isWin64 ? A::RCX : A::RDI;
    const uint8_t arg1 = cfg.isWin64 ? A::RDX : A::RSI;
    constexpr uint64_t kStackSize = 65536;

    // Helper: 5 pushes = 40 bytes (+8 ret addr = 48, 16-byte aligned).
    // On Win64 also reserve 32 bytes shadow space.
    auto emitPrologue = [&]() {
        a.push(A::RBX);
        a.push(A::R12);
        a.push(A::R13);
        a.push(A::R14);
        a.push(A::R15);
        if (cfg.isWin64) a.subRI(A::RSP, 32);
    };
    auto emitEpilogue = [&]() {
        if (cfg.isWin64) a.addRI(A::RSP, 32);
        a.pop(A::R15);
        a.pop(A::R14);
        a.pop(A::R13);
        a.pop(A::R12);
        a.pop(A::RBX);
        a.ret();
    };
    auto leaLocalOff = [&](uint8_t dst, uint32_t targetOff) {
        a.e8(a.rexByte(true, dst, 0, 0));
        a.e8(0x8D);
        a.e8(static_cast<uint8_t>(0x05 | ((dst & 7) << 3)));
        size_t p = a.pos();
        a.e32(0);
        int32_t disp = static_cast<int32_t>(targetOff) - static_cast<int32_t>(p + 4);
        std::memcpy(&a.buf[p], &disp, 4);
    };

    // 1. Internal: ulang_async_init() - lazily creates main task (id=0, status=RUNNING)
    a.align16();
    uint32_t initOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    cfg.loadSchedSlot(a, A::RAX, 2); // sched_cur
    a.testRR(A::RAX, A::RAX);
    size_t initAlready = a.jccPlaceholder(A::CC_NE);
    a.movImm32(arg0, 128);
    a.callTo(cfg.allocOff);
    a.movRR(A::RBX, A::RAX);
    // Zero 128 bytes
    a.xorRR(A::R12, A::R12);
    for (int i = 0; i < 16; ++i) {
        a.movStore(A::RBX, i * 8, A::R12);
    }
    a.movStoreImm64ToMem(A::RBX, 8, 1); // status = RUNNING
    cfg.storeSchedSlot(a, 0, A::RBX); // sched_head = main
    cfg.storeSchedSlot(a, 1, A::RBX); // sched_tail = main
    cfg.storeSchedSlot(a, 2, A::RBX); // sched_cur = main
    a.movImm32(A::RAX, 1);
    cfg.storeSchedSlot(a, 3, A::RAX); // sched_next_id = 1
    a.patchRel32(initAlready, a.pos());
    emitEpilogue();

    // 2. Internal: ulang_ctx_switch(RAX = old_task, R10 = new_task)
    a.align16();
    uint32_t ctxSwitchOff = static_cast<uint32_t>(a.pos());
    a.push(A::RBP);
    a.push(A::RBX);
    a.push(A::RDI);
    a.push(A::RSI);
    a.push(A::R12);
    a.push(A::R13);
    a.push(A::R14);
    a.push(A::R15);
    if (cfg.hasErrSlots) {
        cfg.loadErrSlot(a, A::R11, 0); a.movStore(A::RAX, 80, A::R11);
        cfg.loadErrSlot(a, A::R11, 1); a.movStore(A::RAX, 88, A::R11);
        cfg.loadErrSlot(a, A::R11, 2); a.movStore(A::RAX, 96, A::R11);
    }
    a.movStore(A::RAX, 16, A::RSP); // old_task->saved_rsp = rsp
    cfg.storeSchedSlot(a, 2, A::R10); // sched_cur = new_task
    if (cfg.hasErrSlots) {
        a.movLoad(A::R11, A::R10, 80); cfg.storeErrSlot(a, 0, A::R11);
        a.movLoad(A::R11, A::R10, 88); cfg.storeErrSlot(a, 1, A::R11);
        a.movLoad(A::R11, A::R10, 96); cfg.storeErrSlot(a, 2, A::R11);
    }
    a.movLoad(A::RSP, A::R10, 16); // rsp = new_task->saved_rsp
    a.pop(A::R15);
    a.pop(A::R14);
    a.pop(A::R13);
    a.pop(A::R12);
    a.pop(A::RSI);
    a.pop(A::RDI);
    a.pop(A::RBX);
    a.pop(A::RBP);
    a.ret();

    // 3. Internal: ulang_async_schedule() - cooperative round-robin + timer scheduler
    a.align16();
    uint32_t scheduleOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    cfg.loadSchedSlot(a, A::R12, 2); // R12 = cur_task
    a.testRR(A::R12, A::R12);
    size_t schedNoCur = a.jccPlaceholder(A::CC_E);

    size_t outerLoop = a.pos();
    a.xorRR(A::R13, A::R13);        // R13 = min_wake_time_ms (0 = none)
    a.movLoad(A::R14, A::R12, 72);  // R14 = cur->next
    a.testRR(A::R14, A::R14);
    size_t firstNonNull = a.jccPlaceholder(A::CC_NE);
    cfg.loadSchedSlot(a, A::R14, 0); // sched_head
    a.patchRel32(firstNonNull, a.pos());

    size_t scanLoop = a.pos();
    a.movLoad(A::RAX, A::R14, 8);   // RAX = candidate->status
    a.testRR(A::RAX, A::RAX);       // status == 0 (READY)?
    size_t foundTask = a.jccPlaceholder(A::CC_E);

    a.cmpRI(A::RAX, 2);             // status == 2 (WAITING)?
    size_t notWaiting = a.jccPlaceholder(A::CC_NE);

    // Check wait_target (+64)
    a.movLoad(A::RBX, A::R14, 64);
    a.testRR(A::RBX, A::RBX);
    size_t noWaitTarget = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, A::RBX, 8);   // target->status
    a.cmpRI(A::RAX, 3);             // FINISHED?
    size_t targetReady = a.jccPlaceholder(A::CC_E);
    a.cmpRI(A::RAX, 4);             // CANCELLED?
    size_t targetNotDone = a.jccPlaceholder(A::CC_NE);
    a.patchRel32(targetReady, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.movStore(A::R14, 64, A::RAX); // clear wait_target
    a.movStore(A::R14, 8, A::RAX);  // status = READY
    size_t foundFromWait = a.jmpPlaceholder();

    a.patchRel32(noWaitTarget, a.pos());
    // Check wake_time_ms (+56)
    a.movLoad(A::RBX, A::R14, 56);
    a.testRR(A::RBX, A::RBX);
    size_t noWakeTime = a.jccPlaceholder(A::CC_E);
    a.callTo(cfg.timeMsOff);        // RAX = now_ms
    a.cmpRR(A::RAX, A::RBX);        // now_ms >= wake_time_ms?
    size_t notYetAwake = a.jccPlaceholder(A::CC_B);
    a.xorRR(A::RAX, A::RAX);
    a.movStore(A::R14, 56, A::RAX); // clear wake_time_ms
    a.movStore(A::R14, 8, A::RAX);  // status = READY
    size_t foundFromSleep = a.jmpPlaceholder();

    a.patchRel32(notYetAwake, a.pos());
    // min_wake_time_ms = min(R13, RBX)
    a.testRR(A::R13, A::R13);
    size_t setMinWake = a.jccPlaceholder(A::CC_E);
    a.cmpRR(A::RBX, A::R13);
    size_t keepMinWake = a.jccPlaceholder(A::CC_AE);
    a.patchRel32(setMinWake, a.pos());
    a.movRR(A::R13, A::RBX);
    a.patchRel32(keepMinWake, a.pos());

    a.patchRel32(targetNotDone, a.pos());
    a.patchRel32(noWakeTime, a.pos());
    a.patchRel32(notWaiting, a.pos());

    // Stop after checking R12 (cur_task) last
    a.cmpRR(A::R14, A::R12);
    size_t scanDone = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::R14, A::R14, 72);
    a.testRR(A::R14, A::R14);
    size_t nextNonNull = a.jccPlaceholder(A::CC_NE);
    cfg.loadSchedSlot(a, A::R14, 0);
    a.patchRel32(nextNonNull, a.pos());
    a.jmpTo(scanLoop);

    a.patchRel32(scanDone, a.pos());
    // No ready task: if R13 != 0, sleep until min_wake_time_ms and retry
    a.testRR(A::R13, A::R13);
    size_t nothingRunnable = a.jccPlaceholder(A::CC_E);
    a.callTo(cfg.timeMsOff);
    a.cmpRR(A::R13, A::RAX);
    size_t retryOuter = a.jccPlaceholder(A::CC_BE);
    a.movRR(arg0, A::R13);
    a.subRR(arg0, A::RAX);
    // Clamp sleep chunk to 50ms max so system stays responsive
    a.cmpRI(arg0, 50);
    size_t sleepOk = a.jccPlaceholder(A::CC_LE);
    a.movImm32(arg0, 50);
    a.patchRel32(sleepOk, a.pos());
    a.callTo(cfg.sleepMsOff);
    a.patchRel32(retryOuter, a.pos());
    a.jmpTo(outerLoop);

    a.patchRel32(foundTask, a.pos());
    a.patchRel32(foundFromWait, a.pos());
    a.patchRel32(foundFromSleep, a.pos());
    a.movStoreImm64ToMem(A::R14, 8, 1); // candidate->status = RUNNING
    a.cmpRR(A::R14, A::R12);
    size_t sameTask = a.jccPlaceholder(A::CC_E);
    a.movRR(A::RAX, A::R12);
    a.movRR(A::R10, A::R14);
    a.callTo(ctxSwitchOff);

    a.patchRel32(sameTask, a.pos());
    a.patchRel32(nothingRunnable, a.pos());
    a.patchRel32(schedNoCur, a.pos());
    emitEpilogue();

    // 4. Internal: ulang_fiber_trampoline()
    // Entered via `ret` from ctxSwitch with RSP 16-byte aligned at top of fiber stack.
    a.align16();
    uint32_t trampolineOff = static_cast<uint32_t>(a.pos());
    cfg.loadSchedSlot(a, A::RBX, 2); // cur_task
    a.movLoad(A::RAX, A::RBX, 8);    // check if cancelled before entry
    a.cmpRI(A::RAX, 4);
    size_t trampCancelled = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, A::RBX, 32);   // entry_fn
    a.movLoad(arg0, A::RBX, 40);     // args_ptr
    if (cfg.isWin64) a.subRI(A::RSP, 32);
    a.e8(0xFF); a.e8(0xD0);          // call rax
    if (cfg.isWin64) a.addRI(A::RSP, 32);
    cfg.loadSchedSlot(a, A::RBX, 2); // reload cur_task
    a.movStore(A::RBX, 48, A::RAX);  // cur->result = rax
    if (cfg.hasErrSlots) {
        cfg.loadErrSlot(a, A::R11, 0); a.movStore(A::RBX, 80, A::R11);
        cfg.loadErrSlot(a, A::R11, 1); a.movStore(A::RBX, 88, A::R11);
        cfg.loadErrSlot(a, A::R11, 2); a.movStore(A::RBX, 96, A::R11);
        a.xorRR(A::R11, A::R11);
        cfg.storeErrSlot(a, 0, A::R11);
        cfg.storeErrSlot(a, 1, A::R11);
        cfg.storeErrSlot(a, 2, A::R11);
    }
    a.movStoreImm64ToMem(A::RBX, 8, 3); // status = FINISHED (3)
    size_t trampSched = a.jmpPlaceholder();

    a.patchRel32(trampCancelled, a.pos());
    a.movStoreImm64ToMem(A::RBX, 8, 4); // keep CANCELLED
    a.patchRel32(trampSched, a.pos());
    if (cfg.isWin64) a.subRI(A::RSP, 32);
    a.callTo(scheduleOff);
    // Should never return; halt safely if it ever did
    a.e8(0xF4);

    // 5. Public: ulang_async_spawn(entry_fn, args_ptr) -> Task* in RAX
    a.align16();
    out.spawnOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    a.movRR(A::R12, arg0);           // entry_fn
    a.movRR(A::R13, arg1);           // args_ptr
    a.callTo(initOff);
    a.movImm32(arg0, 128);
    a.callTo(cfg.allocOff);
    a.movRR(A::R14, A::RAX);         // R14 = new Task*
    a.xorRR(A::RAX, A::RAX);
    for (int i = 0; i < 16; ++i) {
        a.movStore(A::R14, i * 8, A::RAX);
    }
    a.movImm32(arg0, static_cast<uint32_t>(kStackSize));
    a.xorRR(arg1, arg1);
    a.callTo(cfg.mmapAnonOff);
    a.movRR(A::R15, A::RAX);         // R15 = stack_base
    // Compute stack_top = R15 + kStackSize
    a.movRR(A::RBX, A::R15);
    a.addRI(A::RBX, static_cast<int32_t>(kStackSize));
    leaLocalOff(A::RAX, trampolineOff);
    a.movStore(A::RBX, -8, A::RAX);  // return address for initial ctxSwitch ret
    a.xorRR(A::RAX, A::RAX);
    for (int off = -16; off >= -72; off -= 8) {
        a.movStore(A::RBX, off, A::RAX); // initial zeroed callee-saved regs
    }
    a.subRI(A::RBX, 72);
    a.movStore(A::R14, 16, A::RBX);  // saved_rsp
    a.movStore(A::R14, 24, A::R15);  // stack_base
    a.movStore(A::R14, 32, A::R12);  // entry_fn
    a.movStore(A::R14, 40, A::R13);  // args_ptr
    a.movStoreImm64ToMem(A::R14, 104, static_cast<int32_t>(kStackSize));
    // Assign id = sched_next_id++
    cfg.loadSchedSlot(a, A::RAX, 3);
    a.movStore(A::R14, 0, A::RAX);
    a.addRI(A::RAX, 1);
    cfg.storeSchedSlot(a, 3, A::RAX);
    // Append to linked list
    cfg.loadSchedSlot(a, A::RAX, 1); // sched_tail
    a.movStore(A::RAX, 72, A::R14);  // tail->next = new_task
    cfg.storeSchedSlot(a, 1, A::R14); // sched_tail = new_task
    a.movRR(A::RAX, A::R14);
    emitEpilogue();

    // 6. Public: ulang_async_yield()
    a.align16();
    out.yieldOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    cfg.loadSchedSlot(a, A::RBX, 2); // sched_cur
    a.testRR(A::RBX, A::RBX);
    size_t yDone = a.jccPlaceholder(A::CC_E);
    a.xorRR(A::RAX, A::RAX);
    a.movStore(A::RBX, 8, A::RAX);   // cur->status = READY (0)
    a.callTo(scheduleOff);
    a.patchRel32(yDone, a.pos());
    emitEpilogue();

    // 7. Public: ulang_async_sleep(ms)
    a.align16();
    out.sleepOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    a.movRR(A::R12, arg0);           // ms
    a.cmpRI(A::R12, 0);
    size_t slYield = a.jccPlaceholder(A::CC_LE);
    a.callTo(initOff);
    a.callTo(cfg.timeMsOff);
    a.addRR(A::RAX, A::R12);         // wake_time = now + ms
    cfg.loadSchedSlot(a, A::RBX, 2); // sched_cur
    a.movStore(A::RBX, 56, A::RAX);  // cur->wake_time_ms = wake_time
    a.movStoreImm64ToMem(A::RBX, 8, 2); // cur->status = WAITING (2)
    a.callTo(scheduleOff);
    size_t slDone = a.jmpPlaceholder();

    a.patchRel32(slYield, a.pos());
    a.callTo(out.yieldOff);
    a.patchRel32(slDone, a.pos());
    emitEpilogue();

    // 8. Public: ulang_async_wait(Task*) -> result in RAX
    a.align16();
    out.waitOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    a.movRR(A::RBX, arg0);           // target task*
    a.testRR(A::RBX, A::RBX);
    size_t wNull = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, A::RBX, 8);
    a.cmpRI(A::RAX, 3);              // FINISHED?
    size_t wAlreadyDone = a.jccPlaceholder(A::CC_E);
    a.cmpRI(A::RAX, 4);              // CANCELLED?
    size_t wAlreadyDone2 = a.jccPlaceholder(A::CC_E);

    a.callTo(initOff);
    cfg.loadSchedSlot(a, A::R12, 2); // cur_task
    a.cmpRR(A::R12, A::RBX);         // awaiting self?
    size_t wSelf = a.jccPlaceholder(A::CC_E);
    a.movStore(A::R12, 64, A::RBX);  // cur->wait_target = target
    a.movStoreImm64ToMem(A::R12, 8, 2); // cur->status = WAITING (2)
    a.callTo(scheduleOff);

    a.patchRel32(wAlreadyDone, a.pos());
    a.patchRel32(wAlreadyDone2, a.pos());
    // Reap stack if still allocated and not current task
    cfg.loadSchedSlot(a, A::R12, 2);
    a.cmpRR(A::R12, A::RBX);
    size_t wSkipFree = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::R13, A::RBX, 24);   // stack_base
    a.testRR(A::R13, A::R13);
    size_t wNoStack = a.jccPlaceholder(A::CC_E);
    a.movRR(arg0, A::R13);
    a.movLoad(arg1, A::RBX, 104);    // stack_size
    a.callTo(cfg.munmapOff);
    a.xorRR(A::RAX, A::RAX);
    a.movStore(A::RBX, 24, A::RAX);
    a.patchRel32(wNoStack, a.pos());
    a.patchRel32(wSkipFree, a.pos());

    // Propagate uncaught async error to awaiter if any
    if (cfg.hasErrSlots) {
        a.movLoad(A::RAX, A::RBX, 88); // task->err_flag
        a.testRR(A::RAX, A::RAX);
        size_t wNoErr = a.jccPlaceholder(A::CC_E);
        a.movLoad(A::R11, A::RBX, 80); cfg.storeErrSlot(a, 0, A::R11);
        a.movLoad(A::R11, A::RBX, 88); cfg.storeErrSlot(a, 1, A::R11);
        a.movLoad(A::R11, A::RBX, 96); cfg.storeErrSlot(a, 2, A::R11);
        a.patchRel32(wNoErr, a.pos());
    }
    a.movLoad(A::RAX, A::RBX, 48);   // task->result
    size_t wRet = a.jmpPlaceholder();

    a.patchRel32(wNull, a.pos());
    a.patchRel32(wSelf, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.patchRel32(wRet, a.pos());
    emitEpilogue();

    // 9. Public: ulang_async_wait_all()
    a.align16();
    out.waitAllOff = static_cast<uint32_t>(a.pos());
    emitPrologue();
    size_t waLoop = a.pos();
    cfg.loadSchedSlot(a, A::R12, 2); // cur_task
    a.testRR(A::R12, A::R12);
    size_t waDone = a.jccPlaceholder(A::CC_E);
    cfg.loadSchedSlot(a, A::R13, 0); // cur_scan = sched_head
    a.xorRR(A::R14, A::R14);         // first_pending = 0
    size_t waScan = a.pos();
    a.testRR(A::R13, A::R13);
    size_t waScanEnd = a.jccPlaceholder(A::CC_E);
    a.cmpRR(A::R13, A::R12);         // skip self
    size_t waNext = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, A::R13, 8);    // status
    a.cmpRI(A::RAX, 3);
    size_t waCheckReap = a.jccPlaceholder(A::CC_E);
    a.cmpRI(A::RAX, 4);
    size_t waCheckReap2 = a.jccPlaceholder(A::CC_E);
    // Found unfinished task
    a.testRR(A::R14, A::R14);
    size_t waHasPending = a.jccPlaceholder(A::CC_NE);
    a.movRR(A::R14, A::R13);
    a.patchRel32(waHasPending, a.pos());
    size_t waAdv = a.jmpPlaceholder();

    a.patchRel32(waCheckReap, a.pos());
    a.patchRel32(waCheckReap2, a.pos());
    a.movLoad(A::R15, A::R13, 24);
    a.testRR(A::R15, A::R15);
    size_t waNoStack = a.jccPlaceholder(A::CC_E);
    a.movRR(arg0, A::R15);
    a.movLoad(arg1, A::R13, 104);
    a.callTo(cfg.munmapOff);
    a.xorRR(A::RAX, A::RAX);
    a.movStore(A::R13, 24, A::RAX);
    a.patchRel32(waNoStack, a.pos());

    a.patchRel32(waNext, a.pos());
    a.patchRel32(waAdv, a.pos());
    a.movLoad(A::R13, A::R13, 72);
    a.jmpTo(waScan);

    a.patchRel32(waScanEnd, a.pos());
    a.testRR(A::R14, A::R14);
    size_t waAllDone = a.jccPlaceholder(A::CC_E);
    a.movStore(A::R12, 64, A::R14);  // wait_target = first_pending
    a.movStoreImm64ToMem(A::R12, 8, 2); // WAITING
    a.callTo(scheduleOff);
    a.jmpTo(waLoop);

    a.patchRel32(waAllDone, a.pos());
    a.patchRel32(waDone, a.pos());
    a.xorRR(A::RAX, A::RAX);
    emitEpilogue();

    // 10. Public: ulang_async_get_result(Task*) -> RAX
    a.align16();
    out.getResultOff = static_cast<uint32_t>(a.pos());
    a.testRR(arg0, arg0);
    size_t grNull = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, arg0, 48);
    a.ret();
    a.patchRel32(grNull, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.ret();

    // 11. Public: ulang_async_is_done(Task*) -> bool in RAX
    a.align16();
    out.isDoneOff = static_cast<uint32_t>(a.pos());
    a.testRR(arg0, arg0);
    size_t idNull = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, arg0, 8);
    a.cmpRI(A::RAX, 3);
    size_t idYes = a.jccPlaceholder(A::CC_E);
    a.cmpRI(A::RAX, 4);
    size_t idYes2 = a.jccPlaceholder(A::CC_E);
    a.xorRR(A::RAX, A::RAX);
    a.ret();
    a.patchRel32(idNull, a.pos());
    a.patchRel32(idYes, a.pos());
    a.patchRel32(idYes2, a.pos());
    a.movImm32(A::RAX, 1);
    a.ret();

    // 12. Public: ulang_async_cancel(Task*) -> bool in RAX
    a.align16();
    out.cancelOff = static_cast<uint32_t>(a.pos());
    a.testRR(arg0, arg0);
    size_t cFail = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, arg0, 8);
    a.cmpRI(A::RAX, 0);
    size_t cDo = a.jccPlaceholder(A::CC_E);
    a.cmpRI(A::RAX, 2);
    size_t cFail2 = a.jccPlaceholder(A::CC_NE);
    a.patchRel32(cDo, a.pos());
    a.movStoreImm64ToMem(arg0, 8, 4); // status = CANCELLED
    a.xorRR(A::RAX, A::RAX);
    a.movStore(arg0, 56, A::RAX);
    a.movStore(arg0, 64, A::RAX);
    a.movImm32(A::RAX, 1);
    a.ret();
    a.patchRel32(cFail, a.pos());
    a.patchRel32(cFail2, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.ret();

    // 13. Public: ulang_async_task_id() -> RAX
    a.align16();
    out.taskIdOff = static_cast<uint32_t>(a.pos());
    cfg.loadSchedSlot(a, A::RAX, 2);
    a.testRR(A::RAX, A::RAX);
    size_t tidNull = a.jccPlaceholder(A::CC_E);
    a.movLoad(A::RAX, A::RAX, 0);
    a.ret();
    a.patchRel32(tidNull, a.pos());
    a.xorRR(A::RAX, A::RAX);
    a.ret();

    return out;
}

} // namespace ulang::link
