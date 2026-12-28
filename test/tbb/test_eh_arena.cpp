/*
    Copyright (c) 2026 UXL Foundation Contributors

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

//! \file test_eh_arena.cpp
//! \brief Test that a failed arena creation releases everything it has acquired, for [internal] functionality

#include "common/test.h"

// To make a chosen allocation fail, the test provides its own scalable_* functions, which the library
// refers to as weak symbols, and hides the tbbmalloc library, which would take precedence over them.
#if __linux__ && __GLIBC__ && TBB_USE_EXCEPTIONS

#include "oneapi/tbb/global_control.h"
#include "oneapi/tbb/parallel_for.h"
#include "oneapi/tbb/task_arena.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>

#include <dlfcn.h>

namespace {

//! The number of blocks allocated by the current thread minus the number of blocks freed by it
thread_local int live_blocks = 0;
//! The number of allocations made by the current thread
thread_local int num_allocations = 0;
//! The value of num_allocations at which the allocation fails, or 0
thread_local int failing_allocation = 0;

void* allocate(std::size_t size, std::size_t alignment) {
    void* ptr = nullptr;
    if (++num_allocations == failing_allocation || posix_memalign(&ptr, alignment, size) != 0) {
        return nullptr;
    }
    ++live_blocks;
    return ptr;
}

void deallocate(void* ptr) {
    if (ptr) {
        --live_blocks;
        std::free(ptr);
    }
}

} // namespace

// Makes the functions visible to the library even if the test is compiled with -fvisibility=hidden
#pragma GCC visibility push(default)
extern "C" {

void* scalable_malloc(std::size_t size) { return allocate(size, alignof(std::max_align_t)); }
void* scalable_aligned_malloc(std::size_t size, std::size_t alignment) { return allocate(size, alignment); }
void scalable_free(void* ptr) { deallocate(ptr); }
void scalable_aligned_free(void* ptr) { deallocate(ptr); }

void* dlopen(const char* filename, int flags) noexcept {
    if (filename && std::strstr(filename, "tbbmalloc")) {
        return nullptr;
    }
    static auto original_dlopen = reinterpret_cast<void* (*)(const char*, int)>(dlsym(RTLD_NEXT, "dlopen"));
    return original_dlopen(filename, flags);
}

} // extern "C"
#pragma GCC visibility pop

namespace {

//! Calls f so that its n-th allocation fails. Returns true if f throws std::bad_alloc.
template <typename F>
bool throws_bad_alloc(int n, const F& f) {
    num_allocations = 0;
    failing_allocation = n;
    bool thrown = false;
    try {
        f();
    } catch (const std::bad_alloc&) {
        thrown = true;
    }
    failing_allocation = 0;
    return thrown;
}

} // namespace

//! A failed initialization of task_arena does not leak and can be repeated
//! \brief \ref error_guessing
TEST_CASE("Failed task_arena initialization") {
    tbb::task_scheduler_handle handle{tbb::attach{}};
    const int num_threads = 4;
    {
        // The first arena triggers one-time allocations
        tbb::task_arena arena(num_threads);
        arena.initialize();
    }
    num_allocations = 0;
    {
        tbb::task_arena arena(num_threads);
        arena.initialize();
    }
    const int total = num_allocations;
    REQUIRE_MESSAGE(total > 5, "The library does not use the allocator of the test");

    // The first allocation is for the arena itself. The last ones are for the coroutine cache, the default context,
    // its FPU settings (only without a platform-specific cpu_ctl_env) and the two clients of the threading control.
    // The others are made by task_stream.
    // TODO: check all allocations when task_stream supports a failure in the middle of its initialization
#if __TBB_CPU_CTL_ENV_PRESENT
    const int num_last_allocations = 4;
#else
    const int num_last_allocations = 5;
#endif
    for (int i = 0; i <= num_last_allocations; ++i) {
        const int n = i == 0 ? 1 : total - num_last_allocations + i;
        CAPTURE(n);
        tbb::task_arena arena(num_threads);
        const int live_blocks_before = live_blocks;
        REQUIRE(throws_bad_alloc(n, [&] { arena.initialize(); }));
        REQUIRE(!arena.is_active());
        REQUIRE(live_blocks == live_blocks_before);

        std::atomic<int> count{0};
        arena.execute([&] {
            tbb::parallel_for(0, 1000, [&](int) { ++count; });
        });
        REQUIRE(count == 1000);
    }
    // Fails if the scheduler is still referenced
    REQUIRE(tbb::finalize(handle, std::nothrow));
}

//! A thread that failed to create its implicit arena does not hold the scheduler
//! \brief \ref error_guessing
TEST_CASE("Failed creation of the implicit arena") {
    tbb::task_scheduler_handle handle{tbb::attach{}};
    // Initialize the scheduler, so that the first allocation of the new thread is for its arena
    tbb::parallel_for(0, 1000, [](int) {});
    bool thrown = false;
    int leaked_blocks = 0;
    std::thread([&] {
        const int live_blocks_before = live_blocks;
        thrown = throws_bad_alloc(1, [] { tbb::parallel_for(0, 1000, [](int) {}); });
        leaked_blocks = live_blocks - live_blocks_before;
    }).join();
    REQUIRE(thrown);
    REQUIRE(leaked_blocks == 0);
    REQUIRE(tbb::finalize(handle, std::nothrow));
}

#endif // __linux__ && __GLIBC__ && TBB_USE_EXCEPTIONS
