// Android's bionic has no <execinfo.h> before API 33: backtrace() and backtrace_symbols_fd() on the unwinder
// (gta-sa-recomp's Android adaptation of the Linux port)
#ifndef GTASA_ANDROID_EXECINFO_H
#define GTASA_ANDROID_EXECINFO_H
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <unwind.h>

struct GtasaBacktraceState { void **current; void **end; };

static inline _Unwind_Reason_Code gtasaBacktraceStep(struct _Unwind_Context *context, void *arg)
{
    struct GtasaBacktraceState *state = (struct GtasaBacktraceState *)arg;
    uintptr_t pc = _Unwind_GetIP(context);
    if (pc) {
        if (state->current == state->end)
            return _URC_END_OF_STACK;
        *state->current++ = (void *)pc;
    }
    return _URC_NO_REASON;
}

static inline int backtrace(void **buffer, int size)
{
    struct GtasaBacktraceState state = { buffer, buffer + size };
    _Unwind_Backtrace(gtasaBacktraceStep, &state);
    return (int)(state.current - buffer);
}

static inline void backtrace_symbols_fd(void *const *buffer, int size, int fd)
{
    for (int i = 0; i < size; i++) {
        Dl_info info;
        char line[512];
        int length;
        if (dladdr(buffer[i], &info) && info.dli_sname)
            length = snprintf(line, sizeof line, "%s(%s+0x%lx) [%p]\n", info.dli_fname ? info.dli_fname : "?", info.dli_sname,
                              (unsigned long)((char *)buffer[i] - (char *)info.dli_saddr), buffer[i]);
        else
            length = snprintf(line, sizeof line, "%s(+0x%lx) [%p]\n", info.dli_fname ? info.dli_fname : "?",
                              info.dli_fbase ? (unsigned long)((char *)buffer[i] - (char *)info.dli_fbase) : 0ul, buffer[i]);
        if (length > 0 && write(fd, line, (size_t)length) < 0) {
        }
    }
}
#endif
