/* Kid Keyboard Lock
 *
 * A small Windows tray app that, while blocking is ON:
 *   - lets through only letters, digits, punctuation, Space, Enter,
 *     Backspace and Shift, and only while Notepad is the active window;
 *   - blocks every other key (Windows, Alt, Ctrl, Tab, Esc, F-keys, arrows,
 *     Caps Lock, media / launch / volume keys, Print Screen, ...);
 *   - lets mouse clicks through only on the app's own corner button
 *     (left = lock/unlock, right = switch keyboard language); everything
 *     else is blocked; the scroll wheel only works over Notepad's text;
 *   - temporarily switches off the Sticky Keys / Filter Keys / Toggle Keys
 *     shortcuts (5x Shift, holding Right Shift) and restores them afterwards.
 *
 * Blocking is turned ON with one click on the corner button (or the tray
 * icon) and OFF by pressing and holding the corner button for 3 seconds.
 * The app starts with blocking OFF.
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#include "draw.h"

#define APP_NAME        L"Kid Keyboard Lock"
#define WM_TRAY         (WM_APP + 1)
#define WM_HOOK_ENABLE  (WM_APP + 2)
#define WM_HOOK_DISABLE (WM_APP + 3)
#define TRAY_ID         1
#define IDM_ON          100
#define IDM_QUIT        101
#define TIMER_HOLD      1
#define TIMER_TOPMOST   2
#define TIMER_LANGCHECK 3
#define KL_MAGIC        ((ULONG_PTR)0x4B4C4F43) /* marks our own injected keys */
#define HOLD_MS         3000
#define BTN_BASE        64   /* button size at 100% scaling */
#define MARGIN_BASE     12

/* ---------------------------------------------------------------- state */
static volatile LONG g_blocking = 0;
static HINSTANCE g_inst;
static HWND g_main, g_btn;
static DWORD g_hookThreadId;
static HANDLE g_hookThread;
static UINT g_msgTaskbarCreated;
static NOTIFYICONDATAW g_nid;
static HICON g_icoOn, g_icoOff;
static HWINEVENTHOOK g_winEvent;
static HWND g_lastNotepad;

static int g_size = BTN_BASE, g_btnX, g_btnY;
static HDC g_memDC;
static HBITMAP g_dib, g_dibOld;
static void *g_bits;
static int g_dibSize;

static BOOL g_holding, g_pressWhileOff;
static DWORD g_holdStart;
static float g_progress;

static BOOL g_accSaved;
static STICKYKEYS g_sk;
static FILTERKEYS g_fk;
static TOGGLEKEYS g_tk;

/* ------------------------------------------------------- Notepad checks */
static BOOL IsNotepadProcess(HWND top) {
    DWORD pid = 0;
    GetWindowThreadProcessId(top, &pid);
    if (!pid) return FALSE;
    BOOL res = FALSE;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) {
        WCHAR path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, path, &n)) {
            const WCHAR *base = wcsrchr(path, L'\\');
            base = base ? base + 1 : path;
            res = (_wcsicmp(base, L"notepad.exe") == 0);
        }
        CloseHandle(h);
    }
    return res;
}

/* Called from the hook thread on every key press, so cache the answer. */
static __thread HWND t_cacheWnd;
static __thread BOOL t_cacheRes;

static BOOL IsNotepadWindow(HWND top) {
    if (!top) return FALSE;
    if (top == t_cacheWnd) return t_cacheRes;
    WCHAR cls[64];
    BOOL res = FALSE;
    if (GetClassNameW(top, cls, 64) && wcscmp(cls, L"Notepad") == 0) res = TRUE;
    else res = IsNotepadProcess(top);
    t_cacheWnd = top;
    t_cacheRes = res;
    return res;
}

static BOOL ForegroundIsNotepad(void) {
    return IsNotepadWindow(GetForegroundWindow());
}

/* Is this window Notepad's text-editing control? */
static BOOL IsNotepadTextArea(HWND w) {
    WCHAR cls[64];
    if (!w || !GetClassNameW(w, cls, 64)) return FALSE;
    if (_wcsnicmp(cls, L"RichEdit", 8) != 0 && _wcsicmp(cls, L"Edit") != 0) return FALSE;
    return IsNotepadWindow(GetAncestor(w, GA_ROOT));
}

static BOOL IsOurButton(HWND w) {
    return w && (w == g_btn || GetAncestor(w, GA_ROOT) == g_btn);
}

/* ---------------------------------------------------------- key filter */
static BOOL IsAllowedKey(DWORD vk) {
    if (vk >= 'A' && vk <= 'Z') return TRUE;
    if (vk >= '0' && vk <= '9') return TRUE;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return TRUE;
    switch (vk) {
    case VK_SPACE: case VK_RETURN: case VK_BACK:
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
    /* punctuation keys (also Hebrew letters such as ת ץ ף on the Hebrew layout) */
    case VK_OEM_1: case VK_OEM_PLUS: case VK_OEM_COMMA: case VK_OEM_MINUS:
    case VK_OEM_PERIOD: case VK_OEM_2: case VK_OEM_3: case VK_OEM_4:
    case VK_OEM_5: case VK_OEM_6: case VK_OEM_7: case VK_OEM_8: case VK_OEM_102:
        return TRUE;
    }
    return FALSE;
}

/* ---------------------------------------------------------------- hooks */
static HHOOK g_kbHook, g_msHook;
static BYTE g_keyDownBlocked[256];
static BOOL g_blkL, g_blkR, g_blkM, g_blkX;

static LRESULT CALLBACK KeyboardProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        const KBDLLHOOKSTRUCT *k = (const KBDLLHOOKSTRUCT *)lp;
        if (k->dwExtraInfo == KL_MAGIC) /* our own Alt+Shift language switch */
            return CallNextHookEx(NULL, code, wp, lp);
        DWORD vk = k->vkCode & 0xFF;
        BOOL up = (wp == WM_KEYUP || wp == WM_SYSKEYUP);
        if (!up) {
            if (g_blocking && !(IsAllowedKey(vk) && ForegroundIsNotepad())) {
                g_keyDownBlocked[vk] = 1;
                return 1;
            }
            g_keyDownBlocked[vk] = 0;
        } else if (g_keyDownBlocked[vk]) {
            /* swallow the release of a key whose press we swallowed */
            g_keyDownBlocked[vk] = 0;
            return 1;
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

/* While blocking, clicks only reach the app's own corner button. */
static BOOL ClickAllowed(POINT pt) {
    return IsOurButton(WindowFromPoint(pt));
}

static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        const MSLLHOOKSTRUCT *m = (const MSLLHOOKSTRUCT *)lp;
        switch (wp) {
        case WM_LBUTTONDOWN:
            g_blkL = g_blocking && !ClickAllowed(m->pt);
            if (g_blkL) return 1;
            break;
        case WM_LBUTTONUP:
            if (g_blkL) { g_blkL = FALSE; return 1; }
            break;
        case WM_RBUTTONDOWN:
            g_blkR = g_blocking && !ClickAllowed(m->pt);
            if (g_blkR) return 1;
            break;
        case WM_RBUTTONUP:
            if (g_blkR) { g_blkR = FALSE; return 1; }
            break;
        case WM_MBUTTONDOWN:
            g_blkM = g_blocking;
            if (g_blkM) return 1;
            break;
        case WM_MBUTTONUP:
            if (g_blkM) { g_blkM = FALSE; return 1; }
            break;
        case WM_XBUTTONDOWN:
            g_blkX = g_blocking;
            if (g_blkX) return 1;
            break;
        case WM_XBUTTONUP:
            if (g_blkX) { g_blkX = FALSE; return 1; }
            break;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            if (g_blocking && !IsNotepadTextArea(WindowFromPoint(m->pt))) return 1;
            break;
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

/* Install fresh hooks before removing old ones, so there is never a gap.
 * Re-installing periodically also recovers if Windows ever drops a hook. */
static void InstallHooks(void) {
    HHOOK k = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardProc, g_inst, 0);
    HHOOK m = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, g_inst, 0);
    if (k) { if (g_kbHook) UnhookWindowsHookEx(g_kbHook); g_kbHook = k; }
    if (m) { if (g_msHook) UnhookWindowsHookEx(g_msHook); g_msHook = m; }
}

static void RemoveHooks(void) {
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = NULL; }
    if (g_msHook) { UnhookWindowsHookEx(g_msHook); g_msHook = NULL; }
}

/* Hooks live on their own high-priority thread so the UI can never slow
 * down typing. */
static DWORD WINAPI HookThread(LPVOID ready) {
    MSG msg;
    PeekMessageW(&msg, NULL, WM_USER, WM_USER, PM_NOREMOVE); /* create queue */
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    SetEvent((HANDLE)ready);
    UINT_PTR timer = 0;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_HOOK_ENABLE) {
            InstallHooks();
            if (!timer) timer = SetTimer(NULL, 0, 5000, NULL);
        } else if (msg.message == WM_HOOK_DISABLE) {
            RemoveHooks();
            if (timer) { KillTimer(NULL, timer); timer = 0; }
        } else if (msg.message == WM_TIMER && timer && msg.wParam == timer) {
            if (g_blocking) InstallHooks();
        }
    }
    if (timer) KillTimer(NULL, timer);
    RemoveHooks();
    return 0;
}

/* ------------------------------------------- accessibility shortcuts */
static void DisableAccessibilityShortcuts(void) {
    if (g_accSaved) return;
    g_sk.cbSize = sizeof g_sk;
    g_fk.cbSize = sizeof g_fk;
    g_tk.cbSize = sizeof g_tk;
    SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof g_sk, &g_sk, 0);
    SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof g_fk, &g_fk, 0);
    SystemParametersInfoW(SPI_GETTOGGLEKEYS, sizeof g_tk, &g_tk, 0);
    g_accSaved = TRUE;

    /* Changes are for this session only (no SPIF_UPDATEINIFILE). */
    STICKYKEYS sk = g_sk;
    if (!(sk.dwFlags & SKF_STICKYKEYSON)) {
        sk.dwFlags &= ~(SKF_HOTKEYACTIVE | SKF_CONFIRMHOTKEY);
        SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof sk, &sk, 0);
    }
    FILTERKEYS fk = g_fk;
    if (!(fk.dwFlags & FKF_FILTERKEYSON)) {
        fk.dwFlags &= ~(FKF_HOTKEYACTIVE | FKF_CONFIRMHOTKEY);
        SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof fk, &fk, 0);
    }
    TOGGLEKEYS tk = g_tk;
    if (!(tk.dwFlags & TKF_TOGGLEKEYSON)) {
        tk.dwFlags &= ~(TKF_HOTKEYACTIVE | TKF_CONFIRMHOTKEY);
        SystemParametersInfoW(SPI_SETTOGGLEKEYS, sizeof tk, &tk, 0);
    }
}

static void RestoreAccessibilityShortcuts(void) {
    if (!g_accSaved) return;
    SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof g_sk, &g_sk, 0);
    SystemParametersInfoW(SPI_SETFILTERKEYS, sizeof g_fk, &g_fk, 0);
    SystemParametersInfoW(SPI_SETTOGGLEKEYS, sizeof g_tk, &g_tk, 0);
    g_accSaved = FALSE;
}

/* ------------------------------------------------------------- drawing */
static void RenderButton(void) {
    if (!g_memDC) g_memDC = CreateCompatibleDC(NULL);
    if (g_dibSize != g_size || !g_dib) {
        BITMAPINFO bi;
        ZeroMemory(&bi, sizeof bi);
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = g_size;
        bi.bmiHeader.biHeight = -g_size;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void *bits = NULL;
        HBITMAP dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        if (!dib) return;
        HBITMAP prev = (HBITMAP)SelectObject(g_memDC, dib);
        if (g_dib) DeleteObject(g_dib); else g_dibOld = prev;
        g_dib = dib;
        g_bits = bits;
        g_dibSize = g_size;
    }
    kl_draw_lock((unsigned char *)g_bits, g_size, g_blocking ? 1 : 0,
                 g_holding ? g_progress : 0.0f, 0, 1);
    GdiFlush();
    POINT src = {0, 0}, pos = {g_btnX, g_btnY};
    SIZE sz = {g_size, g_size};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(g_btn, NULL, &pos, &sz, g_memDC, &src, 0, &bf, ULW_ALPHA);
}

static HICON MakeIcon(int s, BOOL on) {
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = s;
    bi.bmiHeader.biHeight = -s;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP color = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!color) return NULL;
    kl_draw_lock((unsigned char *)bits, s, on, 0.0f, 1, 0);
    GdiFlush();
    int stride = ((s + 15) / 16) * 2;
    void *zeros = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)stride * s);
    HBITMAP mask = CreateBitmap(s, s, 1, 1, zeros);
    ICONINFO ii = {TRUE, 0, 0, mask, color};
    HICON ico = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    HeapFree(GetProcessHeap(), 0, zeros);
    return ico;
}

/* --------------------------------------------------------------- DPI */
static UINT PrimaryDpi(void) {
    typedef HRESULT(WINAPI * GetDpiForMonitor_t)(HMONITOR, int, UINT *, UINT *);
    static GetDpiForMonitor_t fn;
    static BOOL tried;
    if (!tried) {
        tried = TRUE;
        HMODULE sh = LoadLibraryW(L"shcore.dll");
        if (sh) fn = (GetDpiForMonitor_t)(void *)GetProcAddress(sh, "GetDpiForMonitor");
    }
    POINT origin = {0, 0};
    HMONITOR mon = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    UINT dx = 96, dy = 96;
    if (fn && SUCCEEDED(fn(mon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy))) return dx;
    HDC dc = GetDC(NULL);
    dx = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    return dx ? dx : 96;
}

/* Bottom-right of the primary monitor, just above the taskbar / tray. */
static void PositionButton(void) {
    POINT origin = {0, 0};
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
    UINT dpi = PrimaryDpi();
    g_size = MulDiv(BTN_BASE, dpi, 96);
    int margin = MulDiv(MARGIN_BASE, dpi, 96);
    g_btnX = mi.rcWork.right - g_size - margin;
    g_btnY = mi.rcWork.bottom - g_size - margin;
    RenderButton();
    SetWindowPos(g_btn, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---------------------------------------------------------------- tray */
static void UpdateTray(BOOL add) {
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_main;
    g_nid.uID = TRAY_ID;
    g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_SHOWTIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = g_blocking ? g_icoOn : g_icoOff;
    lstrcpynW(g_nid.szTip,
              g_blocking ? L"Kid Keyboard Lock: blocking is ON\n"
                           L"Hold the corner button for 3 seconds to turn it off"
                         : L"Kid Keyboard Lock: blocking is OFF\n"
                           L"Click the corner button to turn it on",
              ARRAYSIZE(g_nid.szTip));
    if (add) {
        Shell_NotifyIconW(NIM_ADD, &g_nid);
        g_nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    }
}

/* ------------------------------------------------------------ toggling */
static void FocusNotepad(void) {
    if (ForegroundIsNotepad()) return;
    HWND target = NULL;
    if (g_lastNotepad && IsWindow(g_lastNotepad) && IsWindowVisible(g_lastNotepad))
        target = g_lastNotepad;
    if (!target) target = FindWindowW(L"Notepad", NULL);
    if (!target) return;
    if (IsIconic(target)) ShowWindow(target, SW_RESTORE);
    SetForegroundWindow(target);
}

/* ------------------------------------------------- language switching */
static HWND g_langTarget;
static HKL g_langBefore;

/* The window whose language we switch: the active window, or Notepad if
 * the active window is the taskbar / nothing useful. */
static HWND LanguageTarget(void) {
    HWND fg = GetForegroundWindow();
    if (fg && fg != g_main && fg != g_btn) {
        WCHAR cls[64];
        if (!GetClassNameW(fg, cls, 64) ||
            (wcscmp(cls, L"Shell_TrayWnd") != 0 && wcscmp(cls, L"Progman") != 0 &&
             wcscmp(cls, L"WorkerW") != 0))
            return fg;
    }
    if (g_lastNotepad && IsWindow(g_lastNotepad)) return g_lastNotepad;
    return fg;
}

static HKL LayoutOf(HWND w) {
    return GetKeyboardLayout(GetWindowThreadProcessId(w, NULL));
}

/* Right-click on the button: move to the next installed keyboard language. */
static void SwitchLanguage(void) {
    HWND top = LanguageTarget();
    if (!top) return;
    HKL list[16];
    int n = GetKeyboardLayoutList(16, list);
    if (n < 2) return;
    HKL cur = LayoutOf(top), next = list[0];
    for (int i = 0; i < n; i++)
        if (list[i] == cur) { next = list[(i + 1) % n]; break; }
    if (next == cur) return;

    /* Ask the focused window to change its input language. */
    HWND dest = top;
    GUITHREADINFO gti;
    gti.cbSize = sizeof gti;
    if (GetGUIThreadInfo(GetWindowThreadProcessId(top, NULL), &gti) && gti.hwndFocus)
        dest = gti.hwndFocus;
    PostMessageW(dest, WM_INPUTLANGCHANGEREQUEST, 0, (LPARAM)next);

    /* If that didn't take effect, fall back to pressing Alt+Shift for it. */
    g_langTarget = top;
    g_langBefore = cur;
    SetTimer(g_btn, TIMER_LANGCHECK, 350, NULL);
}

static void LanguageFallback(void) {
    if (!g_langTarget || !IsWindow(g_langTarget)) return;
    if (LayoutOf(g_langTarget) != g_langBefore) return; /* it worked */
    if (GetForegroundWindow() != g_langTarget) return;
    INPUT in[4];
    ZeroMemory(in, sizeof in);
    WORD keys[4] = {VK_LMENU, VK_LSHIFT, VK_LSHIFT, VK_LMENU};
    for (int i = 0; i < 4; i++) {
        in[i].type = INPUT_KEYBOARD;
        in[i].ki.wVk = keys[i];
        in[i].ki.wScan = (WORD)MapVirtualKeyW(keys[i], MAPVK_VK_TO_VSC);
        in[i].ki.dwFlags = (i >= 2) ? KEYEVENTF_KEYUP : 0;
        in[i].ki.dwExtraInfo = KL_MAGIC;
    }
    SendInput(4, in, sizeof(INPUT));
}

static void SetBlocking(BOOL on) {
    if ((on ? 1 : 0) == g_blocking) return;
    if (on) {
        DisableAccessibilityShortcuts();
        InterlockedExchange(&g_blocking, 1);
        PostThreadMessageW(g_hookThreadId, WM_HOOK_ENABLE, 0, 0);
        FocusNotepad();
    } else {
        InterlockedExchange(&g_blocking, 0);
        PostThreadMessageW(g_hookThreadId, WM_HOOK_DISABLE, 0, 0);
        RestoreAccessibilityShortcuts();
    }
    RenderButton();
    UpdateTray(FALSE);
}

static void CancelHold(void) {
    if (g_holding) {
        g_holding = FALSE;
        g_progress = 0;
        KillTimer(g_btn, TIMER_HOLD);
        RenderButton();
    }
}

static BOOL CursorOverButton(void) {
    POINT pt;
    GetCursorPos(&pt);
    float cx = g_btnX + g_size / 2.0f, cy = g_btnY + g_size / 2.0f;
    float dx = pt.x - cx, dy = pt.y - cy, r = g_size / 2.0f;
    return dx * dx + dy * dy <= r * r;
}

/* ------------------------------------------------------ window procs */
static LRESULT CALLBACK ButtonProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; /* never steal focus from Notepad */
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND));
        return TRUE;
    case WM_LBUTTONDOWN:
        SetCapture(h);
        if (g_blocking) {
            g_holding = TRUE;
            g_progress = 0;
            g_holdStart = GetTickCount();
            SetTimer(h, TIMER_HOLD, 16, NULL);
            RenderButton();
        } else {
            g_pressWhileOff = TRUE;
        }
        return 0;
    case WM_LBUTTONUP: {
        BOOL wasPressOff = g_pressWhileOff;
        g_pressWhileOff = FALSE;
        CancelHold();
        if (GetCapture() == h) ReleaseCapture();
        if (wasPressOff && !g_blocking && CursorOverButton()) SetBlocking(TRUE);
        return 0;
    }
    case WM_RBUTTONDOWN:
        return 0;
    case WM_RBUTTONUP:
        if (CursorOverButton()) SwitchLanguage();
        return 0;
    case WM_CONTEXTMENU:
        return 0;
    case WM_CAPTURECHANGED:
        g_pressWhileOff = FALSE;
        CancelHold();
        return 0;
    case WM_TIMER:
        if (wp == TIMER_HOLD && g_holding) {
            if (!CursorOverButton()) {
                CancelHold();
                if (GetCapture() == h) ReleaseCapture();
                return 0;
            }
            DWORD elapsed = GetTickCount() - g_holdStart;
            g_progress = (float)elapsed / HOLD_MS;
            if (g_progress >= 1.0f) {
                g_holding = FALSE;
                g_progress = 0;
                KillTimer(h, TIMER_HOLD);
                SetBlocking(FALSE);
                if (GetCapture() == h) ReleaseCapture();
            } else {
                RenderButton();
            }
        } else if (wp == TIMER_LANGCHECK) {
            KillTimer(h, TIMER_LANGCHECK);
            LanguageFallback();
        } else if (wp == TIMER_TOPMOST) {
            SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        return 0;
    case WM_DPICHANGED:
        PositionButton();
        return 0;
    case WM_CLOSE:
        return 0; /* only quit from the tray menu */
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void Shutdown(void) {
    static BOOL done;
    if (done) return;
    done = TRUE;
    SetBlocking(FALSE);
    RestoreAccessibilityShortcuts();
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    PostThreadMessageW(g_hookThreadId, WM_QUIT, 0, 0);
    if (g_hookThread) WaitForSingleObject(g_hookThread, 2000);
    if (g_winEvent) UnhookWinEvent(g_winEvent);
}

static void ShowTrayMenu(void) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0,
                g_blocking ? L"Blocking is ON" : L"Blocking is OFF");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (g_blocking ? MF_GRAYED : 0), IDM_ON, L"Turn blocking on");
    AppendMenuW(m, MF_STRING | (g_blocking ? MF_GRAYED : 0), IDM_QUIT,
                g_blocking ? L"Quit (turn blocking off first)" : L"Quit");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g_main);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                             pt.x, pt.y, 0, g_main, NULL);
    PostMessageW(g_main, WM_NULL, 0, 0);
    DestroyMenu(m);
    if (cmd == IDM_ON) SetBlocking(TRUE);
    else if (cmd == IDM_QUIT && !g_blocking) {
        Shutdown();
        DestroyWindow(g_btn);
        DestroyWindow(g_main);
        PostQuitMessage(0);
    }
}

static LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_msgTaskbarCreated && g_msgTaskbarCreated) { /* Explorer restarted */
        UpdateTray(TRUE);
        return 0;
    }
    switch (msg) {
    case WM_TRAY:
        switch (LOWORD(lp)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            if (!g_blocking) {
                SetForegroundWindow(g_main);
                SetBlocking(TRUE);
            }
            break;
        case WM_CONTEXTMENU:
            ShowTrayMenu();
            break;
        }
        return 0;
    case WM_DISPLAYCHANGE:
        PositionButton();
        return 0;
    case WM_SETTINGCHANGE:
        if (wp == SPI_SETWORKAREA) PositionButton();
        break;
    case WM_ENDSESSION:
        if (wp) Shutdown();
        return 0;
    case WM_CLOSE:
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void CALLBACK ForegroundChanged(HWINEVENTHOOK hk, DWORD ev, HWND w, LONG obj,
                                       LONG child, DWORD thread, DWORD time) {
    (void)hk; (void)ev; (void)obj; (void)child; (void)thread; (void)time;
    if (w && IsNotepadWindow(w)) g_lastNotepad = w;
}

/* ---------------------------------------------------------------- main */
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    g_inst = inst;

    HANDLE mutex = CreateMutexW(NULL, TRUE, L"Local\\KidKeyboardLock.SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(NULL,
                    L"Kid Keyboard Lock is already running.\n\n"
                    L"Look for the lock button in the bottom-right corner of the screen.",
                    APP_NAME, MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    /* Fallback if the manifest's DPI setting is ignored. */
    typedef BOOL(WINAPI * SetDpiCtx_t)(HANDLE);
    SetDpiCtx_t setDpi = (SetDpiCtx_t)(void *)GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (setDpi) setDpi((HANDLE)-4 /* PER_MONITOR_AWARE_V2 */);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"KidKeyboardLock.Main";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ButtonProc;
    wc.lpszClassName = L"KidKeyboardLock.Button";
    RegisterClassExW(&wc);

    g_main = CreateWindowExW(WS_EX_TOOLWINDOW, L"KidKeyboardLock.Main", APP_NAME,
                             WS_POPUP, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    g_btn = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                            L"KidKeyboardLock.Button", APP_NAME, WS_POPUP,
                            0, 0, BTN_BASE, BTN_BASE, NULL, NULL, inst, NULL);
    if (!g_main || !g_btn) return 1;

    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_hookThread = CreateThread(NULL, 0, HookThread, ready, 0, &g_hookThreadId);
    WaitForSingleObject(ready, 5000);
    CloseHandle(ready);

    UINT dpi = PrimaryDpi();
    int icoSize = MulDiv(16, dpi, 96);
    g_icoOn = MakeIcon(icoSize, TRUE);
    g_icoOff = MakeIcon(icoSize, FALSE);

    PositionButton();
    ShowWindow(g_btn, SW_SHOWNOACTIVATE);
    UpdateTray(TRUE);

    g_winEvent = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL,
                                 ForegroundChanged, 0, 0,
                                 WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    {
        HWND fg = GetForegroundWindow();
        if (IsNotepadWindow(fg)) g_lastNotepad = fg;
    }
    SetTimer(g_btn, TIMER_TOPMOST, 1500, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    Shutdown();
    if (mutex) CloseHandle(mutex);
    return 0;
}
