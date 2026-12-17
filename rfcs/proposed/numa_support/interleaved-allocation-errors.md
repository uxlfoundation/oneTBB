# Allocate memory interleaved between NUMA nodes: error handling
 
*Note:* This document is a sub-RFC of the [umbrella RFC about improving NUMA
support](README.md) to address the question of error handling
in [interleaved allocation functions](interleaved-allocation.md).

## Returning vs termination

For the allocation function, there is a reasonable fallback path: a `malloc()` call, and there are
reasonable causes of run-time failure, for example hitting a quota on the maximum number of
mappings. Therefore, returning an error is a valid error-handling policy.

For deallocation, there is no reasonable fallback, and passing an invalid address or size to
`munmap()` is serious enough to justify terminating the application. This behavior is consistent
with `free()` and `delete`. Another reason to terminate is that deallocation commonly occurs in a
destructor call path, and C++ destructors are not well suited to handling errors other than by
terminating the application.

CUDA demonstrates an interesting approach to this problem. `cudaFree` returns an error, but their
`deallocate_sync` silently [ignores
it](https://nvidia.github.io/cccl/unstable/cub/environment.html#devices-without-cudamallocasync-support).

Rather than relying on the limited capabilities of `std::terminate_handler`, termination should be
handled in a way that allows customization through a custom assertion handler.

## Classification of errors

Let’s call an error "state-dependent" if it can be recovered from by taking corrective action. For
example, `ENOSPC` returned by `write()` may be recoverable if the underlying condition is
addressed. By contrast, a "logic" error cannot be recovered from by changing the environment. For
example, passing a negative value to a function that requires a nonnegative argument is a logic
error.

## Error returning policy should match existing practices

The common error-handling practice for `operator new` is to throw exceptions or, when explicitly
requested, return `nullptr`. Combining that with the high-level principle that the requirements of
exotic customers should not worsen the quality of life for ordinary customers, we get one function
family that throws exceptions by default and another that returns `nullptr` plus a failure
description when explicitly requested.

## Which exception?

`std::bad_alloc` is a natural choice for an allocation function, but it does not provide the exact
reason for the failure, which may affect how the error should be handled. `std::invalid_argument`
is appropriate when an allocation function receives invalid arguments; these are logic errors.
`std::system_error` is appropriate when a system call or auxiliary memory allocation fails; these
are state-dependent errors. Both exception types can carry a descriptive message, and
`std::system_error` has room for error-code information such as `errno` code.

It is unclear how a precise description of the failure would be used beyond writing logs, so enum
values have no clear advantage over strings for indicating what exactly went wrong. The exception
type distinguishes logic errors from state-dependent errors.

## How to return “what went wrong” string for non-throwing functions

Those strings can be returned in several ways: a) as the only function return value, with the
pointer returned through a separate output parameter; b) as part of a composite return value, for
example `std::pair`; c) through a separate output parameter, while keeping the pointer as the return
value; d) via a separate function that returns the error description.

### Return the error description through an output parameter

For the commonly used `allocate_numa_interleaved` function it's natural to return a pointer as the
return value. It's better for the non-throwing function to be similar. And standard `new` and
`std::allocator<T>::allocate` return a pointer as a single return value. Among options (a), (b), and
(c), option (c) is preferable. However, it requires too many overloads.

`std::nothrow_t` is used to implement an overload of `operator new`. There is no clear advantage or
disadvantage of overloading `allocate_numa_interleaved` vs adding
`allocate_numa_interleaved_nothrow`, because `allocate_numa_interleaved` is not an operator.

Every overload should contain a `bytes` argument. Any combination of the list of NUMA nodes,
`bytes_per_chunk`, and `error_msg` is possible. We may want to put `error_msg` at the end, since
that's an output parameter. Below is a possible set of overloads.
```c++
void *allocate_numa_interleaved_nothrow(size_t bytes,
                                        const std::vector<tbb::numa_node_id>& nodes,
                                        size_t bytes_per_chunk = 0);
void *allocate_numa_interleaved_nothrow(size_t bytes,
                                        const std::vector<tbb::numa_node_id>& nodes,
                                        std::string &error_msg);
void *allocate_numa_interleaved_nothrow(size_t bytes,
                                        const std::vector<tbb::numa_node_id>& nodes,
                                        size_t bytes_per_chunk,
                                        std::string &error_msg);
void *allocate_numa_interleaved_nothrow(size_t bytes, size_t bytes_per_chunk = 0);
void *allocate_numa_interleaved_nothrow(size_t bytes, std::string &error_msg);
void *allocate_numa_interleaved_nothrow(size_t bytes, size_t bytes_per_chunk, std::string &error_msg);
```
The examples below show all 8 argument combinations.
```c++
    size_t obj_size = ...;
    const std::vector<tbb::numa_node_id> nodes = ...;
    size_t bytes_per_chunk = ...;
    std::string error_msg;

    tbb::allocate_numa_interleaved_nothrow(obj_size, nodes, bytes_per_chunk);
    tbb::allocate_numa_interleaved_nothrow(obj_size, nodes, bytes_per_chunk, error_msg);
    tbb::allocate_numa_interleaved_nothrow(obj_size, nodes);
    tbb::allocate_numa_interleaved_nothrow(obj_size, nodes, error_msg);
    tbb::allocate_numa_interleaved_nothrow(obj_size, bytes_per_chunk);
    tbb::allocate_numa_interleaved_nothrow(obj_size, bytes_per_chunk, error_msg);
    tbb::allocate_numa_interleaved_nothrow(obj_size);
    tbb::allocate_numa_interleaved_nothrow(obj_size, error_msg);
```

### Use a separate function that returns the error description

For each `tbb::allocate_numa_interleaved` overload, provide a corresponding
`tbb::allocate_numa_interleaved_nothrow` overload that returns `nullptr` if and only if the
allocation fails. The error description can be retrieved by calling
`error_info tbb::allocate_numa_interleaved_get_last_error() noexcept` function.

The function should return enough information for both online mitigation and offline analysis.
Online mitigation requires a fast way to distinguish a state-dependent error from a logical error.
For offline analysis, a human-readable description can be supplemented with `errno` or
`GetLastError()`. Keeping these values separate allows the description to remain a constant string.

While `std::error_code` is suitable for returning system errors, there are several ways to represent
the reason for an error.

#### Use a custom enum for error classification

```c++
#include <system_error>

enum class error_reason : int {
    no_error,
    invalid_argument,
    system_error
};

struct error_info {
    error_reason    reason;
    // default-constructed unless reason is system_error
    std::error_code system_error_code;
    const char     *what;
};
```

`reason` identifies the source of the error and corresponds to the exception type that the throwing
allocation function would throw. `system_error_code` contains either errno/result status or the
value returned by `GetLastError()` for a failed system call. `what` contains a human-readable
description of the error.

#### Encode error classification to existing error category types

Alternatively, `reason` could be represented by a `std::error_category` associated with a
`std::error_code`.

```c++
#include <system_error>

struct error_info {
    std::error_code system_error_code;
    const char     *what;
};
```
In this approach, an `std::error_code` whose category is `generic_category` represents a logical
error, while one whose category is `system_category` represents a state-dependent error. To work
around the singleton issue, `std::error_code` should be created in a public header rather than
inside the TBB library.

#### Use a new error category to classify errors

`<system_error>` provides a rich set of error-classification facilities. A more advanced approach
is to use `std::error_condition` for this purpose, as described by [Boost
community](https://www.boost.org/doc/libs/latest/libs/system/doc/html/system.html#usage_defining_library_specific_error_conditions).

An advantage of this approach is that several Boost projects use it. Disadvantages include the
requirement to implement an error category as a singleton, return a `std::string` from
`std::error_category::message()`, and write a substantial amount of boilerplate code.

* * *

Of these options, encoding the classification using existing error category types seems preferable
because it is lightweight enough and supports all currently required functionality. However,
extending it requires adding a new error category.

The error description is stored per thread. Successful allocation calls and calls to the getter do
not modify it. The values remain valid and unchanged until the next failed call to
`allocate_numa_interleaved_nothrow` in the same thread, or until that thread terminates. The user
must not modify or free the returned string. Before the first failed call to
`allocate_numa_interleaved_nothrow` in a thread, `reason` is `no_error` and the stored
`std::error_code` has its default value.

The semantics of `tbb::allocate_numa_interleaved_get_last_error()` are similar to those of Windows'
`GetLastError()`, so they should be familiar to users.

We return both the error reason and the system error code because handling state-dependent errors
may require knowing exactly what went wrong. In common cases, such as logging an error before
terminating or falling back to another allocation method, `what` provides a convenient description
for logging. Unlike `GetLastError`/`FormatMessage` pair, the human-readable description is returned
immediately. This makes it possible to provide a single description that reflects both the error
reason and the system error code (This is a quality-of-implementation feature and may not be
available when handling an out-of-memory condition.).

## Implementation notes

Based on the analysis above, `allocate_numa_interleaved` should throw `std::invalid_argument` when
its arguments are invalid (for example, if bytes is zero or bytes_per_chunk is not a multiple of
the page size), and `std::system_error` when an underlying syscall fails. Both exceptions contain a
string describing the error.

On error, `allocate_numa_interleaved_nothrow` never throws and returns `nullptr`. The error
description can be retrieved as described in the "Use a separate function that returns the error
description" section.

`deallocate_numa_interleaved` uses `__TBB_ASSERT_RELEASE` to report an error.

TBB has 3 modes of exception support: default, terminate_on_exception enabled, and library build
with `TBB_USE_EXCEPTIONS=0` (the latter is currently unsupported). For the throwing overloads,
failures that would normally throw must trigger termination in the latter two configurations. There
is no need to turn them into non-throwing functions. The non-throwing overloads are not affected by
changes in exception support and return `nullptr` on failure in all 3 configurations.

Following the "best-effort" principle, the absence of NUMA-supporting libraries is not treated as
an error, non-interleaved memory is silently returned instead.

`throw` generates a lot of code, so it should not be used in the functions inlined to user code
without strong justification.
