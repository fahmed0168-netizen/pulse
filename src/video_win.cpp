// video_win.cpp - yt-dlp download + mpv embedded playback over a named pipe
#include "video.h"
#include "platform.h"

#include <windows.h>

#include <string>
#include <vector>

static std::string dir_of(const std::string& p) {
    size_t s = p.find_last_of("/\\");
    return s == std::string::npos ? std::string(".") : p.substr(0, s);
}

namespace vid {

static std::string tool_path(const char* name) {
    std::string base = plat::exe_dir();
    const char* sub[] = {"mpv/", "bin/", "", "tools/"};
    for (int i = 0; i < 3; i++) {
        std::string p = base + "/" + sub[i] + name;
        if (GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    }
    return std::string();
}

bool tools_present(std::string& detail) {
    std::string yt = tool_path("yt-dlp.exe");
    std::string mpv = tool_path("mpv.exe");
    if (yt.empty() || mpv.empty()) {
        detail = "missing ";
        if (yt.empty()) detail += "yt-dlp.exe ";
        if (mpv.empty()) detail += "mpv.exe ";
        detail += "next to PULSE.exe (bin folder is fine)";
        return false;
    }
    detail = "yt-dlp and mpv found";
    return true;
}

// run a program, capture stdout to a file, wait for it
static bool run_capture(const std::string& exe, const std::string& args, const std::string& outFile,
                        int timeoutMs, int& exitCode, std::string& err) {
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle = TRUE;
    HANDLE h = CreateFileA(outFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = "cannot write " + outFile;
        return false;
    }
    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = h;
    si.hStdError = h;
    si.hStdInput = nullptr;
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    std::string cmd = "\"" + exe + "\" " + args;
    std::vector<char> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    BOOL ok = CreateProcessA(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(h);
    if (!ok) {
        err = "cannot start " + exe;
        return false;
    }
    DWORD waited = WaitForSingleObject(pi.hProcess, (DWORD)timeoutMs);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(pi.hProcess, 1);
        err = "timed out";
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    exitCode = (int)code;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return waited == WAIT_OBJECT_0;
}

static std::string read_text(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return std::string();
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

static std::string trim_cr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == '\r' || s[i] == '\n' || s[i] == ' ')) i++;
    return s.substr(i);
}

static bool is_youtube_url(const std::string& u) {
    return u.find("youtube.com/") != std::string::npos || u.find("youtu.be/") != std::string::npos;
}

bool fetch(const std::string& url, const std::string& cacheDir, VideoJob& job,
           std::function<void(const std::string&, float)> progress) {
    job.url = url;
    job.err.clear();
    std::string detail;
    if (!tools_present(detail)) {
        job.err = detail;
        return false;
    }
    if (!is_youtube_url(url)) {
        job.err = "that does not look like a YouTube link";
        return false;
    }
    std::string yt = tool_path("yt-dlp.exe");
    std::string mpv = tool_path("mpv.exe");
    plat::make_dir(cacheDir);
    if (progress) progress("asking YouTube for the video", 0.05f);

    std::string listOut = cacheDir + "/last-fetch.txt";
    // A single combined mp4 keeps ffmpeg out of the picture; 360p is plenty for
    // a background panel and it keeps software decoding cheap on old hardware.
    std::string args = "--no-playlist --no-warnings --no-progress -f \"b[ext=mp4][height<=360]/b[height<=360]/b\" "
                       "--print after_move:filepath -o \"" +
                       cacheDir + "/%(id)s.%(ext)s\" \"" + url + "\"";
    int code = 0;
    std::string err;
    if (progress) progress("downloading", 0.2f);
    bool ran = run_capture(yt, args, listOut, 15 * 60 * 1000, code, err);
    std::string out = read_text(listOut);
    if (!ran || code != 0) {
        job.err = "yt-dlp failed: " + (err.empty() ? trim_cr(out) : err);
        if (job.err.size() > 300) job.err = job.err.substr(0, 300);
        return false;
    }
    // last non-empty line is the file path
    std::string path;
    {
        size_t pos = 0;
        while (pos < out.size()) {
            size_t nl = out.find('\n', pos);
            if (nl == std::string::npos) nl = out.size();
            std::string line = trim_cr(out.substr(pos, nl - pos));
            if (!line.empty()) path = line;
            pos = nl + 1;
        }
    }
    if (path.empty() || GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        job.err = "yt-dlp did not report a downloaded file";
        return false;
    }
    job.mp4 = path;
    size_t s = path.find_last_of("/\\");
    std::string base = s == std::string::npos ? path : path.substr(s + 1);
    size_t d = base.find_last_of('.');
    job.id = d == std::string::npos ? base : base.substr(0, d);
    job.title = job.id;
    if (progress) progress("reading the audio for the chart", 0.55f);

    // mpv decodes anything YouTube serves; ask it for a plain WAV we can analyse.
    std::string wav = cacheDir + "/" + job.id + ".wav";
    if (GetFileAttributesA(wav.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::string mpvOut = cacheDir + "/last-mpv.txt";
        std::string margs = "--no-config --no-video --ao=pcm --ao-pcm-file=\"" + wav +
                            "\" --really-quiet --no-osc --input-default-bindings=no \"" + path + "\"";
        int mcode = 0;
        std::string merr;
        run_capture(mpv, margs, mpvOut, 10 * 60 * 1000, mcode, merr);
        if (GetFileAttributesA(wav.c_str()) == INVALID_FILE_ATTRIBUTES) {
            job.err = "mpv could not write the audio track";
            return false;
        }
    }
    job.wav = wav;
    if (progress) progress("ready", 1.0f);
    return true;
}

// ---------------------------------------------------------------- player

static HANDLE g_pipe = INVALID_HANDLE_VALUE;
static PROCESS_INFORMATION g_pi;
static bool g_running = false;
static char g_err[256];
static HANDLE g_thread = nullptr;
static CRITICAL_SECTION g_lock;
static bool g_lock_ready = false;
static std::vector<std::string> g_lines;
static volatile bool g_reader_run = false;
static int g_next_id = 1;

static DWORD WINAPI reader_thread(LPVOID) {
    char buf[4096];
    std::string acc;
    while (g_reader_run) {
        DWORD got = 0;
        if (!ReadFile(g_pipe, buf, sizeof(buf), &got, nullptr)) {
            Sleep(10);
            continue;
        }
        if (got == 0) {
            Sleep(10);
            continue;
        }
        acc.append(buf, got);
        size_t nl;
        while ((nl = acc.find('\n')) != std::string::npos) {
            std::string line = acc.substr(0, nl);
            acc.erase(0, nl + 1);
            EnterCriticalSection(&g_lock);
            g_lines.push_back(line);
            if (g_lines.size() > 200) g_lines.erase(g_lines.begin());
            LeaveCriticalSection(&g_lock);
        }
        if (acc.size() > 65536) acc.clear();
    }
    return 0;
}

// Send one JSON command and wait for the reply carrying its request_id.
static bool ipc_cmd(const std::string& body, std::string* data, int timeoutMs) {
    if (g_pipe == INVALID_HANDLE_VALUE) return false;
    int id = g_next_id++;
    std::string line = "{\"command\":[" + body + "],\"request_id\":" + std::to_string(id) + "}\n";
    DWORD written = 0;
    if (!WriteFile(g_pipe, line.data(), (DWORD)line.size(), &written, nullptr)) return false;
    std::string needle = "\"request_id\":" + std::to_string(id);
    DWORD start = GetTickCount();
    while (GetTickCount() - start < (DWORD)timeoutMs) {
        std::string found;
        EnterCriticalSection(&g_lock);
        for (size_t i = 0; i < g_lines.size(); i++) {
            if (g_lines[i].find(needle) != std::string::npos) {
                found = g_lines[i];
                g_lines.erase(g_lines.begin() + i);
                break;
            }
        }
        LeaveCriticalSection(&g_lock);
        if (!found.empty()) {
            size_t p = found.find("\"data\":");
            if (p != std::string::npos && data) {
                size_t q = p + 7;
                size_t e = q;
                while (e < found.size() && found[e] != ',' && found[e] != '}') e++;
                *data = found.substr(q, e - q);
            }
            return found.find("\"error\":\"success\"") != std::string::npos;
        }
        Sleep(2);
    }
    return false;
}

static bool spawn_mpv(void* child_hwnd, const std::string& mpv, const std::string& file, int volume, int mode) {
    char pipeName[128];
    snprintf(pipeName, sizeof(pipeName), "\\\\.\\pipe\\pulse-mpv-%lu", (unsigned long)GetCurrentProcessId());
    const char* vo = "";
    if (mode == 1) vo = "--vo=gpu --gpu-api=opengl ";
    else if (mode == 2) vo = "--vo=gpu --gpu-api=d3d11 ";
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "\"%s\" --no-config --idle=no --force-window=no --osc=no --ytdl=no --input-default-bindings=no "
             "--input-ipc-server=%s --wid=%llu %s--hwdec=no --cache=yes --cache-secs=20 "
             "--volume=%d --really-quiet \"%s\"",
             mpv.c_str(), pipeName, (unsigned long long)(uintptr_t)child_hwnd, vo, clampi(volume, 0, 100),
             file.c_str());
    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&g_pi, 0, sizeof(g_pi));
    std::string cmdline = cmd;
    if (!CreateProcessA(nullptr, cmdline.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                        &g_pi)) {
        snprintf(g_err, sizeof(g_err), "cannot start mpv");
        return false;
    }
    DWORD start = GetTickCount();
    while (GetTickCount() - start < 6000) {
        HANDLE h = CreateFileA(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            g_pipe = h;
            break;
        }
        if (WaitForSingleObject(g_pi.hProcess, 0) == WAIT_OBJECT_0) {
            snprintf(g_err, sizeof(g_err), "mpv exited immediately");
            return false;
        }
        Sleep(50);
    }
    if (g_pipe == INVALID_HANDLE_VALUE) {
        snprintf(g_err, sizeof(g_err), "mpv did not open its control pipe");
        return false;
    }
    g_reader_run = true;
    g_thread = CreateThread(nullptr, 0, reader_thread, nullptr, 0, nullptr);
    g_running = true;
    ipc_cmd("\"get_property\",\"time-pos\"", nullptr, 3000);
    return true;
}

// mpv's default video output is right on most machines; old cards sometimes
// need OpenGL instead of d3d11, so try that when nothing is being drawn.
bool player_start(void* child_hwnd, const std::string& file, int volume) {
    player_stop();
    std::string mpv = tool_path("mpv.exe");
    if (mpv.empty()) {
        snprintf(g_err, sizeof(g_err), "mpv.exe not found");
        return false;
    }
    if (!g_lock_ready) {
        InitializeCriticalSection(&g_lock);
        g_lock_ready = true;
    }
    for (int mode = 0; mode < 3; mode++) {
        if (!spawn_mpv(child_hwnd, mpv, file, volume, mode)) {
            player_stop();
            continue;
        }
        Sleep(1200);
        std::string v;
        bool configured = ipc_cmd("\"get_property\",\"vo-configured\"", &v, 2000) && v == "true";
        if (configured) return true;
        player_stop();
    }
    snprintf(g_err, sizeof(g_err), "mpv could not draw the video on this display driver");
    return false;
}

double player_pos() {
    std::string d;
    if (!ipc_cmd("\"get_property\",\"time-pos\"", &d, 400)) return -1;
    if (d == "null" || d.empty()) return -1;
    return atof(d.c_str());
}

bool player_playing() { return g_running; }

void player_pause(bool paused) {
    ipc_cmd(std::string("\"set_property\",\"pause\",") + (paused ? "true" : "false"), nullptr, 500);
}

void player_set_volume(int pct) {
    ipc_cmd("\"set_property\",\"volume\"," + std::to_string(clampi(pct, 0, 100)), nullptr, 500);
}

void player_stop() {
    if (g_pipe != INVALID_HANDLE_VALUE) {
        ipc_cmd("\"quit\"", nullptr, 300);
        g_reader_run = false;
        if (g_thread) {
            WaitForSingleObject(g_thread, 500);
            CloseHandle(g_thread);
            g_thread = nullptr;
        }
        CloseHandle(g_pipe);
        g_pipe = INVALID_HANDLE_VALUE;
    }
    if (g_pi.hProcess) {
        WaitForSingleObject(g_pi.hProcess, 1500);
        TerminateProcess(g_pi.hProcess, 0);
        CloseHandle(g_pi.hThread);
        CloseHandle(g_pi.hProcess);
        memset(&g_pi, 0, sizeof(g_pi));
    }
    g_running = false;
}

const char* player_last_error() { return g_err; }

}  // namespace vid
