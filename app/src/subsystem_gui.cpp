// Windows GUI subsystem entry directive + console/process helpers for CLI modes.
// Blood's manifest validator disallows /SUBSYSTEM:WINDOWS in ld_flags, so we embed
// the COFF linker directives here — honored natively by clang + lld-link.
#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")

#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace {

static int32_t write_handle_utf8(DWORD std_id, const uint8_t *utf8, size_t len) {
    if (!utf8 || len == 0) return 1;
    HANDLE h = GetStdHandle(std_id);
    if (!h || h == INVALID_HANDLE_VALUE) return 0;

    DWORD ftype = GetFileType(h);
    if (ftype == FILE_TYPE_CHAR) {
        DWORD mode = 0;
        if (GetConsoleMode(h, &mode)) {
            int wlen = MultiByteToWideChar(
                CP_UTF8, 0, reinterpret_cast<const char *>(utf8),
                static_cast<int>(len), nullptr, 0);
            if (wlen > 0) {
                wchar_t stack_buf[512];
                wchar_t *wbuf = stack_buf;
                bool heap = false;
                if (wlen > 512) {
                    wbuf = static_cast<wchar_t *>(
                        HeapAlloc(GetProcessHeap(), 0, static_cast<size_t>(wlen) * sizeof(wchar_t)));
                    if (!wbuf) return 0;
                    heap = true;
                }
                MultiByteToWideChar(
                    CP_UTF8, 0, reinterpret_cast<const char *>(utf8),
                    static_cast<int>(len), wbuf, wlen);
                DWORD written = 0;
                BOOL ok = WriteConsoleW(h, wbuf, static_cast<DWORD>(wlen), &written, nullptr);
                if (heap) HeapFree(GetProcessHeap(), 0, wbuf);
                return ok ? 1 : 0;
            }
        }
    }

    size_t off = 0;
    while (off < len) {
        DWORD chunk = (len - off > 65536u) ? 65536u : static_cast<DWORD>(len - off);
        DWORD written = 0;
        if (!WriteFile(h, utf8 + off, chunk, &written, nullptr) || written == 0) {
            return 0;
        }
        off += written;
    }
    return 1;
}

} // namespace

extern "C" {

// Attaches to parent console when invoked with CLI flags from an interactive terminal.
// Preserves redirected pipe/file stdout/stderr handles so scripts & benchmarks capture output.
int32_t zshot_app_attach_console(void) {
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD ftype = (h_out && h_out != INVALID_HANDLE_VALUE) ? GetFileType(h_out) : FILE_TYPE_UNKNOWN;
    if (ftype == FILE_TYPE_PIPE || ftype == FILE_TYPE_DISK) {
        return 1;
    }
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *fp = nullptr;
        freopen_s(&fp, "CONOUT$", "w", stdout);
        freopen_s(&fp, "CONOUT$", "w", stderr);
        return 1;
    }
    return 0;
}

int32_t zshot_app_write_stdout(const uint8_t *utf8, size_t len) {
    return write_handle_utf8(STD_OUTPUT_HANDLE, utf8, len);
}

int32_t zshot_app_write_stderr(const uint8_t *utf8, size_t len) {
    return write_handle_utf8(STD_ERROR_HANDLE, utf8, len);
}

size_t zshot_app_self_exe_path(uint8_t *out, size_t cap) {
    if (!out || cap == 0) return 0;
    wchar_t wpath[1024];
    DWORD wlen = GetModuleFileNameW(nullptr, wpath, 1024);
    if (wlen == 0 || wlen >= 1024) return 0;
    int need = WideCharToMultiByte(
        CP_UTF8, 0, wpath, static_cast<int>(wlen),
        reinterpret_cast<char *>(out), static_cast<int>(cap), nullptr, nullptr);
    return (need > 0) ? static_cast<size_t>(need) : 0;
}

} // extern "C"
