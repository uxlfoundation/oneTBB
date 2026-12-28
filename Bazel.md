# Bazel* build support

The main build system of oneTBB is CMake*.
[Bazel*](https://bazel.build/) support is community-based.
The Bazel configuration may not include recommended compiler and/or linker flags used in the official CMake configuration.

---
**NOTE**

Bazel is not recommended for use by oneTBB maintainers. Thus, it is not used internally. 

---


The Bazel oneTBB build is currently only intended for a subset of oneTBB that suffices restricted use cases.
Pull requests to improve the Bazel build experience are welcome.

The standard Bazel approach to handling third-party libraries is static linking. It is the best practice within the Bazel ecosystem.

## Using oneTBB as a dependency

### Traditional WORKSPACE approach

This example demonstrates how to use oneTBB as a dependency within a Bazel project.

The following file structure is assumed:

```
example
├── .bazelrc
├── BUILD.bazel
├── main.cpp
└── WORKSPACE.bazel
```

_WORKSPACE.bazel_:
```python
load("@platforms//tools/build_defs/repo:git.bzl", "git_repository")

git_repository(
    name = "oneTBB",
    branch = "master",
    remote = "https://github.com/uxlfoundation/oneTBB/",
)
```

In the *WORKSPACE* file, the oneTBB GitHub* repository is fetched. 

_BUILD.bazel_:

```python
cc_binary(
    name = "Demo",
    srcs = ["main.cpp"],
    deps = ["@oneTBB//:tbb"],
)
```

The *BUILD* file defines a binary named `Demo` that has a dependency to oneTBB.

_main.cpp_:

```c++
#include "oneapi/tbb/version.h"

#include <iostream>

int main() {
    std::cout << "Hello from oneTBB "
              << TBB_VERSION_MAJOR << "."
              << TBB_VERSION_MINOR << "."
              << TBB_VERSION_PATCH
              << "!" << std::endl;

    return 0;
}
```

The expected output of this program is the current version of oneTBB.

Switch to the folder with the files created earlier and run the binary with `bazel run //:Demo`.

### Bzlmod

If you use Bzlmod, you can fetch oneTBB with the [Bazel Central Registry](https://registry.bazel.build/).

Add the following line to your `MODULE.bazel` file:

```bazel
bazel_dep(name = "onetbb", version = "2023.3.0")
```

### Shared libraries

The targets `tbb`, `tbbmalloc`, and `tbbmalloc_proxy` are static libraries. The targets `tbb_shared`,
`tbbmalloc_shared`, and `tbbmalloc_proxy_shared` are the corresponding shared libraries.

To link a shared library, add it to `dynamic_deps` and keep the static library in `deps`:

```python
cc_binary(
    name = "Demo",
    srcs = ["main.cpp"],
    dynamic_deps = ["@onetbb//:tbb_shared"],
    deps = ["@onetbb//:tbb"],
)
```

If several shared libraries in a process use oneTBB, add `tbb_shared` to the `dynamic_deps` of each of them, so that
they share one task scheduler.

If you use `tbbmalloc_proxy_shared`, also add `tbbmalloc_shared` to `dynamic_deps`. With Microsoft Visual C++*, the
header `oneapi/tbb/tbbmalloc_proxy.h` requests the import library of the CMake build, which Bazel does not provide.
Add `linkopts = ["/NODEFAULTLIB:tbbmalloc_proxy.lib"]` to targets that include this header.

## Build oneTBB using Bazel

Run ```bazel build //...``` in the oneTBB root directory.

The Bazel targets follow the static configuration of the CMake build (`BUILD_SHARED_LIBS=OFF`).
The shared libraries contain the same object files. Compared with the shared libraries of the CMake build, they have
these limitations:

- They do not load `tbbmalloc`, `tbbbind`, or TCM at run time. See
  [Effects on the Build Configuration](cmake/README.md#effects-on-the-build-configuration).
- On macOS*, do not unload `tbbmalloc_shared` while threads that used it are running. The process crashes when such a
  thread exits.

On Windows* OS, the static library `tbbmalloc` does not release the memory that it caches for a thread when the thread
exits, as in the CMake build. Use `tbbmalloc_shared` in programs that create many threads.

## Compiler support

On x86_64, the Bazel build uses the compiler flags `-mrtm` and `-mwaitpkg`, except with Microsoft Visual C++*.
The `-mwaitpkg` flag is supported by the GNU* Compiler Collection (GCC) version 9.3, Clang* 12, and newer versions of those tools.


---
**NOTE**

To use the Bazel build with earlier versions of GCC, remove `-mwaitpkg` flag as it leads to errors during compilation.

---
