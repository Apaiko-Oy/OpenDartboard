#pragma once

// turnaus#2094: the calling thread, and only it, put at the lowest priority the system gives
// an ordinary program -- so work a board does in the background (the black-and-white check of
// its calibration) takes a core only when scoring is not asking for it. Every other thread
// of the process keeps its priority.
//
// Linux: a thread is a task with its own nice value, so setpriority on the thread's own id
// moves that thread alone, to 19. Lowering it needs no privilege. Windows: the thread's
// priority within its process, to THREAD_PRIORITY_IDLE (<windows.h> is force-included on
// MSVC through od_platform_first.hpp). Anywhere else nothing is changed and false says so.

#ifdef _WIN32
#include <windows.h>
#elif defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace background_priority
{
    /** True where the calling thread's priority was lowered. */
    inline bool lowerThisThread()
    {
#ifdef _WIN32
        return ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_IDLE) != 0;
#elif defined(__linux__)
        return ::setpriority(PRIO_PROCESS, (id_t)::syscall(SYS_gettid), 19) == 0;
#else
        return false;
#endif
    }
}
