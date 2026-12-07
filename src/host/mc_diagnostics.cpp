// Memory card failure diagnostics, kept in its own translation unit because
// <windows.h> clashes with raylib names used by the other host sources.
// Called by the native libmc wrapper (guest_entries.cpp) only after a Delete
// or a write/create Open failed. It never changes any file: the create probe
// uses FILE_FLAG_DELETE_ON_CLOSE and the delete probe only opens a handle.
#include <cstdio>
#include <filesystem>
#include <string>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <restartmanager.h>
#pragma comment(lib, "Rstrtmgr.lib")

namespace {
std::string narrow(const std::wstring& value) {
    std::string out;
    out.reserve(value.size());
    for (wchar_t c : value) out.push_back(c < 0x80 ? static_cast<char>(c) : '?');
    return out;
}

void logHolders(const std::wstring& target) {
    DWORD session = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1]{};
    if (RmStartSession(&session, 0, key) != ERROR_SUCCESS) {
        std::fprintf(stderr, "[mc-diag]   holders: RmStartSession failed\n");
        return;
    }
    LPCWSTR files[] = {target.c_str()};
    DWORD status = RmRegisterResources(session, 1, files, 0, nullptr, 0, nullptr);
    if (status == ERROR_SUCCESS) {
        UINT needed = 0;
        UINT count = 16;
        RM_PROCESS_INFO info[16]{};
        DWORD reasons = 0;
        status = RmGetList(session, &needed, &count, info, &reasons);
        if (status == ERROR_SUCCESS || status == ERROR_MORE_DATA) {
            std::fprintf(stderr, "[mc-diag]   holders of '%s': %u (own pid %lu)\n",
                         narrow(target).c_str(), needed, GetCurrentProcessId());
            for (UINT i = 0; i < count && i < 16u; ++i) {
                std::fprintf(stderr, "[mc-diag]     pid=%lu app='%s'\n",
                             info[i].Process.dwProcessId, narrow(info[i].strAppName).c_str());
            }
        } else {
            std::fprintf(stderr, "[mc-diag]   holders: RmGetList error=%lu\n", status);
        }
    } else {
        std::fprintf(stderr, "[mc-diag]   holders: RmRegisterResources error=%lu\n", status);
    }
    RmEndSession(session);
}
}

void disneyMcDiagnoseFailure(const char* operation, const std::filesystem::path& hostPath,
                             bool createProbe, int result) {
    const std::wstring path = hostPath.lexically_normal().wstring();
    const DWORD attributes = GetFileAttributesW(path.c_str());
    std::fprintf(stderr, "[mc-diag] %s result=%d host='%s' attributes=0x%lx (err=%lu)\n", operation,
                 result, narrow(path).c_str(), attributes,
                 attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : 0ul);

    if (createProbe) {
        HANDLE handle = CreateFileW(path.c_str(), GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE,
                                    nullptr);
        const DWORD error = handle == INVALID_HANDLE_VALUE ? GetLastError() : 0ul;
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
        std::fprintf(stderr, "[mc-diag]   create probe (delete-on-close): %s err=%lu\n",
                     error == 0 ? "OK" : "FAILED", error);
        const std::wstring parent = hostPath.parent_path().wstring();
        const DWORD parentAttributes = GetFileAttributesW(parent.c_str());
        std::fprintf(stderr, "[mc-diag]   parent '%s' attributes=0x%lx\n", narrow(parent).c_str(),
                     parentAttributes);
    } else if (attributes != INVALID_FILE_ATTRIBUTES) {
        HANDLE handle = CreateFileW(path.c_str(), DELETE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING,
                                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                                    nullptr);
        const DWORD error = handle == INVALID_HANDLE_VALUE ? GetLastError() : 0ul;
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
        std::fprintf(stderr, "[mc-diag]   DELETE-access probe: %s err=%lu\n",
                     error == 0 ? "OK" : "FAILED", error);
        logHolders(path);
    }
}
// A runtime started from a folder carrying a Low mandatory label (the Codex
// sandbox labels its workspaces this way) runs at Low integrity and cannot
// create or delete files below %LOCALAPPDATA%. Report it once at boot.
void disneyMcReportIntegrity(const std::filesystem::path& saveRoot) {
    HANDLE token = nullptr;
    DWORD integrity = SECURITY_MANDATORY_MEDIUM_RID;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        BYTE buffer[256];
        DWORD length = 0;
        if (GetTokenInformation(token, TokenIntegrityLevel, buffer, sizeof(buffer), &length)) {
            auto* label = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buffer);
            integrity = *GetSidSubAuthority(label->Label.Sid,
                                            *GetSidSubAuthorityCount(label->Label.Sid) - 1u);
        }
        CloseHandle(token);
    }
    if (integrity >= SECURITY_MANDATORY_MEDIUM_RID) return;

    const std::wstring probe = (saveRoot / L"_disney_write_probe.tmp").wstring();
    HANDLE handle = CreateFileW(probe.c_str(), GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
                                nullptr);
    const DWORD error = handle == INVALID_HANDLE_VALUE ? GetLastError() : 0ul;
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    std::fprintf(stderr, "[native-save] runtime at Low integrity (0x%04lx); save folder writable: %s (err=%lu)\n",
                 integrity, error == 0 ? "yes" : "NO", error);
    if (error != 0) {
        std::fprintf(stderr,
                     "[native-save] Saves will fail. The game folder has a Low integrity label. Fix once with:\n"
                     "[native-save]   icacls \"%s\" /setintegritylevel (OI)(CI)L /T\n",
                     narrow(saveRoot.parent_path().wstring()).c_str());
    }
}
#else
void disneyMcDiagnoseFailure(const char*, const std::filesystem::path&, bool, int) {}
void disneyMcReportIntegrity(const std::filesystem::path&) {}
#endif
