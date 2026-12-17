/*
    Copyright (c) 2005-2023 Intel Corporation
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

#if __INTEL_COMPILER && _MSC_VER
#pragma warning(disable : 2586) // decorated name length exceeded, name was truncated
#endif

#define TBB_DEFINE_STD_HASH_SPECIALIZATIONS 1
#include <tbb/concurrent_unordered_map.h>
#include "common/concurrent_unordered_common.h"

//! \file test_concurrent_unordered_map.cpp
//! \brief Test for [containers.concurrent_unordered_map containers.concurrent_unordered_multimap] specifications

template <typename... Args>
struct AllowMultimapping<tbb::concurrent_unordered_multimap<Args...>> : std::true_type {};

template <typename Key, typename Mapped>
using MyAllocator = LocalCountingAllocator<std::allocator<std::pair<const Key, Mapped>>>;

using move_support_tests::FooWithAssign;

using map_type = tbb::concurrent_unordered_map<int, int, std::hash<int>, std::equal_to<int>, MyAllocator<int, int>>;
using multimap_type = tbb::concurrent_unordered_multimap<int, int, std::hash<int>, std::equal_to<int>, MyAllocator<int, int>>;
using degenerate_map_type = tbb::concurrent_unordered_map<int, int, degenerate_hash<int>, std::equal_to<int>, MyAllocator<int, int>>;
using degenerate_multimap_type = tbb::concurrent_unordered_multimap<int, int, degenerate_hash<int>, std::equal_to<int>, MyAllocator<int, int>>;

using checked_map_type = tbb::concurrent_unordered_map<int, CheckType<int>, std::hash<int>, std::equal_to<int>, MyAllocator<int, CheckType<int>>>;
using checked_multimap_type = tbb::concurrent_unordered_multimap<int, CheckType<int>, std::hash<int>, std::equal_to<int>, MyAllocator<int, CheckType<int>>>;
using checked_state_map_type = tbb::concurrent_unordered_map<intptr_t, FooWithAssign, std::hash<intptr_t>,
                                                             std::equal_to<intptr_t>, MyAllocator<intptr_t, FooWithAssign>>;
using checked_state_multimap_type = tbb::concurrent_unordered_multimap<intptr_t, FooWithAssign, std::hash<intptr_t>,
                                                                       std::equal_to<intptr_t>, MyAllocator<intptr_t, FooWithAssign>>;

struct CumapTraits : UnorderedMoveTraitsBase {
    template <typename T, typename Allocator>
    using container_type = tbb::concurrent_unordered_map<T, T, std::hash<T>, std::equal_to<T>, Allocator>;

    template <typename T>
    using container_value_type = std::pair<const T, T>;

    using init_iterator_type = move_support_tests::FooPairIterator;
}; // struct CumapTraits

struct CumultimapTraits : UnorderedMoveTraitsBase {
    template <typename T, typename Allocator>
    using container_type = tbb::concurrent_unordered_multimap<T, T, std::hash<T>, std::equal_to<T>, Allocator>;

    template <typename T>
    using container_value_type = std::pair<const T, T>;

    using init_iterator_type = move_support_tests::FooPairIterator;
}; // struct CumultimapTraits

template <>
struct SpecialTests<map_type> {
    static void Test() {
        SpecialMapTests<map_type>();
    }
};

template <>
struct SpecialTests<multimap_type> {
    static void Test() {
        SpecialMultiMapTests<multimap_type>();
    }
};

struct UnorderedMapTypesTester {
    template <template <typename...> class GeneralTableType, typename Key, typename Mapped>
    using table_type = GeneralTableType<Key, Mapped, std::hash<Key>, utils::IsEqual>;

    template <bool DefCtorPresent, typename ValueType>
    void check( const std::list<ValueType>& lst ) {
        using key_type = typename std::remove_const<typename ValueType::first_type>::type;
        using mapped_type = typename ValueType::second_type;

        TypeTester<DefCtorPresent, table_type<tbb::concurrent_unordered_map, key_type, mapped_type>>(lst);
        TypeTester<DefCtorPresent, table_type<tbb::concurrent_unordered_multimap, key_type, mapped_type>>(lst);
    }
}; // struct UnorderedMapTypesTester

void test_specific_types() {
    test_map_specific_types<UnorderedMapTypesTester>();

    // Regression test for a problem with excessive requirements of emplace()
    test_emplace_insert<tbb::concurrent_unordered_map<int*, test::unique_ptr<int>>, std::false_type>
                       (new int, new int);
    test_emplace_insert<tbb::concurrent_unordered_multimap<int*, test::unique_ptr<int>>, std::false_type>
                       (new int, new int);
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("basic test for concurrent_unordered_map with degenerate hash") {
    test_basic<degenerate_map_type>();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("basic test for concurrent_unordered_multimap with degenerate hash") {
    test_basic<degenerate_multimap_type>();
}

//! \brief \ref resource_usage
TEST_CASE("basic test for concurrent_unordered_map with elements ctor and dtor check") {
    Checker<checked_map_type::mapped_type> checker;
    test_basic<checked_map_type>();
}

//! \brief \ref resource_usage
TEST_CASE("basic test for concurrent_unordered_multimap with elements ctor and dtor check") {
    Checker<checked_multimap_type::mapped_type> checker;
    test_basic<checked_multimap_type>();
}

//! \brief \ref resource_usage
TEST_CASE("basic test for concurrent_unordered_map with elements state check") {
    test_basic<checked_state_map_type, /*CheckState = */std::true_type>();
}

//! \brief \ref resource_usage
TEST_CASE("basic test for concurrent_unordered_multimap with elements state check") {
    test_basic<checked_state_multimap_type, /*CheckState = */std::true_type>();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("multithreading support in concurrent_unordered_map with degenerate hash") {
    test_concurrent<degenerate_map_type>();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("multithreading support in concurrent_unordered_multimap with degenerate hash") {
    test_concurrent<degenerate_multimap_type>();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("multithreading support in concurrent_unordered_multimap no unique keys") {
    test_concurrent<multimap_type>(true);
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("multithreading support in concurrent_unordered_multimap with degenerate hash and no unique keys") {
    test_concurrent<degenerate_multimap_type>(true);
}

//! \brief \ref resource_usage
TEST_CASE("multithreading support in concurrent_unordered_map with elements ctor and dtor check") {
    Checker<checked_map_type::mapped_type> checker;
    test_concurrent<checked_map_type>();
}

//! \brief \ref resource_usage
TEST_CASE("multithreading support in concurrent_unordered_multimap with elements ctor and dtor check") {
    Checker<checked_multimap_type::mapped_type> checker;
    test_concurrent<checked_multimap_type>();
}

//! \brief \ref resource_usage
TEST_CASE("multithreading support in concurrent_unordered_map with elements state check") {
    test_concurrent<checked_state_map_type>();
}

//! \brief \ref resource_usage
TEST_CASE("multithreading support in concurrent_unordered_multimap with elements state check") {
    test_concurrent<checked_state_multimap_type>();
}

//! \brief \ref interface \ref error_guessing
TEST_CASE("range based for support in concurrent_unordered_map") {
    test_range_based_for_support<map_type>();
}

//! \brief \ref interface \ref error_guessing
TEST_CASE("range based for support in concurrent_unordered_multimap") {
    test_range_based_for_support<multimap_type>();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("merge and concurrent merge in concurrent_unordered_map with degenerative hash") {
    node_handling_tests::test_merge<map_type, degenerate_multimap_type>(1000);
}

//! \brief \ref regression
TEST_CASE("concurrent_unordered map/multimap with specific key/mapped types") {
    test_specific_types();
}

//! \brief \ref error_guessing
TEST_CASE("concurrent_unordered_map::swap with not always equal allocator") {
    using not_always_equal_alloc_map_type = tbb::concurrent_unordered_map<int, int, std::hash<int>, std::equal_to<int>,
                                                                          NotAlwaysEqualAllocator<std::pair<const int, int>>>;
    test_swap_not_always_equal_allocator<not_always_equal_alloc_map_type>();
}

//! \brief \ref error_guessing
TEST_CASE("concurrent_unordered_multimap::swap with not always equal allocator") {
    using not_always_equal_alloc_mmap_type = tbb::concurrent_unordered_multimap<int, int, std::hash<int>, std::equal_to<int>,
                                                                                NotAlwaysEqualAllocator<std::pair<const int, int>>>;
    test_swap_not_always_equal_allocator<not_always_equal_alloc_mmap_type>();
}

#if TBB_USE_EXCEPTIONS
//! \brief \ref error_guessing
TEST_CASE("concurrent_unordered_map throwing copy constructor") {
    using exception_map_type = tbb::concurrent_unordered_map<ThrowOnCopy, ThrowOnCopy>;
    test_exception_on_copy_ctor<exception_map_type>();
}

//! \brief \ref error_guessing
TEST_CASE("concurrent_unordered_multimap throwing copy constructor") {
    using exception_mmap_type = tbb::concurrent_unordered_multimap<ThrowOnCopy, ThrowOnCopy>;
    test_exception_on_copy_ctor<exception_mmap_type>();
}

//! \brief \ref error_guessing
TEST_CASE("concurrent_unordered_map whitebox throwing copy constructor") {
    using allocator_type = StaticSharedCountingAllocator<std::allocator<std::pair<const int, int>>>;
    using exception_mmap_type = tbb::concurrent_unordered_map<int, int, std::hash<int>, std::equal_to<int>, allocator_type>;

    exception_mmap_type map;
    for (int i = 0; i < 10; ++i) {
        map.insert(std::pair<const int, int>(i, 42));
    }

    allocator_type::set_limits(1);
    REQUIRE_THROWS_AS( [&] {
        exception_mmap_type map1(map);
        utils::suppress_unused_warning(map1);
    }(), const std::bad_alloc);
}

#endif // TBB_USE_EXCEPTIONS

// TODO: add test_scoped_allocator support with broken macro

#if __TBB_CPP20_CONCEPTS_PRESENT
//! \brief \ref error_guessing
TEST_CASE("container_range concept for concurrent_unordered_map ranges") {
    static_assert(test_concepts::container_range<typename tbb::concurrent_unordered_map<int, int>::range_type>);
    static_assert(test_concepts::container_range<typename tbb::concurrent_unordered_map<int, int>::const_range_type>);
}

//! \brief \ref error_guessing
TEST_CASE("container_range concept for concurrent_unordered_multimap ranges") {
    static_assert(test_concepts::container_range<typename tbb::concurrent_unordered_multimap<int, int>::range_type>);
    static_assert(test_concepts::container_range<typename tbb::concurrent_unordered_multimap<int, int>::const_range_type>);
}
#endif // __TBB_CPP20_CONCEPTS_PRESENT

namespace try_emplace_tests {

// Counts how its objects are constructed, to check what try_emplace constructs
struct counted_key {
    static std::atomic<int> from_int;
    static std::atomic<int> copied;
    static std::atomic<int> moved;

    static void reset() {
        from_int = 0;
        copied = 0;
        moved = 0;
    }

    static int constructed() { return from_int + copied + moved; }

    explicit counted_key( int v ) : value(v) { ++from_int; }
    counted_key( const counted_key& other ) : value(other.value) { ++copied; }
    counted_key( counted_key&& other ) : value(other.value) {
        other.value = -1;
        ++moved;
    }

    int value;
}; // struct counted_key

std::atomic<int> counted_key::from_int{0};
std::atomic<int> counted_key::copied{0};
std::atomic<int> counted_key::moved{0};

struct counted_mapped {
    static std::atomic<int> constructed;

    counted_mapped() : value(0) { ++constructed; }
    counted_mapped( int v ) : value(v) { ++constructed; }
    counted_mapped( int v1, int v2 ) : value(v1 + v2) { ++constructed; }

    int value;
}; // struct counted_mapped

std::atomic<int> counted_mapped::constructed{0};

struct key_equality {
    using is_transparent = void;

    bool operator()( const counted_key& lhs, const counted_key& rhs ) const { return lhs.value == rhs.value; }
    bool operator()( const counted_key& lhs, int rhs ) const { return lhs.value == rhs; }
    bool operator()( int lhs, const counted_key& rhs ) const { return lhs == rhs.value; }
}; // struct key_equality

struct key_hash {
    std::size_t operator()( const counted_key& key ) const { return std::hash<int>()(key.value); }
}; // struct key_hash

struct transparent_key_hash {
    using transparent_key_equal = key_equality;

    std::size_t operator()( const counted_key& key ) const { return std::hash<int>()(key.value); }
    std::size_t operator()( int key ) const { return std::hash<int>()(key); }
}; // struct transparent_key_hash

using counted_map_type = tbb::concurrent_unordered_map<counted_key, counted_mapped, key_hash, key_equality>;
using transparent_map_type = tbb::concurrent_unordered_map<counted_key, counted_mapped, transparent_key_hash>;

template <typename Map>
void test_key_type_overloads() {
    Map map;
    counted_mapped::constructed = 0;

    // Lvalue key, not in the container
    counted_key lvalue_key(1);
    counted_key::reset();
    auto result = map.try_emplace(lvalue_key, 10, 5);
    REQUIRE_MESSAGE(result.second, "try_emplace should insert a key that is not in the container");
    REQUIRE_MESSAGE(result.first->first.value == 1, "Incorrect key in the inserted element");
    REQUIRE_MESSAGE(result.first->second.value == 15, "The mapped object should be constructed from the arguments");
    REQUIRE_MESSAGE((counted_key::copied == 1 && counted_key::constructed() == 1), "The key should be copied once");
    REQUIRE_MESSAGE(counted_mapped::constructed == 1, "The mapped object should be constructed once");

    // Lvalue key, already in the container
    counted_key::reset();
    auto existing = map.try_emplace(lvalue_key, 20);
    REQUIRE_MESSAGE(!existing.second, "try_emplace should not insert a key that is in the container");
    REQUIRE_MESSAGE(existing.first == result.first, "try_emplace should return the iterator to the existing element");
    REQUIRE_MESSAGE(existing.first->second.value == 15, "The existing element should not be changed");
    REQUIRE_MESSAGE(counted_key::constructed() == 0, "No key should be constructed if the key is in the container");
    REQUIRE_MESSAGE(counted_mapped::constructed == 1,
                    "No mapped object should be constructed if the key is in the container");

    // Rvalue key, not in the container
    counted_key rvalue_key(2);
    counted_key::reset();
    result = map.try_emplace(std::move(rvalue_key));
    REQUIRE_MESSAGE(result.second, "try_emplace should insert a key that is not in the container");
    REQUIRE_MESSAGE(result.first->first.value == 2, "Incorrect key in the inserted element");
    REQUIRE_MESSAGE(result.first->second.value == 0, "The mapped object should be value initialized");
    REQUIRE_MESSAGE((counted_key::moved == 1 && counted_key::constructed() == 1), "The key should be moved once");

    // Rvalue key, already in the container
    counted_key same_key(2);
    counted_key::reset();
    existing = map.try_emplace(std::move(same_key), 20);
    REQUIRE_MESSAGE(!existing.second, "try_emplace should not insert a key that is in the container");
    REQUIRE_MESSAGE(existing.first == result.first, "try_emplace should return the iterator to the existing element");
    REQUIRE_MESSAGE(same_key.value == 2, "The key should not be moved from if it is in the container");
    REQUIRE_MESSAGE(counted_key::constructed() == 0, "No key should be constructed if the key is in the container");
    REQUIRE_MESSAGE(counted_mapped::constructed == 2,
                    "No mapped object should be constructed if the key is in the container");

    REQUIRE_MESSAGE(map.size() == 2, "Incorrect number of elements");
}

void test_heterogeneous_overload() {
    transparent_map_type map;
    counted_key::reset();
    counted_mapped::constructed = 0;

    auto result = map.try_emplace(1, 10);
    REQUIRE_MESSAGE(result.second, "try_emplace should insert a key that is not in the container");
    REQUIRE_MESSAGE(result.first->first.value == 1, "Incorrect key in the inserted element");
    REQUIRE_MESSAGE(result.first->second.value == 10, "The mapped object should be constructed from the arguments");
    REQUIRE_MESSAGE((counted_key::from_int == 1 && counted_key::constructed() == 1),
                    "The key should be constructed once from the heterogeneous key");

    auto existing = map.try_emplace(1, 20);
    REQUIRE_MESSAGE(!existing.second, "try_emplace should not insert a key that is in the container");
    REQUIRE_MESSAGE(existing.first == result.first, "try_emplace should return the iterator to the existing element");
    REQUIRE_MESSAGE(existing.first->second.value == 10, "The existing element should not be changed");
    REQUIRE_MESSAGE(counted_key::constructed() == 1, "No key should be constructed if the key is in the container");
    REQUIRE_MESSAGE(counted_mapped::constructed == 1,
                    "No mapped object should be constructed if the key is in the container");

    REQUIRE_MESSAGE(map.find(1) == result.first, "The element should be found by the heterogeneous key");
    REQUIRE_MESSAGE(map.size() == 1, "Incorrect number of elements");
}

void test_concurrent_try_emplace() {
    const int num_threads = int(utils::get_platform_max_threads());
    const int num_keys = 10000;

    transparent_map_type map;
    std::atomic<int> inserted{0};

    utils::NativeParallelFor(num_threads, [&]( int thread ) {
        for (int i = 0; i < num_keys; ++i) {
            // Every thread inserts every key, with the key type or with the heterogeneous one
            auto result = (thread % 2 == 0) ? map.try_emplace(i, thread) : map.try_emplace(counted_key(i), thread);
            if (result.second) {
                ++inserted;
                REQUIRE_MESSAGE(result.first->second.value == thread,
                                "The inserted element should hold this thread's value");
            }
            REQUIRE_MESSAGE(result.first->first.value == i,
                            "try_emplace should return the iterator to the element with the key");
        }
    });

    REQUIRE_MESSAGE(inserted == num_keys, "Each key should be inserted by exactly one thread");
    REQUIRE_MESSAGE(map.size() == std::size_t(num_keys), "Incorrect number of elements");
    for (int i = 0; i < num_keys; ++i) {
        REQUIRE_MESSAGE(map.count(i) == 1, "Each key should be in the container once");
    }
}

} // namespace try_emplace_tests

//! \brief \ref interface \ref error_guessing
TEST_CASE("concurrent_unordered_map::try_emplace") {
    try_emplace_tests::test_key_type_overloads<try_emplace_tests::counted_map_type>();
    try_emplace_tests::test_key_type_overloads<try_emplace_tests::transparent_map_type>();
}

//! \brief \ref interface \ref error_guessing
TEST_CASE("concurrent_unordered_map::try_emplace with a heterogeneous key") {
    try_emplace_tests::test_heterogeneous_overload();
}

//! \brief \ref stress \ref error_guessing
TEST_CASE("concurrent_unordered_map::try_emplace from several threads") {
    try_emplace_tests::test_concurrent_try_emplace();
}

//! \brief \ref regression
TEST_CASE("reserve(0) issue regression test") {
    test_reserve_regression<oneapi::tbb::concurrent_unordered_map<int, int>>();
    test_reserve_regression<oneapi::tbb::concurrent_unordered_multimap<int, int>>();
}
