module;
#include <signal.h>
#include <unistd.h>

module mtest;

import std;
import :platform;

namespace mtest::detail::platform {

namespace {

// Pre-formatted static buffer read strictly from async-signal-safe write().
char g_active_test[256] = {};
volatile sig_atomic_t g_active_test_len = 0;

void* g_alt_stack_mem = nullptr;
bool g_handlers_installed = false;

constexpr int kCrashSignals[] = {SIGSEGV, SIGABRT, SIGFPE, SIGBUS};
struct sigaction g_prev_actions[4]{};

void write_stderr(const char* buf, std::size_t len) noexcept {
    while (len > 0) {
        const ssize_t n = ::write(STDERR_FILENO, buf, len);
        if (n <= 0) {
            break;
        }
        buf += n;
        len -= static_cast<std::size_t>(n);
    }
}

void write_stderr_cstr(const char* s) noexcept {
    std::size_t len = 0;
    while (s[len] != '\0') {
        ++len;
    }
    write_stderr(s, len);
}

void write_stderr_int(int val) noexcept {
    char buf[16];
    std::size_t pos = sizeof(buf);
    unsigned int u = val < 0 ? static_cast<unsigned int>(-val) : static_cast<unsigned int>(val);
    do {
        buf[--pos] = static_cast<char>('0' + (u % 10u));
        u /= 10u;
    } while (u != 0 && pos > 0);
    if (val < 0 && pos > 0) {
        buf[--pos] = '-';
    }
    write_stderr(buf + pos, sizeof(buf) - pos);
}

void crash_signal_handler(int sig) noexcept {
    write_stderr_cstr("\n[CRASH] signal ");
    write_stderr_int(sig);
    write_stderr_cstr(" in test: ");
    const std::size_t len = static_cast<std::size_t>(g_active_test_len);
    if (len > 0 && len < sizeof(g_active_test)) {
        write_stderr(g_active_test, len);
    } else {
        write_stderr_cstr("<unknown>");
    }
    write_stderr_cstr("\n");

    // SA_RESETHAND already restored the default handler; re-raise for exit 128 + sig / core dump.
    ::raise(sig);
}

} // namespace

bool stdout_is_tty() noexcept {
    return ::isatty(STDOUT_FILENO) == 1;
}

bool has_non_empty_env(const char* name) noexcept {
    const char* val = std::getenv(name);
    return val != nullptr && val[0] != '\0';
}

bool term_is_dumb() noexcept {
    const char* val = std::getenv("TERM");
    return val != nullptr && std::string_view(val) == "dumb";
}

void install_crash_handlers() noexcept {
    if (g_handlers_installed) {
        return;
    }

    // Dynamic altstack sizing avoids glibc 2.34+ non-constant SIGSTKSZ compile errors.
    const std::size_t stack_size = std::max<std::size_t>(static_cast<std::size_t>(SIGSTKSZ), 64uz * 1024uz);
    if (g_alt_stack_mem == nullptr) {
        g_alt_stack_mem = ::operator new(stack_size, std::nothrow);
    }
    if (g_alt_stack_mem != nullptr) {
        stack_t ss{};
        ss.ss_sp = g_alt_stack_mem;
        ss.ss_size = stack_size;
        ss.ss_flags = 0;
        (void)::sigaltstack(&ss, nullptr);
    }

    struct sigaction sa{};
    sa.sa_handler = &crash_signal_handler;
    ::sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_ONSTACK | SA_RESETHAND;

    for (std::size_t i = 0; i < std::size(kCrashSignals); ++i) {
        (void)::sigaction(kCrashSignals[i], &sa, &g_prev_actions[i]);
    }
    g_handlers_installed = true;
}

void uninstall_crash_handlers() noexcept {
    if (!g_handlers_installed) {
        return;
    }
    for (std::size_t i = 0; i < std::size(kCrashSignals); ++i) {
        (void)::sigaction(kCrashSignals[i], &g_prev_actions[i], nullptr);
    }
    if (g_alt_stack_mem != nullptr) {
        stack_t ss{};
        ss.ss_flags = SS_DISABLE;
        (void)::sigaltstack(&ss, nullptr);
        ::operator delete(g_alt_stack_mem);
        g_alt_stack_mem = nullptr;
    }
    g_handlers_installed = false;
}

void set_active_crash_context(std::string_view test_id, std::string_view section_name) noexcept {
    std::size_t pos = 0;
    const auto append = [&](std::string_view sv) noexcept {
        const std::size_t avail = sizeof(g_active_test) - 1 - pos;
        const std::size_t n = std::min(sv.size(), avail);
        if (n > 0) {
            std::memcpy(g_active_test + pos, sv.data(), n);
            pos += n;
        }
    };
    append(test_id);
    if (!section_name.empty()) {
        append(" / ");
        append(section_name);
    }
    g_active_test[pos] = '\0';
    g_active_test_len = static_cast<sig_atomic_t>(pos);
}

void clear_active_crash_context() noexcept {
    g_active_test_len = 0;
    g_active_test[0] = '\0';
}

} // namespace mtest::detail::platform
