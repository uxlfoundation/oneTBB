/*
   Copyright (c) 2023 Intel Corporation
   Copyright (c) 2026 UXL Foundation Contributors

   SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

#ifndef __TCM_CONFIG_HEADER
#define __TCM_CONFIG_HEADER

#if __clang__
// According to Clang documentation, version can be vendor specific
#define __TCM_CLANG_VERSION (__clang_major__ * 10000 + __clang_minor__ * 100 + __clang_patchlevel__)
#endif

#ifndef TCM_USE_ASSERT
#define TCM_USE_ASSERT TCM_DEBUG
#endif

#if _MSC_VER && !__INTEL_COMPILER
#define __TCM_SUPPRESS_WARNING_PUSH __pragma(warning(push))
#define __TCM_SUPPRESS_WARNING(w) __pragma(warning(disable : w))
#define __TCM_SUPPRESS_WARNING_POP __pragma(warning(pop))
#define __TCM_SUPPRESS_WARNING_WITH_PUSH(w)                             \
    __TCM_SUPPRESS_WARNING_PUSH __TCM_SUPPRESS_WARNING(w)
#else
#define __TCM_SUPPRESS_WARNING_PUSH
#define __TCM_SUPPRESS_WARNING(w)
#define __TCM_SUPPRESS_WARNING_POP
#define __TCM_SUPPRESS_WARNING_WITH_PUSH(w)
#endif

#define __TCM_STD_HARDWARE_INTERFERENCE_SIZES_PRESENT                   \
    (__INTEL_LLVM_COMPILER > 20240200 || __TCM_CLANG_VERSION > 140006)

#endif  // __TCM_CONFIG_HEADER
