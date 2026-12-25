#ifndef MERCENARIES_PLATFORM_COMPAT_H
#define MERCENARIES_PLATFORM_COMPAT_H

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define MERCENARIES_PATH_SEP '\\'
#define MERCENARIES_PATH_SEP_STR "\\"

static __inline char *mercenaries_last_path_sep(char *path) {
    char *back = strrchr(path, '\\');
    char *fwd = strrchr(path, '/');
    return (fwd && (!back || fwd > back)) ? fwd : back;
}

#else /* !_WIN32 (macOS / Linux) */

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform/xbox_winnt.h"
#include "platform/win32_compat.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#ifndef MAX_PATH
#ifdef PATH_MAX
#define MAX_PATH PATH_MAX
#else
#define MAX_PATH 4096
#endif
#endif

#define MERCENARIES_PATH_SEP '/'
#define MERCENARIES_PATH_SEP_STR "/"

#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif

static inline char *mercenaries_last_path_sep(char *path) {
    char *fwd = strrchr(path, '/');
    char *back = strrchr(path, '\\');
    return (back && (!fwd || back > fwd)) ? back : fwd;
}

#ifndef __STDC_LIB_EXT1__
static inline int strcpy_s(char *dst, size_t dstsz, const char *src) {
    if (!dst || !src || dstsz == 0) return EINVAL;
    size_t len = strlen(src);
    if (len >= dstsz) {
        dst[0] = '\0';
        return ERANGE;
    }
    memcpy(dst, src, len + 1);
    return 0;
}

static inline size_t mercenaries_strnlen(const char *s, size_t max_len) {
    size_t n = 0;
    while (n < max_len && s[n] != '\0') n++;
    return n;
}

static inline char *mercenaries_strdup(const char *s) {
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (copy) memcpy(copy, s, len);
    return copy;
}

static inline int strcat_s(char *dst, size_t dstsz, const char *src) {
    if (!dst || !src || dstsz == 0) return EINVAL;
    size_t dlen = mercenaries_strnlen(dst, dstsz);
    if (dlen >= dstsz) return EINVAL;
    size_t slen = strlen(src);
    if (dlen + slen >= dstsz) {
        dst[0] = '\0';
        return ERANGE;
    }
    memcpy(dst + dlen, src, slen + 1);
    return 0;
}
#endif

static inline int _snprintf_s(char *dst, size_t dstsz, size_t count, const char *fmt, ...) {
    if (!dst || !fmt || dstsz == 0) return -1;
    (void)count;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(dst, dstsz, fmt, ap);
    va_end(ap);
    dst[dstsz - 1] = '\0';
    return n;
}

static inline DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size) {
    if (!name) return 0;
    const char *val = getenv(name);
    if (!val) return 0;
    size_t len = strlen(val);
    if (!buffer || size == 0) return (DWORD)(len + 1);
    if (len >= size) return (DWORD)(len + 1);
    memcpy(buffer, val, len + 1);
    return (DWORD)len;
}

static inline BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value) {
    if (!name) return FALSE;
    if (!value) return unsetenv(name) == 0 ? TRUE : FALSE;
    return setenv(name, value, 1) == 0 ? TRUE : FALSE;
}

static inline DWORD GetModuleFileNameA(HMODULE module, LPSTR filename, DWORD size) {
    (void)module;
    if (!filename || size == 0) return 0;
#if defined(__APPLE__)
    uint32_t bufsize = (uint32_t)size;
    if (_NSGetExecutablePath(filename, &bufsize) != 0) {
        filename[0] = '\0';
        return 0;
    }
    char resolved[MAX_PATH];
    if (realpath(filename, resolved)) {
        size_t len = strlen(resolved);
        if (len < size) {
            memcpy(filename, resolved, len + 1);
            return (DWORD)len;
        }
    }
    return (DWORD)mercenaries_strnlen(filename, size);
#else
    extern ssize_t readlink(const char *pathname, char *buf, size_t bufsiz);
    ssize_t n = readlink("/proc/self/exe", filename, (size_t)size - 1);
    if (n <= 0) {
        filename[0] = '\0';
        return 0;
    }
    filename[n] = '\0';
    return (DWORD)n;
#endif
}

static inline void mercenaries_ini_trim(char *s) {
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

static inline DWORD GetPrivateProfileStringA(
    LPCSTR section, LPCSTR key, LPCSTR defval,
    LPSTR out, DWORD out_size, LPCSTR file)
{
    if (!out || out_size == 0) return 0;
    const char *fallback = defval ? defval : "";
    snprintf(out, out_size, "%s", fallback);
    if (!section || !key || !file) return (DWORD)strlen(out);

    FILE *fp = fopen(file, "r");
    if (!fp) return (DWORD)strlen(out);

    char line[2048];
    int in_section = 0;
    while (fgets(line, sizeof(line), fp)) {
        mercenaries_ini_trim(line);
        if (line[0] == '\0' || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (end) {
                *end = '\0';
                in_section = (strcasecmp(line + 1, section) == 0);
            }
            continue;
        }
        if (!in_section) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line;
        char *v = eq + 1;
        mercenaries_ini_trim(k);
        mercenaries_ini_trim(v);
        if (strcasecmp(k, key) == 0) {
            snprintf(out, out_size, "%s", v);
            fclose(fp);
            return (DWORD)strlen(out);
        }
    }
    fclose(fp);
    return (DWORD)strlen(out);
}

static inline UINT GetPrivateProfileIntA(LPCSTR section, LPCSTR key, INT defval, LPCSTR file) {
    char buf[64];
    char defbuf[32];
    snprintf(defbuf, sizeof(defbuf), "%d", defval);
    GetPrivateProfileStringA(section, key, defbuf, buf, sizeof(buf), file);
    char *end = NULL;
    long val = strtol(buf, &end, 0);
    if (end == buf) return (UINT)defval;
    return (UINT)(int)val;
}

static inline BOOL WritePrivateProfileStringA(
    LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR file)
{
    if (!section || !key || !file) return FALSE;
    FILE *fp = fopen(file, "r");
    size_t cap = 64, count = 0;
    char **lines = (char **)malloc(cap * sizeof(char *));
    if (!lines) { if (fp) fclose(fp); return FALSE; }

    if (fp) {
        char buf[2048];
        while (fgets(buf, sizeof(buf), fp)) {
            if (count == cap) {
                cap *= 2;
                char **tmp = (char **)realloc(lines, cap * sizeof(char *));
                if (!tmp) break;
                lines = tmp;
            }
            size_t len = strlen(buf);
            while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) buf[--len] = '\0';
            lines[count++] = mercenaries_strdup(buf);
        }
        fclose(fp);
    }

    int sec_idx = -1, sec_end = (int)count, key_idx = -1;
    for (size_t i = 0; i < count; ++i) {
        char tmp[2048];
        snprintf(tmp, sizeof(tmp), "%s", lines[i]);
        mercenaries_ini_trim(tmp);
        if (tmp[0] == '[') {
            if (sec_idx >= 0) { sec_end = (int)i; break; }
            char *end = strchr(tmp, ']');
            if (end) {
                *end = '\0';
                if (strcasecmp(tmp + 1, section) == 0) sec_idx = (int)i;
            }
        } else if (sec_idx >= 0 && tmp[0] != '\0' && tmp[0] != ';' && tmp[0] != '#') {
            char *eq = strchr(tmp, '=');
            if (eq) {
                *eq = '\0';
                mercenaries_ini_trim(tmp);
                if (strcasecmp(tmp, key) == 0) { key_idx = (int)i; break; }
            }
        }
    }

    char newline[2048];
    snprintf(newline, sizeof(newline), "%s=%s", key, value ? value : "");

    FILE *out = fopen(file, "w");
    if (!out) {
        for (size_t i = 0; i < count; ++i) free(lines[i]);
        free(lines);
        return FALSE;
    }

    if (sec_idx < 0) {
        for (size_t i = 0; i < count; ++i) fprintf(out, "%s\n", lines[i]);
        if (value) fprintf(out, "[%s]\n%s\n", section, newline);
    } else if (key_idx >= 0) {
        for (size_t i = 0; i < count; ++i) {
            if ((int)i == key_idx) {
                if (value) fprintf(out, "%s\n", newline);
            } else {
                fprintf(out, "%s\n", lines[i]);
            }
        }
    } else {
        for (size_t i = 0; i < count; ++i) {
            if ((int)i == sec_end && value) fprintf(out, "%s\n", newline);
            fprintf(out, "%s\n", lines[i]);
        }
        if (sec_end == (int)count && value) fprintf(out, "%s\n", newline);
    }

    fclose(out);
    for (size_t i = 0; i < count; ++i) free(lines[i]);
    free(lines);
    return TRUE;
}

static inline DWORD GetPrivateProfileSectionA(
    LPCSTR section, LPSTR out, DWORD out_size, LPCSTR file)
{
    if (!out || out_size < 2) return 0;
    out[0] = '\0';
    out[1] = '\0';
    if (!section || !file) return 0;

    FILE *fp = fopen(file, "r");
    if (!fp) return 0;

    char line[2048];
    int in_section = 0;
    DWORD pos = 0;
    while (fgets(line, sizeof(line), fp)) {
        mercenaries_ini_trim(line);
        if (line[0] == '\0' || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            if (in_section) break;
            char *end = strchr(line, ']');
            if (end) {
                *end = '\0';
                in_section = (strcasecmp(line + 1, section) == 0);
            }
            continue;
        }
        if (!in_section) continue;
        size_t len = strlen(line);
        if (pos + len + 2 >= out_size) {
            size_t avail = (out_size > pos + 2) ? (out_size - pos - 2) : 0;
            if (avail > 0) {
                memcpy(out + pos, line, avail);
                pos += (DWORD)avail;
            }
            out[pos++] = '\0';
            out[pos] = '\0';
            fclose(fp);
            return out_size - 2;
        }
        memcpy(out + pos, line, len + 1);
        pos += (DWORD)(len + 1);
    }
    fclose(fp);
    out[pos] = '\0';
    return pos;
}

#ifndef VK_LSHIFT
#define VK_LSHIFT   0xA0
#define VK_RSHIFT   0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU    0xA4
#define VK_RMENU    0xA5
#endif
#ifndef VK_XBUTTON1
#define VK_XBUTTON1 0x05
#define VK_XBUTTON2 0x06
#endif
#ifndef VK_LWIN
#define VK_LWIN     0x5B
#define VK_RWIN     0x5C
#define VK_APPS     0x5D
#endif
#ifndef VK_SNAPSHOT
#define VK_SNAPSHOT 0x2C
#endif
#ifndef VK_PAUSE
#define VK_PAUSE    0x13
#endif
#ifndef VK_NUMLOCK
#define VK_NUMLOCK  0x90
#define VK_SCROLL   0x91
#endif
#ifndef VK_NUMPAD0
#define VK_NUMPAD0  0x60
#define VK_NUMPAD1  0x61
#define VK_NUMPAD2  0x62
#define VK_NUMPAD3  0x63
#define VK_NUMPAD4  0x64
#define VK_NUMPAD5  0x65
#define VK_NUMPAD6  0x66
#define VK_NUMPAD7  0x67
#define VK_NUMPAD8  0x68
#define VK_NUMPAD9  0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD      0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL  0x6E
#define VK_DIVIDE   0x6F
#endif
#ifndef MAPVK_VK_TO_CHAR
#define MAPVK_VK_TO_CHAR 2
#endif

#ifndef SRWLOCK_INIT
#include <pthread.h>

typedef struct {
    pthread_mutex_t lock;
} SRWLOCK;
#define SRWLOCK_INIT { PTHREAD_MUTEX_INITIALIZER }
static inline void InitializeSRWLock(SRWLOCK *s) {
    pthread_mutex_init(&s->lock, NULL);
}
static inline void AcquireSRWLockExclusive(SRWLOCK *s) {
    pthread_mutex_lock(&s->lock);
}
static inline void ReleaseSRWLockExclusive(SRWLOCK *s) {
    pthread_mutex_unlock(&s->lock);
}
static inline void AcquireSRWLockShared(SRWLOCK *s) {
    pthread_mutex_lock(&s->lock);
}
static inline void ReleaseSRWLockShared(SRWLOCK *s) {
    pthread_mutex_unlock(&s->lock);
}
#endif

#if !defined(_MSC_VER) && !defined(__declspec)
#define __declspec(x) __declspec_##x
#define __declspec_thread __thread
#endif

static inline UINT MapVirtualKeyW(UINT code, UINT map_type) {
    if (map_type == MAPVK_VK_TO_CHAR && code >= 0x20 && code <= 0x7E) return code;
    return 0;
}

#endif /* _WIN32 */

#if defined(MERCENARIES_APEX_BACKEND) && MERCENARIES_APEX_BACKEND
#ifndef XBOX_PROMPT_KEYBOARD
#define XBOX_PROMPT_KEYBOARD    0
#define XBOX_PROMPT_XBOX        1
#define XBOX_PROMPT_PLAYSTATION 2
#endif
static inline int xbox_InputPromptDevice(void) { return XBOX_PROMPT_XBOX; }
static inline int xbox_InputPromptController(void) { return XBOX_PROMPT_XBOX; }
static inline int pgraph_d3d11_register_ui_texture(
    uint32_t addr, uint32_t w, uint32_t h, const uint32_t *pixels)
{
    (void)addr; (void)w; (void)h; (void)pixels;
    return 0;
}
static inline void xbox_file_observe(
    void (*on_write)(HANDLE, const wchar_t *, uint64_t, const void *, uint32_t),
    void (*on_close)(HANDLE))
{
    (void)on_write; (void)on_close;
}
static inline void xbox_SetExtendedGraphicsMemory(int enabled) {
    (void)enabled;
}
static inline void d3d8_DebugArmFlipCapture(const char *path) { (void)path; }
static inline void d3d8_DebugCaptureFrameToPath(const char *path) { (void)path; }
static inline void d3d8_DebugQueueFrameCapture(const char *path) { (void)path; }
static inline void d3d8_DebugStartDisplayCapture(const char *prefix, unsigned int interval_ms, unsigned int limit) {
    (void)prefix; (void)interval_ms; (void)limit;
}
static inline void d3d8_DebugSetPresentCallback(void (*callback)(void)) { (void)callback; }
static inline uint32_t d3d8_DebugGetSubmissionSource(void) { return 0; }
static inline void d3d8_DebugSetSubmissionCallback(void (*callback)(uint64_t, int64_t, int64_t)) { (void)callback; }
static inline void d3d8_SetFrameCap(int fps) { (void)fps; }
static inline void d3d8_SetVSync(int enabled) { (void)enabled; }
static inline void d3d8_SetForceAnisotropic16x(int enabled) { (void)enabled; }
static inline void d3d8_SetPresentationAspect(float w, float h) { (void)w; (void)h; }
static inline int d3d8_ResizePresentation(unsigned int w, unsigned int h, int exclusive) {
    (void)w; (void)h; (void)exclusive; return 1;
}
static inline void d3d8_WaitForGuestFrameSlot(void) {}
static inline int d3d8_ServiceDisplayRefresh(int completed_scanout) { (void)completed_scanout; return 0; }
typedef struct D3D8FrameTimingSnapshot {
    unsigned int service_polls;
    unsigned int service_scanouts;
    unsigned long long submitted_frames;
    unsigned int vblank_refreshes;
    unsigned long long max_service_gap_ms;
} D3D8FrameTimingSnapshot;
static inline void d3d8_GetFrameTimingSnapshot(D3D8FrameTimingSnapshot *out) {
    if (out) memset(out, 0, sizeof(*out));
}
static inline unsigned int d3d8_GetFrameIntervalHistory(unsigned int cursor, double *values, unsigned int cap, unsigned int *serial) {
    (void)cursor; (void)values; (void)cap;
    if (serial) *serial = 0;
    return 0;
}
/* When building against apexJCL/xboxrecomp, preview_log.h is not present. */
#ifndef XBOX_PREVIEW_LOG_STUBS
#define XBOX_PREVIEW_LOG_STUBS
static inline int xbox_preview_log_enabled(void) { return 0; }
static inline int xbox_preview_log_init(const char *dir) { (void)dir; return 0; }
static inline void xbox_preview_log_shutdown(void) {}
static inline void xbox_preview_log_event(const char *tag, const char *fmt, ...) {
    (void)tag; (void)fmt;
}
static inline void xbox_preview_log_sample(const char *tag, const char *fmt, ...) {
    (void)tag; (void)fmt;
}
static inline void xbox_preview_log_set_crash_context(const char *ctx) { (void)ctx; }
static inline void xbox_preview_log_crash(unsigned long code, unsigned long addr) {
    (void)code; (void)addr;
}
#endif
#else
#include "preview_log.h"
#endif

#endif /* MERCENARIES_PLATFORM_COMPAT_H */
