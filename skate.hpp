#pragma once
#include <windows.h>
#include <atomic>
#include <string>
namespace skate {
enum class Phase : unsigned { unknown, menu, loading, skating, paused };
enum class Mode : unsigned { unknown, freeSkate, career };
enum class Renderer : unsigned { unknown, dx11, dx12 };
inline std::wstring name(DWORD pid) {
    return L"Local\\SkatePresenceV1_" + std::to_wstring(pid);
}
// Construct at application startup, destroy after the final state callback.
class Publisher {
    HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,4,name(GetCurrentProcessId()).c_str());
    unsigned* data = map ? static_cast<unsigned*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,4)) : nullptr;
public:
    Publisher() = default;
    Publisher(const Publisher&) = delete;
    Publisher& operator=(const Publisher&) = delete;
    void update(Phase phase,Mode mode,Renderer renderer) noexcept {
        static_assert(std::atomic_ref<unsigned>::is_always_lock_free);
        if(data) std::atomic_ref<unsigned>(*data).store(unsigned(phase)|(unsigned(mode)<<8)|(unsigned(renderer)<<16));
    }
    ~Publisher(){ if(data) UnmapViewOfFile(data); if(map) CloseHandle(map); }
};
}
