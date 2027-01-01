#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include "platform.h"

#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <objidl.h>
#include <shlobj.h>
#include <gdiplus.h>

#include <atomic>
#include <cstdio>
#include <thread>

#include "gl.h"

#define X(u, n) PFNGL##u##PROC gl##n = nullptr;
GL_FUNCS(X)
#undef X

// Laptops with two graphics chips: ask for the faster one.
extern "C" { __declspec(dllexport) DWORD NvOptimusEnablement = 1; __declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1; }

namespace platform {
static HWND wnd; static HDC dc; static HGLRC rc; static Input* in; static bool alive = true, captured = false;
static WINDOWPLACEMENT windowed = [] { WINDOWPLACEMENT w{}; w.length = sizeof w; return w; }();
static BOOL(WINAPI* swapInterval)(int) = nullptr;

static void applyCapture() {
    bool want = captured && GetForegroundWindow() == wnd;
    static bool hidden = false;
    if (want) { RECT r; GetClientRect(wnd, &r); MapWindowPoints(wnd, nullptr, reinterpret_cast<POINT*>(&r), 2); ClipCursor(&r); SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2); }
    else ClipCursor(nullptr);
    if (want != hidden) { ShowCursor(!want); hidden = want; }
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (!in) return DefWindowProcW(h, m, w, l);
    auto button = [&](int b, bool d) { in->mdown[b] = d; (d ? in->mpressed : in->mreleased)[b] = true; if (d) SetCapture(h); else ReleaseCapture(); return LRESULT(0); };
    switch (m) {
        case WM_CLOSE: alive = false; return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (w < 256) { if (!(l & (1 << 30))) in->pressed[w] = true; in->down[w] = true; if (w == VK_BACK && (l & (1 << 30))) in->pressed[w] = true; }
            if (m == WM_SYSKEYDOWN && w != VK_F4) return 0;
            break;
        case WM_KEYUP: case WM_SYSKEYUP: if (w < 256) { in->down[w] = false; in->released[w] = true; } break;
        case WM_CHAR: if (w >= 32 && w < 127) in->text += char(w); return 0;
        case WM_LBUTTONDOWN: return button(0, true); case WM_LBUTTONUP: return button(0, false);
        case WM_RBUTTONDOWN: return button(1, true); case WM_RBUTTONUP: return button(1, false);
        case WM_MBUTTONDOWN: return button(2, true); case WM_MBUTTONUP: return button(2, false);
        case WM_MOUSEMOVE: in->mx = float(GET_X_LPARAM(l)); in->my = float(GET_Y_LPARAM(l)); return 0;
        case WM_MOUSEWHEEL: in->wheel += GET_WHEEL_DELTA_WPARAM(w) / 120.f; return 0;
        case WM_INPUT: {
            RAWINPUT r; UINT n = sizeof r;
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) != UINT(-1) && r.header.dwType == RIM_TYPEMOUSE && !(r.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
                in->dx += float(r.data.mouse.lLastX); in->dy += float(r.data.mouse.lLastY);
            }
            break;
        }
        case WM_KILLFOCUS: { bool f = false; auto keep = in->mx; auto keepY = in->my; *in = Input{}; in->mx = keep; in->my = keepY; in->focus = f; applyCapture(); return 0; }
        case WM_SETFOCUS: in->focus = true; applyCapture(); return 0;
        case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

bool create(int w, int h, const char* title, bool visible) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW c{}; c.style = CS_OWNDC; c.lpfnWndProc = proc; c.hInstance = inst; c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW)); c.lpszClassName = L"Saltmarket"; c.hbrBackground = CreateSolidBrush(RGB(0x22, 0x38, 0x4F)); c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassW(&c);
    auto modern = [](HWND win, HDC d, HGLRC* out) {
        PIXELFORMATDESCRIPTOR p{}; p.nSize = sizeof p; p.nVersion = 1; p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; p.cColorBits = 32; p.cDepthBits = 0; (void)win;
        SetPixelFormat(d, ChoosePixelFormat(d, &p), &p);
        HGLRC old = wglCreateContext(d); if (!old) return false; wglMakeCurrent(d, old);
        using Make = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
        auto make = reinterpret_cast<Make>(reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));
        if (!make) return false;
        const int at[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};
        *out = make(d, nullptr, at);
        wglMakeCurrent(nullptr, nullptr); wglDeleteContext(old);
        return *out != nullptr && wglMakeCurrent(d, *out);
    };
    RECT r{0, 0, w, h}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    std::wstring t(title, title + strlen(title));
    int ww = r.right - r.left, hh = r.bottom - r.top;
    wnd = CreateWindowW(c.lpszClassName, t.c_str(), WS_OVERLAPPEDWINDOW, std::max(0, (GetSystemMetrics(SM_CXSCREEN) - ww) / 2), std::max(0, (GetSystemMetrics(SM_CYSCREEN) - hh) / 2), ww, hh, nullptr, nullptr, inst, nullptr);
    dc = GetDC(wnd);
    if (!modern(wnd, dc, &rc)) return false;
    HMODULE gl = LoadLibraryA("opengl32.dll"); const char* missing = nullptr;
    auto load = [&](const char* n) { void* p = reinterpret_cast<void*>(wglGetProcAddress(n)); if (reinterpret_cast<intptr_t>(p) <= 3) p = reinterpret_cast<void*>(GetProcAddress(gl, n)); if (!p) missing = n; return p; };
#define X(u, n) gl##n = reinterpret_cast<PFNGL##u##PROC>(load("gl" #n));
    GL_FUNCS(X)
#undef X
    auto text = [](uint32_t what) { auto s = reinterpret_cast<const char*>(glGetString ? glGetString(what) : nullptr); return std::string(s ? s : "unknown"); };
    log("graphics " + text(GL_RENDERER) + ", " + text(GL_VENDOR)); log("driver " + text(GL_VERSION) + ", shaders " + text(GL_SHADING_LANGUAGE_VERSION));
    if (missing) { log(std::string("driver has no ") + missing); return false; }
    swapInterval = reinterpret_cast<BOOL(WINAPI*)(int)>(reinterpret_cast<void*>(wglGetProcAddress("wglSwapIntervalEXT")));
    RAWINPUTDEVICE rid{1, 2, 0, wnd}; RegisterRawInputDevices(&rid, 1, sizeof rid);
    for (int k = 0; k < 2; k++) { if (k && visible) { ShowWindow(wnd, SW_SHOW); SetForegroundWindow(wnd); } glClearColor(.133f, .22f, .31f, 1); glClear(GL_COLOR_BUFFER_BIT); SwapBuffers(dc); }  // a calm colour while the game loads
    return true;
}

bool pump(Input& i) {
    in = &i; MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    if (captured) applyCapture();
    return alive;
}
void swap() { SwapBuffers(dc); }
void size(int& w, int& h) { RECT r; GetClientRect(wnd, &r); w = std::max(1L, r.right); h = std::max(1L, r.bottom); }
void captureMouse(bool on) { if (on != captured) { captured = on; applyCapture(); } }
void vsync(bool on) { if (swapInterval) swapInterval(on); }
void toggleFullscreen() {
    LONG s = GetWindowLongW(wnd, GWL_STYLE);
    if (s & WS_OVERLAPPEDWINDOW) {
        MONITORINFO mi{}; mi.cbSize = sizeof mi; GetWindowPlacement(wnd, &windowed); GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(wnd, GWL_STYLE, s & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(wnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else { SetWindowLongW(wnd, GWL_STYLE, s | WS_OVERLAPPEDWINDOW); SetWindowPlacement(wnd, &windowed); SetWindowPos(wnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); }
}
double now() { static LARGE_INTEGER f{}, s{}; LARGE_INTEGER t; if (!f.QuadPart) { QueryPerformanceFrequency(&f); QueryPerformanceCounter(&s); } QueryPerformanceCounter(&t); return double(t.QuadPart - s.QuadPart) / double(f.QuadPart); }
void log(const std::string& line) {
    static FILE* f = fopen(savePath("log.txt").c_str(), "w"); if (!f) return;
    fprintf(f, "%7.2f  %s\n", now(), line.c_str()); fflush(f);
}
void fatal(const std::string& m) { log("STOPPED: " + m); fprintf(stderr, "%s\n", m.c_str()); if (IsWindowVisible(wnd) || !wnd) MessageBoxA(wnd, m.c_str(), "Saltmarket", MB_ICONERROR); ExitProcess(1); }

static std::string narrow(const std::wstring& w) { int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr); std::string s(size_t(std::max(1, n)), 0); WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr); s.pop_back(); return s; }
std::string assetPath(const std::string& rel) {
    static std::string base = [] { wchar_t p[1024]; GetModuleFileNameW(nullptr, p, 1024); std::string s = narrow(p); s = s.substr(0, s.find_last_of("\\/")); for (std::string t : {s + "/assets/", s + "/../assets/"}) if (GetFileAttributesA(t.c_str()) != INVALID_FILE_ATTRIBUTES) return t; return s + "/assets/"; }();
    return base + rel;
}
std::string savePath(const std::string& file) {
    static std::string base = [] { if (const char* e = std::getenv("SALTMARKET_SAVES")) return std::string(e) + "\\"; wchar_t p[MAX_PATH]; std::string s = "."; if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, p))) s = narrow(p); s += "\\Saltmarket"; CreateDirectoryA(s.c_str(), nullptr); return s + "\\"; }();
    return base + file;
}
std::string readFile(const std::string& p) { std::string s; if (FILE* f = fopen(p.c_str(), "rb")) { char b[65536]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n); fclose(f); } return s; }

bool loadImage(const std::string& path, int& w, int& h, std::vector<uint8_t>& out) {
    using namespace Gdiplus;
    ULONG_PTR tok; GdiplusStartupInput si; if (GdiplusStartup(&tok, &si, nullptr) != Ok) return false;
    bool ok = false;
    {
        std::wstring wp(path.begin(), path.end()); Bitmap b(wp.c_str());
        w = int(b.GetWidth()); h = int(b.GetHeight()); BitmapData d; Rect r(0, 0, w, h);
        if (w > 0 && b.LockBits(&r, ImageLockModeRead, PixelFormat32bppARGB, &d) == Ok) {
            out.resize(size_t(w) * size_t(h) * 4);
            for (int y = 0; y < h; y++) { auto s = static_cast<uint8_t*>(d.Scan0) + y * d.Stride; auto t = &out[size_t(y) * size_t(w) * 4]; for (int x = 0; x < w; x++, s += 4, t += 4) { t[0] = s[2]; t[1] = s[1]; t[2] = s[0]; t[3] = s[3]; } }
            b.UnlockBits(&d); ok = true;
        }
    }
    GdiplusShutdown(tok);
    return ok;
}

FontFace openFont(const wchar_t* name, int weight, int px) {
    FontFace f; HDC d = CreateCompatibleDC(nullptr);
    HFONT h = CreateFontW(-px, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, name);
    SelectObject(d, h); TEXTMETRICW t; GetTextMetricsW(d, &t); f.dc = d; f.font = h; f.ascent = float(t.tmAscent); f.height = float(t.tmHeight);
    return f;
}
GlyphBitmap glyph(const FontFace& f, uint32_t ch) {
    GlyphBitmap g; GLYPHMETRICS m; MAT2 id{{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    HDC d = static_cast<HDC>(f.dc); DWORD n = GetGlyphOutlineW(d, ch, GGO_BITMAP, &m, 0, nullptr, &id);
    if (n == GDI_ERROR) return g;
    g.advance = float(m.gmCellIncX);
    if (!n) return g;
    std::vector<uint8_t> b(n); GetGlyphOutlineW(d, ch, GGO_BITMAP, &m, n, b.data(), &id);
    g.w = int(m.gmBlackBoxX); g.h = int(m.gmBlackBoxY); g.ox = int(m.gmptGlyphOrigin.x); g.oy = int(m.gmptGlyphOrigin.y);
    size_t pitch = size_t((g.w + 31) / 32 * 4); g.on.resize(size_t(g.w) * size_t(g.h));
    for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) g.on[size_t(y * g.w + x)] = b[size_t(y) * pitch + size_t(x / 8)] >> (7 - x % 8) & 1;
    return g;
}
void closeFont(FontFace& f) { DeleteDC(static_cast<HDC>(f.dc)); DeleteObject(static_cast<HFONT>(f.font)); f = {}; }

static std::thread audioThread; static std::atomic<bool> audioRun{false};
bool startAudio(std::function<void(float*, int)> fill) {
    WAVEFORMATEX wf{}; wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 2; wf.nSamplesPerSec = 44100; wf.wBitsPerSample = 16; wf.nBlockAlign = 4; wf.nAvgBytesPerSec = 176400;
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr); HWAVEOUT out;
    if (waveOutOpen(&out, WAVE_MAPPER, &wf, reinterpret_cast<DWORD_PTR>(ev), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { CloseHandle(ev); return false; }
    audioRun = true;
    audioThread = std::thread([=] {
        constexpr int N = 1024, B = 4; static int16_t pcm[B][N * 2]; static float mix[N * 2]; WAVEHDR h[B]{};
        for (int i = 0; i < B; i++) { h[i].lpData = reinterpret_cast<LPSTR>(pcm[i]); h[i].dwBufferLength = sizeof pcm[i]; waveOutPrepareHeader(out, &h[i], sizeof h[i]); h[i].dwFlags |= WHDR_DONE; }
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
        while (audioRun) {
            for (int i = 0; i < B; i++) if (h[i].dwFlags & WHDR_DONE) {
                fill(mix, N);
                for (int k = 0; k < N * 2; k++) pcm[i][k] = int16_t(clampv(mix[k], -1.f, 1.f) * 32000);
                h[i].dwFlags &= ~DWORD(WHDR_DONE); waveOutWrite(out, &h[i], sizeof h[i]);
            }
            WaitForSingleObject(ev, 50);
        }
        waveOutReset(out); for (auto& x : h) waveOutUnprepareHeader(out, &x, sizeof x); waveOutClose(out); CloseHandle(ev);
    });
    return true;
}
void stopAudio() { if (audioRun.exchange(false)) audioThread.join(); }

bool touchScreen() { return false; }
void notice(const std::string& message) { fatal(message); }
float residentMb() { return 0; }
float totalRamMb() { return 0; }
bool takeLowMemory() { return false; }
float refreshRate() { return 0; }
double cpuTime() { return now(); }
void trace(const std::string&) {}
float uiDensity() { return 0; }
void showKeyboard(bool) {}
void wifiLock(bool) {}
bool takeSuspend() { return false; }
bool takeResume() { return false; }
unsigned contextGeneration() { return 0; }
std::string launchMode() { return ""; }
std::string launchExtra(const std::string&) { return ""; }
}  // namespace platform
