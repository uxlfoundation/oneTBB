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

// to disable TBB_USE_PROFILING_TOOLS, that requires itt functions to be available
#define TBB_USE_PROFILING_TOOLS 0

#define __TBB_NO_IMPLICIT_LINKAGE 1

#if _MSC_VER && !defined(__INTEL_COMPILER)
// structure was padded due to alignment specifier
#pragma warning( disable: 4324 )
#endif

#include "common/test.h"

//! \file test_arena_slot_whitebox.cpp
//! \brief Test for [internal] functionality

#include "../../src/tbb/mailbox.h"

namespace tbb {
namespace detail {
namespace r1 {

static void (*after_pool_claim_hook)(task_proxy&) = nullptr;
static bool after_pool_claim_hook_invoked = false;

// extract_task<pool_bit> instrumented with a hook invoked right after a successful claim, i.e. when
// the mailbox side already owns the proxy. Problem in the real code manifested when the small-object
// pool reused the memory, causing later reads of the proxy to observe garbage.
template<>
inline d1::task* task_proxy::extract_task<task_proxy::pool_bit>() {
    intptr_t tat = task_and_tag.load(std::memory_order_acquire);
    if ( tat != pool_bit && task_and_tag.compare_exchange_strong(tat, mailbox_bit) ) {
        if ( after_pool_claim_hook ) {
            after_pool_claim_hook(*this);
            after_pool_claim_hook_invoked = true;
        }
        return task_ptr(tat);
    }
    return nullptr;
}

void* __TBB_EXPORTED_FUNC cache_aligned_allocate(std::size_t size) {
    return malloc(size);
}

void __TBB_EXPORTED_FUNC cache_aligned_deallocate(void* p) {
    free(p);
}

void deallocate(d1::small_object_pool&, void*, std::size_t, const d1::execution_data&) {
    FAIL("deallocate should not be called");
}

} // namespace r1
} // namespace detail
} // namespace tbb

#include "../../src/tbb/arena_slot.cpp"
#include "../../src/tbb/assert_impl.h"

using namespace tbb::detail;
using namespace tbb::detail::r1;

struct dummy_task : d1::task {
    d1::task* execute(d1::execution_data&) override { return nullptr; }
    d1::task* cancel(d1::execution_data&) override { return nullptr; }
};

// arena_slot relies on zero-initialized storage
static arena_slot slot;

//! Regression test for task_proxy access in arena_slot::get_task() after its ownership was transferred
//! \brief \ref regression
TEST_CASE("get_task does not read task_proxy after the mailbox side owns it") {
    constexpr d1::slot_id affinity = 1;
    dummy_task real_task;

    task_proxy proxy;
    task_accessor::set_proxy_trait(proxy);
    task_accessor::isolation(proxy) = no_isolation;
    proxy.slot = affinity;
    proxy.task_and_tag = intptr_t(&real_task) | task_proxy::location_mask;
    slot.spawn(proxy);

    // Emulate the mailbox recipient: it finds the proxy empty, frees it, and the small-object pool
    // reuses the memory, so any later read of the proxy by get_task observes garbage.
    after_pool_claim_hook = [](task_proxy& tp) {
        CHECK(tp.extract_task<task_proxy::mailbox_bit>() == nullptr);
        tp.slot = d1::no_slot;
    };

    execution_data_ext ed{};
    d1::task* t = slot.get_task(ed, no_isolation);
    REQUIRE_MESSAGE(after_pool_claim_hook_invoked, "overloaded task_proxy::extract_task seems not invoked");

    after_pool_claim_hook = nullptr;
    after_pool_claim_hook_invoked = false;
    slot.free_task_pool();

    CHECK(t == &real_task);
    CHECK(ed.affinity_slot == affinity);
}
