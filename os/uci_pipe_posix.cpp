// POSIX 管道负责字节传输、截止时间和子进程回收。
#include "uci_pipe.hpp"
#include <cerrno>
#include <chrono>
#include <poll.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace scara
{
using Clock = std::chrono::steady_clock;
static int channel = -1;
static pid_t child = -1;
static Clock::time_point deadline;
static std::string buffered;

void UciPipe_close()
{
    if (channel >= 0)
    {
        send(channel, "stop\nquit\n", 10, MSG_NOSIGNAL | MSG_DONTWAIT);
        close(channel);
        channel = -1;
    }
    buffered.clear();
    if (child < 0) return;
    for (int i = 0; i < 80; ++i)
    {
        int got = waitpid(child, nullptr, WNOHANG);
        if (got == child || (got < 0 && errno == ECHILD))
        {
            child = -1;
            return;
        }
        if (i == 10) kill(child, SIGTERM);
        if (i == 30) kill(child, SIGKILL);
        poll(nullptr, 0, 10);
    }
}

bool UciPipe_open(const std::string &directory)
{
    UciPipe_close();
    if (child >= 0) return false;
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends) != 0) return false;
    child = fork();
    if (child == 0)
    {
        close(ends[0]);
        rlimit memory{140000UL * 1024, 140000UL * 1024};
        if (setrlimit(RLIMIT_AS, &memory) != 0 || chdir(directory.c_str()) != 0) _exit(126);
        if (dup2(ends[1], STDIN_FILENO) < 0 || dup2(ends[1], STDOUT_FILENO) < 0) _exit(126);
        if (ends[1] > STDERR_FILENO) close(ends[1]);
        execl("./pikafish", "pikafish", static_cast<char *>(nullptr));
        _exit(127);
    }
    close(ends[1]);
    if (child < 0) { close(ends[0]); return false; }
    channel = ends[0];
    return true;
}

static bool ready(short events)
{
    while (Clock::now() < deadline)
    {
        pollfd pending{channel, events, 0};
        int available = poll(&pending, 1, 100);
        if (available > 0) return (pending.revents & events) != 0;
        if (available < 0 && errno != EINTR) return false;
    }
    return false;
}

bool UciPipe_write(const std::string &text, int timeoutMs)
{
    if (channel < 0 || timeoutMs <= 0) return false;
    deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);
    size_t sent = 0;
    while (sent < text.size() && ready(POLLOUT))
    {
        auto n = send(channel, text.data() + sent, text.size() - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n > 0) sent += size_t(n);
        else if (n == 0 || (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)) return false;
    }
    return sent == text.size();
}

bool UciPipe_readLine(std::string &line)
{
    while (channel >= 0 && Clock::now() < deadline)
    {
        auto newline = buffered.find('\n');
        if (newline != std::string::npos)
        {
            line = buffered.substr(0, newline);
            buffered.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            return true;
        }
        if (!ready(POLLIN)) return false;
        char bytes[1024];
        auto count = recv(channel, bytes, sizeof(bytes), MSG_DONTWAIT);
        if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        if (count <= 0 || buffered.size() + size_t(count) > 16384) return false;
        buffered.append(bytes, size_t(count));
    }
    return false;
}
}
