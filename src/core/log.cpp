#include "mhw_ally/core/log.h"

#include <share.h>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace mhw_ally {
namespace {

std::mutex g_log_mu;
FILE*      g_log_fp = nullptr;

std::wstring GetModuleDir(HMODULE mod) {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetModuleFileNameW(mod, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring s(buf, n);
    std::size_t pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

} // namespace

void OpenLog(HMODULE selfMod) {
    std::lock_guard<std::mutex> lk(g_log_mu);
    if (g_log_fp) return;
    std::wstring path = GetModuleDir(selfMod) + L"\\mhw_ally.log";
    g_log_fp = _wfsopen(path.c_str(), L"w", _SH_DENYNO);
    if (g_log_fp) setvbuf(g_log_fp, nullptr, _IONBF, 0);
}

void CloseLog() {
    std::lock_guard<std::mutex> lk(g_log_mu);
    if (g_log_fp) {
        std::fclose(g_log_fp);
        g_log_fp = nullptr;
    }
}

void Logf(const char* fmt, ...) {
    std::lock_guard<std::mutex> lk(g_log_mu);
    if (!g_log_fp) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[1024];
    int prefixLen = std::snprintf(line, sizeof(line), "[%02u:%02u:%02u.%03u] ",
                                  st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (prefixLen < 0) prefixLen = 0;
    const std::size_t off = (static_cast<std::size_t>(prefixLen) < sizeof(line))
                                ? static_cast<std::size_t>(prefixLen)
                                : (sizeof(line) - 1U);
    va_list ap;
    va_start(ap, fmt);
    const int msgLen = std::vsnprintf(line + off, sizeof(line) - off, fmt, ap);
    va_end(ap);

    if (msgLen >= 0 && off + static_cast<std::size_t>(msgLen) + 1U < sizeof(line)) {
        const std::size_t total = off + static_cast<std::size_t>(msgLen);
        line[total] = '\n';
        std::fwrite(line, 1U, total + 1U, g_log_fp);
        return;
    }

    // Fallback for unusually long messages (>1000 bytes).
    std::fwrite(line, 1U, off, g_log_fp);
    va_list ap2;
    va_start(ap2, fmt);
    std::vfprintf(g_log_fp, fmt, ap2);
    va_end(ap2);
    std::fputc('\n', g_log_fp);
    std::fflush(g_log_fp);
}

} // namespace mhw_ally
