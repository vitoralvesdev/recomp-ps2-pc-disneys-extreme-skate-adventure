// The recompiled game switches its threads with C++ exceptions, thousands of times a second. To unwind each frame,
// libunwind asks dl_iterate_phdr for the module that holds it, and Android answers by walking every library loaded in
// the process: about half of the game thread, measured with simpleperf. Nearly all those frames are in this library,
// so it is offered first. The linker is told to route the calls here (--wrap, cmake/platform/android.cmake).
#include <link.h>

#include <cstddef>

extern "C" int __real_dl_iterate_phdr(int (*callback)(dl_phdr_info*, size_t, void*), void* data);

namespace {
struct Own {
    dl_phdr_info info{};
    size_t size = 0;
};

int findOwn(dl_phdr_info* info, size_t size, void* data)
{
    const auto address = reinterpret_cast<ElfW(Addr)>(&findOwn);
    for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& segment = info->dlpi_phdr[i];
        const ElfW(Addr) start = info->dlpi_addr + segment.p_vaddr;
        if (segment.p_type != PT_LOAD || address < start || address >= start + segment.p_memsz) continue;
        Own& own = *static_cast<Own*>(data);
        own.info = *info; // its pointers stay valid: this library is never unloaded
        own.size = size < sizeof(dl_phdr_info) ? size : sizeof(dl_phdr_info);
        return 1;
    }
    return 0;
}
} // namespace

extern "C" int __wrap_dl_iterate_phdr(int (*callback)(dl_phdr_info*, size_t, void*), void* data)
{
    static const Own own = [] {
        Own found;
        __real_dl_iterate_phdr(findOwn, &found);
        return found;
    }();
    if (own.size) {
        dl_phdr_info info = own.info;
        if (const int result = callback(&info, own.size, data)) return result;
    }
    return __real_dl_iterate_phdr(callback, data);
}
