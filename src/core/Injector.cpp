#include "Injector.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstring>
#include <filesystem>

namespace copysab {

namespace {

// Lightweight RAII wrapper for a Windows HANDLE.
class Handle {
public:
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : handle_(handle) {}
    ~Handle() { Close(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = INVALID_HANDLE_VALUE;
    }

    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            Close();
            handle_ = other.handle_;
            other.handle_ = INVALID_HANDLE_VALUE;
        }
        return *this;
    }

    explicit operator bool() const {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

    HANDLE get() const { return handle_; }

    void Close() {
        if (*this) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
    }

private:
    HANDLE handle_;
};

} // namespace

uint32_t Injector::FindExplorerPid() {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) {
        return 0;
    }

    PROCESSENTRY32W pe32{};
    pe32.dwSize = sizeof(pe32);
    if (!Process32FirstW(snapshot.get(), &pe32)) {
        return 0;
    }

    do {
        if (_wcsicmp(pe32.szExeFile, L"explorer.exe") == 0) {
            return pe32.th32ProcessID;
        }
    } while (Process32NextW(snapshot.get(), &pe32));

    return 0;
}

bool Injector::InjectIntoProcess(uint32_t pid, const std::wstring& dllPath) {
    if (pid == 0 || dllPath.empty()) {
        return false;
    }

    if (!std::filesystem::exists(dllPath)) {
        return false;
    }

    wchar_t fullPath[MAX_PATH]{};
    const DWORD fullLen = GetFullPathNameW(dllPath.c_str(), static_cast<DWORD>(std::size(fullPath)), fullPath, nullptr);
    if (fullLen == 0 || fullLen >= std::size(fullPath)) {
        return false;
    }

    const std::wstring normalized(fullPath);
    const size_t byteCount = (normalized.size() + 1) * sizeof(wchar_t);

    Handle process(OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
        FALSE,
        pid));
    if (!process) {
        return false;
    }

    void* remoteMemory = VirtualAllocEx(process.get(), nullptr, byteCount, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remoteMemory == nullptr) {
        return false;
    }

    SIZE_T written = 0;
    const bool writeOk = WriteProcessMemory(process.get(), remoteMemory, normalized.c_str(), byteCount, &written) != FALSE;
    if (!writeOk || written != byteCount) {
        VirtualFreeEx(process.get(), remoteMemory, 0, MEM_RELEASE);
        return false;
    }

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (kernel32 == nullptr) {
        VirtualFreeEx(process.get(), remoteMemory, 0, MEM_RELEASE);
        return false;
    }

    LPTHREAD_START_ROUTINE loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(kernel32, "LoadLibraryW"));
    if (loadLibrary == nullptr) {
        VirtualFreeEx(process.get(), remoteMemory, 0, MEM_RELEASE);
        return false;
    }

    Handle thread(CreateRemoteThread(process.get(), nullptr, 0, loadLibrary, remoteMemory, 0, nullptr));
    if (!thread) {
        VirtualFreeEx(process.get(), remoteMemory, 0, MEM_RELEASE);
        return false;
    }

    constexpr DWORD kWaitMs = 10000;
    const DWORD waitResult = WaitForSingleObject(thread.get(), kWaitMs);

    DWORD exitCode = 0;
    const bool gotExitCode = GetExitCodeThread(thread.get(), &exitCode) != FALSE;

    VirtualFreeEx(process.get(), remoteMemory, 0, MEM_RELEASE);

    if (waitResult != WAIT_OBJECT_0) {
        return false;
    }

    return gotExitCode && exitCode != 0;
}

bool Injector::InjectIntoExplorer(const std::wstring& dllPath) {
    const uint32_t pid = FindExplorerPid();
    if (pid == 0) {
        return false;
    }
    return InjectIntoProcess(pid, dllPath);
}

} // namespace copysab
