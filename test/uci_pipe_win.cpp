// Win32 匿名管道，供本机引擎和协议回归使用。
#include "third_party/pikafish/uci_pipe.hpp"
#include <windows.h>
#include <filesystem>
#include <algorithm>

namespace scara
{
static HANDLE input = nullptr, output = nullptr, process = nullptr;
static ULONGLONG deadline = 0;
static std::string buffer;

static void closeHandle(HANDLE &handle)
{
    if (handle) CloseHandle(handle);
    handle = nullptr;
}

void UciPipe_close()
{
    if (input)
    {
        DWORD ignored;
        const char quit[] = "stop\nquit\n";
        WriteFile(input, quit, sizeof(quit) - 1, &ignored, nullptr);
    }
    closeHandle(input);
    closeHandle(output);
    if (process && WaitForSingleObject(process, 400) != WAIT_OBJECT_0)
    {
        TerminateProcess(process, 1);
        WaitForSingleObject(process, 300);
    }
    closeHandle(process);
    buffer.clear();
}

bool UciPipe_open(const std::string &directory)
{
    UciPipe_close();
    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE inRead = nullptr, outWrite = nullptr;
    if (!CreatePipe(&inRead, &input, &inheritable, 0) ||
        !CreatePipe(&output, &outWrite, &inheritable, 0) ||
        !SetHandleInformation(input, HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0))
    {
        closeHandle(inRead); closeHandle(outWrite); closeHandle(input); closeHandle(output);
        return false;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = inRead;
    startup.hStdOutput = outWrite;
    startup.hStdError = outWrite;
    PROCESS_INFORMATION info{};
    auto folder = std::filesystem::u8path(directory);
    auto executable = folder / L"pikafish.exe";
    const bool started = CreateProcessW(executable.c_str(), nullptr, nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, folder.c_str(), &startup, &info) != 0;
    closeHandle(inRead);
    closeHandle(outWrite);
    if (!started) { closeHandle(input); closeHandle(output); return false; }
    process = info.hProcess;
    CloseHandle(info.hThread);
    return true;
}

bool UciPipe_write(const std::string &text, int timeoutMs)
{
    if (!input || timeoutMs <= 0) return false;
    deadline = GetTickCount64() + timeoutMs;
    DWORD count = 0;
    return WriteFile(input, text.data(), DWORD(text.size()), &count, nullptr) && count == text.size();
}

bool UciPipe_readLine(std::string &line)
{
    while (output && GetTickCount64() < deadline)
    {
        auto newline = buffer.find('\n');
        if (newline != std::string::npos)
        {
            line = buffer.substr(0, newline);
            buffer.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            return true;
        }
        DWORD available = 0;
        if (!PeekNamedPipe(output, nullptr, 0, nullptr, &available, nullptr)) return false;
        if (!available) { Sleep(10); continue; }
        char bytes[1024];
        DWORD count = 0;
        if (!ReadFile(output, bytes, (std::min)(available, DWORD(sizeof bytes)), &count, nullptr) ||
            count == 0 || buffer.size() + count > 16384) return false;
        buffer.append(bytes, count);
    }
    return false;
}
}
