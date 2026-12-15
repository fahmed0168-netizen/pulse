// platform_win.cpp - Win32 window, GDI present, input, paths
#include "platform.h"
#include "game.h"

#include <windows.h>
#include <mmsystem.h>
#include <shlobj.h>

#include <string>
#include <vector>

static HWND g_hwnd = nullptr;
static HDC g_dc = nullptr;
static HDC g_memdc = nullptr;
static HBITMAP g_bmp = nullptr;
static u32* g_bits = nullptr;
static int g_fbw = 0, g_fbh = 0;
static bool g_fullscreen = false;
static RECT g_windowed;
static Game* g_game = nullptr;
static LARGE_INTEGER g_qpf;
static LARGE_INTEGER g_start;
static bool g_quit = false;

static void make_dib(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (g_bmp) {
        SelectObject(g_memdc, (HBITMAP) nullptr);
        DeleteObject(g_bmp);
        g_bmp = nullptr;
    }
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    g_bmp = CreateDIBSection(g_dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    g_bits = (u32*)bits;
    if (g_bmp) SelectObject(g_memdc, g_bmp);
    g_fbw = w;
    g_fbh = h;
}

static void apply_style(bool full) {
    if (full) {
        GetWindowRect(g_hwnd, &g_windowed);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowLongPtr(g_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongPtr(g_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        RECT r = g_windowed;
        if (r.right <= r.left) {
            r.left = 80;
            r.top = 60;
            r.right = r.left + 1280 + 16;
            r.bottom = r.top + 720 + 39;
        }
        SetWindowPos(g_hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    }
    g_fullscreen = full;
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_DESTROY:
            g_quit = true;
            PostQuitMessage(0);
            return 0;
        case WM_CLOSE:
            g_quit = true;
            if (g_game) g_game->quit = true;
            DestroyWindow(h);
            return 0;
        case WM_SIZE:
            if (g_game) {
                int w = LOWORD(lp), hgt = HIWORD(lp);
                if (w > 0 && hgt > 0 && (w != g_fbw || hgt != g_fbh)) make_dib(w, hgt);
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_KEYDOWN:
            if (g_game && !(lp & 0x40000000)) {
                if (wp == VK_F11) {
                    apply_style(!g_fullscreen);
                    return 0;
                }
                g_game->key_down((int)wp);
            }
            return 0;
        case WM_KEYUP:
            if (g_game) g_game->key_up((int)wp);
            return 0;
        case WM_MOUSEMOVE:
            if (g_game) g_game->mouse_move((int)(short)LOWORD(lp), (int)(short)HIWORD(lp));
            return 0;
        case WM_LBUTTONDOWN:
            if (g_game) g_game->mouse_down((int)(short)LOWORD(lp), (int)(short)HIWORD(lp));
            return 0;
        default:
            break;
    }
    return DefWindowProc(h, msg, wp, lp);
}

static std::string narrow(const wchar_t* w) {
    char buf[1024];
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, sizeof(buf), nullptr, nullptr);
    if (n <= 0) return std::string();
    return std::string(buf);
}

static void mkdir_recursive(std::string path) {
    for (size_t i = 1; i < path.size(); i++) {
        if (path[i] == '/' || path[i] == '\\') {
            std::string sub = path.substr(0, i);
            CreateDirectoryA(sub.c_str(), nullptr);
        }
    }
    CreateDirectoryA(path.c_str(), nullptr);
}

namespace plat {

void attach_game(Game* g) { g_game = g; }

bool init(const char* title, int w, int h) {
    QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&g_start);
    timeBeginPeriod(1);

    HINSTANCE inst = GetModuleHandle(nullptr);
    WNDCLASSEXA wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = "PULSEWINDOW";
    if (!RegisterClassExA(&wc)) return false;

    RECT r = {0, 0, w, h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowExA(0, "PULSEWINDOW", title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    if (!g_hwnd) return false;
    g_dc = GetDC(g_hwnd);
    g_memdc = CreateCompatibleDC(g_dc);
    SetBkMode(g_memdc, TRANSPARENT);
    RECT cr;
    GetClientRect(g_hwnd, &cr);
    make_dib(cr.right - cr.left, cr.bottom - cr.top);
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetTimer(g_hwnd, 1, 1, nullptr);
    return true;
}

int client_width() {
    RECT cr;
    GetClientRect(g_hwnd, &cr);
    return cr.right - cr.left;
}
int client_height() {
    RECT cr;
    GetClientRect(g_hwnd, &cr);
    return cr.bottom - cr.top;
}

void shutdown() {
    timeEndPeriod(1);
    if (g_bmp) DeleteObject(g_bmp);
    if (g_memdc) DeleteDC(g_memdc);
    if (g_dc) ReleaseDC(g_hwnd, g_dc);
}

bool pump() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    if (g_quit) return false;
    if (g_game && g_game->quit) return false;
    return true;
}

void present(Frame& fb) {
    if (!g_bits || fb.w <= 0 || fb.h <= 0) return;
    if (fb.w != g_fbw || fb.h != g_fbh) make_dib(fb.w, fb.h);
    if (!g_bits) return;
    int cw = fb.w, chh = fb.h;
    if (cw == g_fbw && chh == g_fbh) {
        memcpy(g_bits, fb.px.data(), (size_t)cw * chh * 4);
        BitBlt(g_dc, 0, 0, cw, chh, g_memdc, 0, 0, SRCCOPY);
    } else {
        StretchDIBits(g_dc, 0, 0, cw, chh, 0, 0, fb.w, fb.h, fb.px.data(), nullptr, DIB_RGB_COLORS, SRCCOPY);
    }
}

double now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - g_start.QuadPart) / (double)g_qpf.QuadPart;
}

void sleep_ms(int ms) { Sleep((DWORD)ms); }

std::string exe_dir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::string p = narrow(buf);
    size_t s = p.find_last_of("/\\");
    std::string dir = s == std::string::npos ? std::string(".") : p.substr(0, s);
    for (auto& c : dir)
        if (c == '\\') c = '/';
    return dir;
}

std::string save_dir() {
    wchar_t buf[MAX_PATH];
    std::string dir = ".";
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf))) {
        dir = narrow(buf) + "/PULSE";
        for (auto& c : dir)
            if (c == '\\') c = '/';
        mkdir_recursive(dir);
    }
    return dir;
}

bool make_dir(const std::string& path) {
    mkdir_recursive(path);
    return true;
}

std::vector<std::string> list_dir(const std::string& path) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    std::string pattern = path + "/*";
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        out.push_back(fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return out;
}

void set_title(const std::string& t) { SetWindowTextA(g_hwnd, t.c_str()); }

std::string clipboard_text() {
    std::string out;
    if (!OpenClipboard(g_hwnd)) return out;
    HANDLE h = GetClipboardData(CF_TEXT);
    if (h) {
        const char* p = (const char*)GlobalLock(h);
        if (p) {
            out = p;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n' || out.back() == ' ')) out.pop_back();
    return out;
}

void* create_child(int x, int y, int w, int h) {
    HWND c = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, x, y, w, h, g_hwnd, nullptr,
                             GetModuleHandle(nullptr), nullptr);
    return (void*)c;
}

void move_child(void* win, int x, int y, int w, int h) {
    if (win) SetWindowPos((HWND)win, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

void destroy_child(void* hh) {
    if (hh) DestroyWindow((HWND)hh);
}

void toggle_fullscreen() { apply_style(!g_fullscreen); }

bool fullscreen() { return g_fullscreen; }

}  // namespace plat
