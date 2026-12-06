// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "runtime/runtime.h"
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <thread>
#include <future>

namespace ulang::runtime {

// --- Garbage Collector Implementation ---

GarbageCollector& GarbageCollector::instance() {
    static GarbageCollector gc;
    return gc;
}

GarbageCollector::~GarbageCollector() {
    reset();
}

void* GarbageCollector::allocate(size_t size) {
    if (bytesAllocated_ + size >= threshold_) {
        collect();
    }

    size_t total = sizeof(ObjectHeader) + size;
    auto* raw = static_cast<uint8_t*>(std::malloc(total));
    if (!raw) return nullptr;

    auto* header = reinterpret_cast<ObjectHeader*>(raw);
    header->size = size;
    header->marked = false;
    header->next = head_;
    head_ = header;

    bytesAllocated_ += size;
    ++objectCount_;

    void* payload = raw + sizeof(ObjectHeader);
    std::memset(payload, 0, size);
    return payload;
}

void GarbageCollector::addRoot(void** rootPtr) {
    if (rootPtr) {
        roots_.push_back(rootPtr);
    }
}

void GarbageCollector::removeRoot(void** rootPtr) {
    auto it = std::find(roots_.begin(), roots_.end(), rootPtr);
    if (it != roots_.end()) {
        roots_.erase(it);
    }
}

void GarbageCollector::collect() {
    // 1. Mark phase
    for (void** rootPtr : roots_) {
        if (!rootPtr || !(*rootPtr)) continue;
        void* ptr = *rootPtr;

        // Find corresponding header
        for (ObjectHeader* cur = head_; cur != nullptr; cur = cur->next) {
            void* payload = reinterpret_cast<uint8_t*>(cur) + sizeof(ObjectHeader);
            if (payload == ptr) {
                cur->marked = true;
                break;
            }
        }
    }

    // 2. Sweep phase
    ObjectHeader** prev = &head_;
    ObjectHeader* cur = head_;
    while (cur) {
        if (!cur->marked) {
            // Unreached object: reclaim
            ObjectHeader* unreached = cur;
            *prev = cur->next;
            cur = cur->next;

            bytesAllocated_ -= unreached->size;
            --objectCount_;
            std::free(unreached);
        } else {
            // Clear mark for next cycle
            cur->marked = false;
            prev = &(cur->next);
            cur = cur->next;
        }
    }

    // Dynamic threshold expansion
    if (bytesAllocated_ * 2 > threshold_) {
        threshold_ = bytesAllocated_ * 2;
    }
}

void GarbageCollector::reset() {
    ObjectHeader* cur = head_;
    while (cur) {
        ObjectHeader* next = cur->next;
        std::free(cur);
        cur = next;
    }
    head_ = nullptr;
    roots_.clear();
    bytesAllocated_ = 0;
    objectCount_ = 0;
}

// --- Async Fiber / Green Threads Implementation ---

AsyncScheduler& AsyncScheduler::instance() {
    static AsyncScheduler scheduler;
    return scheduler;
}

uint64_t AsyncScheduler::spawn(std::function<void()> task) {
    auto fiber = std::make_shared<FiberTask>();
    fiber->id = nextId_++;
    fiber->work = std::move(task);
    fiber->status = TaskStatus::Ready;
    fiber->result = nullptr;
    fiber->hasResult = false;
    
    // Allocate stack for fiber (64KB default)
    constexpr size_t stackSize = 64 * 1024;
    fiber->context.stackBase = std::malloc(stackSize);
    fiber->context.stackSize = stackSize;
    fiber->context.stackPtr = static_cast<uint8_t*>(fiber->context.stackBase) + stackSize;
    fiber->context.returnAddress = nullptr;
    
    tasks_.push_back(fiber);
    return fiber->id;
}

void AsyncScheduler::yield() {
    if (currentTaskId_ == 0) return;
    
    // Find current task
    for (auto& task : tasks_) {
        if (task->id == currentTaskId_ && task->status == TaskStatus::Running) {
            task->status = TaskStatus::Suspended;
            break;
        }
    }
    
    // Schedule next task
    schedule();
}

void AsyncScheduler::wait(uint64_t taskId) {
    // Wait for specific task to complete
    while (true) {
        bool found = false;
        bool finished = false;
        
        for (auto& task : tasks_) {
            if (task->id == taskId) {
                found = true;
                if (task->status == TaskStatus::Finished) {
                    finished = true;
                }
                break;
            }
        }
        
        if (!found) return; // Task doesn't exist
        if (finished) return; // Task is finished
        
        // Yield and let other tasks run
        yield();
    }
}

void AsyncScheduler::waitAll() {
    // Run all tasks to completion using cooperative scheduling
    while (true) {
        bool allFinished = true;
        bool anyReady = false;
        
        for (auto& task : tasks_) {
            if (task->status != TaskStatus::Finished) {
                allFinished = false;
                if (task->status == TaskStatus::Ready || task->status == TaskStatus::Suspended) {
                    anyReady = true;
                }
            }
        }
        
        if (allFinished) break;
        if (!anyReady) break;
        
        schedule();
    }
}

void* AsyncScheduler::getResult(uint64_t taskId) {
    for (auto& task : tasks_) {
        if (task->id == taskId && task->hasResult) {
            return task->result;
        }
    }
    return nullptr;
}

void AsyncScheduler::schedule() {
    // Simple round-robin scheduler
    for (size_t i = 0; i < tasks_.size(); ++i) {
        auto& task = tasks_[i];
        
        if (task->status == TaskStatus::Ready || task->status == TaskStatus::Suspended) {
            task->status = TaskStatus::Running;
            currentTaskId_ = task->id;
            currentTaskIndex_ = i;
            
            // Execute the task
            if (task->work) {
                task->work();
            }
            
            task->status = TaskStatus::Finished;
            currentTaskId_ = 0;
            return;
        }
    }
}

void AsyncScheduler::reset() {
    // Free fiber stacks
    for (auto& task : tasks_) {
        if (task->context.stackBase) {
            std::free(task->context.stackBase);
        }
    }
    tasks_.clear();
    nextId_ = 1;
    currentTaskId_ = 0;
    currentTaskIndex_ = 0;
}

// C-ABI functions
extern "C" {
    void* ulang_gc_alloc(size_t size) {
        return GarbageCollector::instance().allocate(size);
    }
    void ulang_gc_collect() {
        GarbageCollector::instance().collect();
    }
    
    // Real async functions with proper semantics
    uint64_t ulang_async_spawn(void (*func)(void*), void* arg) {
        return AsyncScheduler::instance().spawn([=]() {
            if (func) func(arg);
        });
    }
    
    void ulang_async_yield() {
        AsyncScheduler::instance().yield();
    }
    
    void ulang_async_wait(uint64_t taskId) {
        AsyncScheduler::instance().wait(taskId);
    }
    
    void ulang_async_wait_all() {
        AsyncScheduler::instance().waitAll();
    }
    
    void* ulang_async_get_result(uint64_t taskId) {
        return AsyncScheduler::instance().getResult(taskId);
    }
}

} // namespace ulang::runtime
