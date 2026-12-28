# Bazel* build support

The main build system of oneTBB is CMake*.
[Bazel*](https://bazel.build/) support is community-based.
The Bazel configuration may not include recommended compiler and/or linker flags used in the official CMake configuration.
See [Comparison with the CMake build](#comparison-with-the-cmake-build).

---
**NOTE**

Bazel is not recommended for use by oneTBB maintainers. Thus, it is not used internally. 

---


The Bazel oneTBB build is currently only intended for a subset of oneTBB that suffices restricted use cases.
Pull requests to improve the Bazel build experience are welcome.

The standard Bazel approach to handling third-party libraries is static linking. It is the best practice within the Bazel ecosystem.

## Using oneTBB as a dependency

This example demonstrates how to use oneTBB as a dependency within a Bazel project.

The following file structure is assumed:

```
example
├── .bazelrc
├── BUILD.bazel
├── main.cpp
└── MODULE.bazel
```

_MODULE.bazel_:

```python
bazel_dep(name = "onetbb", version = "2023.3.0")
bazel_dep(name = "rules_cc", version = "0.2.31")
```

The *MODULE* file fetches oneTBB from the [Bazel Central Registry](https://registry.bazel.build/).

_.bazelrc_:

```
build -c opt
```

By default, Bazel does not optimize. It compiles oneTBB together with your project, so this option also applies to
oneTBB. Without it, oneTBB is several times slower.

_BUILD.bazel_:

```python
load("@rules_cc//cc:defs.bzl", "cc_binary")

cc_binary(
    name = "Demo",
    srcs = ["main.cpp"],
    deps = ["@onetbb//:tbb"],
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

### Shared libraries

The targets `tbb`, `tbbmalloc`, and `tbbmalloc_proxy` are static libraries. In versions after 2023.3.0, there are also
shared libraries with the file names of the CMake build:

| Target | Linux* OS | macOS* | Windows* OS |
|---|---|---|---|
| `tbb_shared` | `libtbb.so.12` | `libtbb.12.dylib` | `tbb12.dll` |
| `tbbmalloc_shared` | `libtbbmalloc.so.2` | `libtbbmalloc.2.dylib` | `tbbmalloc.dll` |
| `tbbmalloc_proxy_shared` | `libtbbmalloc_proxy.so.2` | `libtbbmalloc_proxy.2.dylib` | `tbbmalloc_proxy.dll` |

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

Run ```bazel build -c opt //...``` in the oneTBB root directory to build the libraries, and ```bazel test //...``` to
run the tests. With `-c dbg`, the libraries and the targets that use them are compiled with `TBB_USE_DEBUG`.

## Comparison with the CMake build

The Bazel targets follow the static configuration of the CMake build (`BUILD_SHARED_LIBS=OFF`). They use the same
sources, definitions, and oneTBB-specific compiler and linker flags, except for flags that only affect warnings. The
shared libraries contain the object files of the static libraries.

The binaries still differ, because each build system adds its own default flags:

| | CMake (`Release`) | Bazel (`-c opt`) |
|---|---|---|
| C++ standard | C++11 | C++17 |
| Optimization with GCC and Clang* | `-O3` | `-O2` |
| `-fno-omit-frame-pointer` with GCC and Clang | No | Yes |
| `-ffunction-sections` and `-fdata-sections` with GCC and Clang | No | Yes |
| Link-time optimization | Shared libraries | No |
| `tbbbind` libraries | Shared libraries, if HWLOC is available | No |
| Names of the debug libraries | With the suffix `_debug` | Same as the release libraries |
| Version information in the DLLs for Windows* OS | Yes | No |
| Version in the shared libraries for macOS* | Binary version of oneTBB | `0.0.0` |

Both builds export the same functions. A program that is linked with the shared libraries of one build also runs with
those of the other build.

In micro-benchmarks with GCC 13 on Linux* OS (x86_64), the task scheduler was equally fast in both builds. `tbbmalloc`
was up to 10% slower in the Bazel build, and `--copt=-O3` closed this gap. Without `-c opt`, the Bazel build was 4 to 8
times slower.

To check that the build files match, compare the object files. With the following options, GCC 13 on Linux OS (x86_64)
creates the same object files in `libtbb.pic.a` and `libtbbmalloc.pic.a` as in the static `Release` configuration of the
CMake build:

```
bazel build -c opt --copt=-O3 --cxxopt=-std=c++11 --copt=-fomit-frame-pointer --copt=-fno-function-sections \
    --copt=-fno-data-sections //:tbb //:tbbmalloc
```

Because the Bazel targets follow the static configuration, they have these limitations:

- The shared libraries do not load `tbbmalloc`, `tbbbind`, or TCM at run time. See
  [Effects on the Build Configuration](cmake/README.md#effects-on-the-build-configuration).
- On macOS, do not unload `tbbmalloc_shared` while threads that used it are running. The process crashes when such a
  thread exits.
- On Windows OS, the static library `tbbmalloc` does not release the memory that it caches for a thread when the thread
  exits, as in the CMake build. Use `tbbmalloc_shared` in programs that create many threads.

## Compiler support

On x86_64, the Bazel build uses the compiler flags `-mrtm` and `-mwaitpkg`, except with Microsoft Visual C++*.
The `-mwaitpkg` flag is supported by the GNU* Compiler Collection (GCC) version 9.3, Clang* 12, and newer versions of those tools.

On Windows* OS, the Bazel build sets `_WIN32_WINNT` to `0x0A00`, which is also the value in the CMake build. The Bazel
toolchain would set Windows 7, and all worker threads would get a stack of 1 MB.


---
**NOTE**

To use the Bazel build with earlier versions of GCC, remove `-mwaitpkg` flag as it leads to errors during compilation.

---
