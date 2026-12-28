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

// Only the Bazel build uses this file. It links tbbmalloc.dll from the object files of the static library. In that
// configuration, tbbmalloc.cpp has no DllMain and does not keep the library loaded.

#include "tbbmalloc_internal_api.h"

#include <windows.h>

extern "C" BOOL WINAPI DllMain(HINSTANCE hInst, DWORD callReason, LPVOID /*lpvReserved*/)
{
    if (callReason == DLL_PROCESS_ATTACH)
    {
        // Keep the library loaded, because its memory is not released on unload.
        HMODULE lib;
        GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                          reinterpret_cast<LPCTSTR>(hInst), &lib);
    }
    else if (callReason == DLL_THREAD_DETACH)
    {
        // Release the memory that the allocator caches for this thread.
        __TBB_mallocThreadShutdownNotification();
    }
    return TRUE;
}
