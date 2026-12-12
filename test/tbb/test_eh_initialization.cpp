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

//! \file test_eh_initialization.cpp
//! \brief Test that a failed allocation during the library initialization is reported, for [internal] functionality

#include "common/test.h"
#include "common/utils.h"

// The test provides its own memory allocator to the library. It relies on the weak references
// to scalable_malloc and its counterparts in the library, on fork(), and on replacing dlopen of glibc.
#if __linux__ && __GLIBC__ && TBB_USE_EXCEPTIONS

#include "oneapi/tbb/global_control.h"
#include "oneapi/tbb/parallel_for.h"
#include "oneapi/tbb/task_group.h"

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>

#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

// The number of the allocation to fail, counting from 1. No allocation fails if it is not positive.
std::atomic<int> allocations_before_failure{0};

bool should_fail() {
    return allocations_before_failure.load() > 0 && --allocations_before_failure == 0;
}

} // namespace

// Makes the functions visible to the library even if the test is compiled with -fvisibility=hidden
#pragma GCC visibility push(default)
extern "C" {

void* scalable_malloc(std::size_t size) {
    return should_fail() ? nullptr : std::malloc(size);
}

void scalable_free(void* ptr) {
    std::free(ptr);
}

void* scalable_aligned_malloc(std::size_t size, std::size_t alignment) {
    void* ptr = nullptr;
    return should_fail() || posix_memalign(&ptr, alignment, size) != 0 ? nullptr : ptr;
}

void scalable_aligned_free(void* ptr) {
    std::free(ptr);
}

// Hides the tbbmalloc library, which takes precedence over the functions above
void* dlopen(const char* filename, int flags) noexcept {
    if (filename && std::strstr(filename, "tbbmalloc")) {
        return nullptr;
    }
    using dlopen_type = void* (*)(const char*, int);
    static dlopen_type original_dlopen = reinterpret_cast<dlopen_type>(dlsym(RTLD_NEXT, "dlopen"));
    return original_dlopen(filename, flags);
}

} // extern "C"
#pragma GCC visibility pop

namespace {

// The exit codes of the child process. They differ from the ones used by sanitizers to report an error.
enum child_result { passed = 40, not_reached, failed, terminated };

// Runs the function in a new process where the library is not initialized yet, and returns its exit code.
// The process is killed if it hangs.
template <typename F>
int run_in_child(F f) {
    pid_t pid = fork();
    REQUIRE(pid != -1);
    if (pid == 0) {
        alarm(30);
        _exit(f());
    }
    int status = 0;
    REQUIRE(waitpid(pid, &status, 0) == pid);
    REQUIRE_MESSAGE(!(WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM), "The library hangs");
    REQUIRE_MESSAGE(WIFEXITED(status), "The process is terminated by signal ", WTERMSIG(status));
    return WEXITSTATUS(status);
}

bool parallel_for_works() {
    std::atomic<int> count{0};
    tbb::parallel_for(0, 1000, [&](int) { ++count; });
    return count == 1000;
}

int fail_initialization(int allocation) {
    allocations_before_failure = allocation;
    try {
        // Initializes the library without running an algorithm, which can make its own allocations
        tbb::is_current_task_group_canceling();
    } catch (const std::bad_alloc&) {
        // The library has to be usable once there is memory again
        return parallel_for_works() ? passed : failed;
    } catch (...) {
        return failed;
    }
    return allocations_before_failure > 0 ? not_reached : failed;
}

} // namespace

//! Each allocation made by the first call that initializes the library fails in turn
//! \brief \ref error_guessing
TEST_CASE("Failed allocation during initialization throws bad_alloc") {
    int allocation = 1;
    for (;; ++allocation) {
        CAPTURE(allocation);
        int result = run_in_child([&] { return fail_initialization(allocation); });
        if (result == not_reached) {
            break;
        }
        REQUIRE(result == passed);
    }
    REQUIRE_MESSAGE(allocation > 1, "The library does not use the allocator of the test");
}

//! \brief \ref error_guessing
TEST_CASE("Failed allocation during initialization respects terminate_on_exception") {
    int result = run_in_child([] {
        std::set_terminate([] { _exit(terminated); });
        tbb::global_control terminate_on_exception(tbb::global_control::terminate_on_exception, 1);
        return fail_initialization(1);
    });
    REQUIRE(result == terminated);
}

//! \brief \ref error_guessing
TEST_CASE("Failed creation of global_control has no effect") {
    int result = run_in_child([] {
        auto terminate_on_exception = tbb::global_control::terminate_on_exception;
        // Initialize the library, so that the next allocation is made by global_control
        { tbb::global_control gc(terminate_on_exception, 1); }
        allocations_before_failure = 1;
        try {
            tbb::global_control gc(terminate_on_exception, 1);
        } catch (const std::bad_alloc&) {
            return tbb::global_control::active_value(terminate_on_exception) == 0 ? passed : failed;
        }
        return failed;
    });
    REQUIRE(result == passed);
}

#endif // __linux__ && __GLIBC__ && TBB_USE_EXCEPTIONS
