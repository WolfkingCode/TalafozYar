// ============================================================
//  TalafozYar — تلفظ‌یار  (نسخه 3.2)
//  اپ واقعی و کم‌حجم ویندوز برای حرکه‌های فارسی
//  Win32 C++‎ — بدون هیچ وابستگی، فقط یک فایل exe
//
//  نسخه 3.2 — آیکن حرفه‌ای جدید (چندسایزه) + دو باگ:
//  ۱) تریگر لبه فقط نوار میانی دیوار است (دور محل باز شدن پنل)،
//     نه تمام ارتفاع لبه — گوشه‌ها دیگر پنل را باز نمی‌کنند.
//  ۲) بعد از بسته‌شدن خودکار، پنل تا وقتی ماوس از نوار تریگر
//     بیرون نرفته دوباره باز نمی‌شود — حلقه‌ی باز/بسته‌شدن
//     پشت سر هم تمام شد.
//  نسخه 3.1 — تغییر نام از «تلفظ‌یار» به «تلفظ‌یار» + مهاجرت
//  خودکار: نسخه‌ی قدیمی (تلفظ‌یار) هنگام نصب بسته و حذف می‌شود
//  و تنظیماتش (لبه، مانیتور، شفافیت) به نسخه‌ی جدید می‌رسد.
//  نسخه 3.1 — سه باگ درست شد: اجرای تکراری، بسته شدن پنل هنگام
//  تنظیمات، و طراحی دوباره‌ی تنظیمات (تم تیره‌ی شیشه‌ای).
// ============================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objbase.h>
#include <commctrl.h>
#include <tchar.h>

#define IDI_APP 101

// ---------- ثابت‌ها ----------
#define PANEL_W 300
#define PANEL_H 248
#define BTN_W 64
#define BTN_H 48
#define GAP 6
#define ID_TRAY (WM_APP + 1)
#define WM_SHOW_PANEL (WM_APP + 10)
#define WM_QUIT_APP (WM_APP + 11)
#define ID_TIMER 1
#define IDM_EDGE_RIGHT 300
#define IDM_EDGE_LEFT 301
#define IDM_AUTOSTART 302
#define IDM_SHOWPANEL 303
#define IDM_EXIT 304
#define IDM_INSTALL 305
#define IDM_UNINSTALL 306
#define IDM_SETTINGS 307

#define SET_W 360
#define SET_H 424
#define IDC_MON_COMBO 500
#define IDC_EDGE_RIGHT 501
#define IDC_EDGE_LEFT 502
#define IDC_ALPHA_TRACK 503
#define IDC_SET_CLOSE 504
#define IDC_SET_OK 505
#define IDC_AUTOSTART 506
#define IDC_ALPHA_VAL 507

struct Mark {
    const wchar_t* name;
    wchar_t ch;
    UINT vk;      // کلید میانبر (با Alt)
};

static const Mark MARKS[12] = {
    { L"فتحه",        0x064E, '1' },
    { L"کسره",        0x0650, '2' },
    { L"ضمه",         0x064F, '3' },
    { L"تشدید",       0x0651, '4' },
    { L"سکون",        0x0652, '5' },
    { L"تنوین فتحه",  0x064B, '6' },
    { L"تنوین کسره",  0x064D, '7' },
    { L"تنوین ضمه",   0x064C, '8' },
    { L"مد",          0x0653, '9' },
    { L"همزهٔ بالا",  0x0654, '0' },
    { L"همزهٔ پایین", 0x0655, VK_OEM_MINUS },
    { L"الف کوچک",    0x0670, VK_OEM_PLUS },
};
static const wchar_t ZWNJ = 0x200C; // نیم‌فاصله

enum { BTN_MARK0 = 100, BTN_ZWNJ = 200, BTN_BKSP = 201, BTN_CLOSE = 202,
       BTN_SETTINGS = 203 };

// ---------- وضعیت سراسری ----------
static HINSTANCE g_hInst;
static HWND g_hwnd = NULL;      // پنل
static HWND g_hTrayWnd = NULL;  // پنجره‌ی مخفی منوی سینی
static HWND g_hSettingsWnd = NULL;
static HFONT g_hFontBig, g_hFontSmall, g_hFontBtn, g_hFontTitle, g_hFontGear;
static HBRUSH g_hBrushPanel, g_hBrushBtn, g_hBrushBtnHover, g_hBrushBtnDown;
static HBRUSH g_hBrushAccent, g_hBrushAccentHover;
static int g_edge = 0;          // 0 = راست، 1 = چپ
static int g_alpha = 232;       // شفافیت پنل (۱۸۰ تا ۲۵۵)
static bool g_visible = false;  // پنل باز است؟
static bool g_animating = false;
static int g_x = 0;             // موقعیت فعلی پنل
static int g_targetX = 0;       // مقصد انیمیشن
static int g_edgeDwell = 0;     // ماوس چند تیک لبه مانده
static bool g_edgeArmed = true; // تریگر لبه آماده است؟ بعد از بسته‌شدن
                                // خودکار، تا وقتی ماوس از نوار تریگر
                                // بیرون نرفته دوباره باز نمی‌شود
                                // (رفع حلقه‌ی باز/بسته‌شدن نسخه ۳٫۲).
static int g_awayTicks = 0;     // ماوس چند تیک بیرون پنل مانده
static wchar_t g_iniPath[MAX_PATH] = {0};
static wchar_t g_exePath[MAX_PATH] = {0};
static wchar_t g_installDir[MAX_PATH] = {0};
static wchar_t g_installExe[MAX_PATH] = {0};
static bool g_installed = false;

// ---------- مانیتورها ----------
struct MonInfo {
    wchar_t name[64];
    RECT rc;
    bool primary;
};
static MonInfo g_mons[16];
static int g_monCount = 0;
static wchar_t g_monDevice[64] = {0}; // مانیتور انتخاب‌شده (خالی = اصلی)

static BOOL CALLBACK EnumMonProc(HMONITOR hMon, HDC, LPRECT, LPARAM) {
    if (g_monCount >= 16) return FALSE;
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        MonInfo& m = g_mons[g_monCount++];
        wcscpy(m.name, mi.szDevice);
        m.rc = mi.rcMonitor;
        m.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    }
    return TRUE;
}
static void RefreshMonitors() {
    g_monCount = 0;
    EnumDisplayMonitors(NULL, NULL, EnumMonProc, 0);
    if (g_monCount == 0) {
        g_mons[0].rc.left = 0; g_mons[0].rc.top = 0;
        g_mons[0].rc.right = GetSystemMetrics(SM_CXSCREEN);
        g_mons[0].rc.bottom = GetSystemMetrics(SM_CYSCREEN);
        wcscpy(g_mons[0].name, L"\\\\.\\DISPLAY1");
        g_mons[0].primary = true;
        g_monCount = 1;
    }
}
static const MonInfo* SelectedMonitor() {
    for (int i = 0; i < g_monCount; i++)
        if (g_monDevice[0] && wcscmp(g_mons[i].name, g_monDevice) == 0)
            return &g_mons[i];
    for (int i = 0; i < g_monCount; i++)
        if (g_mons[i].primary) return &g_mons[i];
    return &g_mons[0];
}

// ---------- ابزار ----------
static int PanelShownX() {
    const MonInfo* m = SelectedMonitor();
    return (g_edge == 0) ? (m->rc.right - PANEL_W) : m->rc.left;
}
static int PanelHiddenX() {
    const MonInfo* m = SelectedMonitor();
    return (g_edge == 0) ? m->rc.right : m->rc.left - PANEL_W;
}
static int PanelY() {
    const MonInfo* m = SelectedMonitor();
    return m->rc.top + (m->rc.bottom - m->rc.top - PANEL_H) / 2;
}

static void LoadSettings() {
    g_edge = GetPrivateProfileIntW(L"Settings", L"Edge", 0, g_iniPath);
    if (g_edge != 0 && g_edge != 1) g_edge = 0;
    g_alpha = GetPrivateProfileIntW(L"Settings", L"Alpha", 232, g_iniPath);
    if (g_alpha < 180) g_alpha = 180;
    if (g_alpha > 255) g_alpha = 255;
    GetPrivateProfileStringW(L"Settings", L"Monitor", L"", g_monDevice, 64, g_iniPath);
}
static void SaveSettings() {
    wchar_t buf[8];
    wsprintfW(buf, L"%d", g_edge);
    WritePrivateProfileStringW(L"Settings", L"Edge", buf, g_iniPath);
    wsprintfW(buf, L"%d", g_alpha);
    WritePrivateProfileStringW(L"Settings", L"Alpha", buf, g_iniPath);
    WritePrivateProfileStringW(L"Settings", L"Monitor", g_monDevice, g_iniPath);
}

static bool IsAutoStart() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return false;
    DWORD type = 0;
    LONG r = RegQueryValueExW(hKey, L"TalafozYar", NULL, &type, NULL, NULL);
    RegCloseKey(hKey);
    return r == ERROR_SUCCESS;
}
static void SetAutoStart(bool on, const wchar_t* exePath = NULL) {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS)
        return;
    if (on) {
        const wchar_t* target = exePath ? exePath : g_exePath;
        RegSetValueExW(hKey, L"TalafozYar", 0, REG_SZ,
            (const BYTE*)target,
            (DWORD)((wcslen(target) + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, L"TalafozYar");
    }
    RegCloseKey(hKey);
}

// ---------- نصب روی سیستم ----------
static void GetInstallPaths() {
    wchar_t localApp[MAX_PATH] = {0};
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, localApp) != S_OK) {
        wcscpy(g_installDir, L"C:\\TalafozYar");
    } else {
        wcscpy(g_installDir, localApp);
        wcscat(g_installDir, L"\\TalafozYar");
    }
    wcscpy(g_installExe, g_installDir);
    wcscat(g_installExe, L"\\TalafozYar.exe");
    g_installed = (_wcsicmp(g_exePath, g_installExe) == 0);
}

static bool CreateShortcut(const wchar_t* lnkPath, const wchar_t* target,
                           const wchar_t* desc) {
    CoInitialize(NULL);
    IShellLinkW* psl = NULL;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
            IID_IShellLinkW, (void**)&psl))) {
        psl->SetPath(target);
        psl->SetDescription(desc);
        wchar_t workDir[MAX_PATH];
        wcscpy(workDir, target);
        wchar_t* slash = wcsrchr(workDir, L'\\');
        if (slash) *slash = 0;
        psl->SetWorkingDirectory(workDir);
        IPersistFile* ppf = NULL;
        if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf))) {
            ok = SUCCEEDED(ppf->Save(lnkPath, TRUE));
            ppf->Release();
        }
        psl->Release();
    }
    CoUninitialize();
    return ok;
}

static void DesktopAndStartShortcuts(bool create) {
    wchar_t desktop[MAX_PATH], programs[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desktop) == S_OK) {
        wcscat(desktop, L"\\تلفظ‌یار.lnk");
        if (create) CreateShortcut(desktop, g_installExe, L"تلفظ‌یار — حرکه‌های فارسی");
        else DeleteFileW(desktop);
    }
    if (SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, 0, programs) == S_OK) {
        wcscat(programs, L"\\تلفظ‌یار.lnk");
        if (create) CreateShortcut(programs, g_installExe, L"تلفظ‌یار — حرکه‌های فارسی");
        else DeleteFileW(programs);
    }
}

// نصب: کپی به AppData، ساخت میانبر دسکتاپ و استارت، روشن کردن اجرای خودکار
static bool DoInstall() {
    CreateDirectoryW(g_installDir, NULL);
    if (!CopyFileW(g_exePath, g_installExe, FALSE)) return false;
    // تنظیمات فعلی را هم ببر
    {
        wchar_t ini2[MAX_PATH];
        wcscpy(ini2, g_installDir);
        wcscat(ini2, L"\\TalafozYar.ini");
        CopyFileW(g_iniPath, ini2, FALSE);
    }
    DesktopAndStartShortcuts(true);
    SetAutoStart(true, g_installExe);
    ShellExecuteW(NULL, L"open", g_installExe, NULL, NULL, SW_SHOWNORMAL);
    return true;
}

// حذف نصب: برداشتن میانبرها و اجرای خودکار، حذف پوشه بعد از خروج
static void DoUninstall() {
    DesktopAndStartShortcuts(false);
    SetAutoStart(false);
    wchar_t batPath[MAX_PATH];
    GetTempPathW(MAX_PATH, batPath);
    wcscat(batPath, L"TalafozYar-uninstall.bat");
    HANDLE hFile = CreateFileW(batPath, GENERIC_WRITE, 0, NULL,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        // فقط ASCII — مسیر از متغیر محیطی خوانده می‌شود تا نام کاربری
        // فارسی هم مشکلی نسازد.
        const char* bat =
            "@echo off\r\n"
            "timeout /t 2 /nobreak >nul\r\n"
            "rmdir /s /q \"%LOCALAPPDATA%\\TalafozYar\"\r\n"
            "del \"%~f0\"\r\n";
        DWORD written = 0;
        WriteFile(hFile, bat, (DWORD)strlen(bat), &written, NULL);
        CloseHandle(hFile);
        ShellExecuteW(NULL, L"open", batPath, NULL, NULL, SW_HIDE);
    }
    DestroyWindow(g_hwnd);
}

// ---------- تایپ کردن در برنامه‌ی فعال ----------
static void SendUnicodeChar(wchar_t ch) {
    INPUT in[2] = {};
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wScan = ch;
    in[0].ki.dwFlags = KEYEVENTF_UNICODE;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wScan = ch;
    in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}
static void SendBackspace() {
    INPUT in[2] = {};
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_BACK;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = VK_BACK;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

// ---------- نمایش / پنهان با انیمیشن ----------
static void StartShow() {
    g_targetX = PanelShownX();
    g_animating = true;
    g_awayTicks = 0;
    SetWindowPos(g_hwnd, HWND_TOPMOST, g_x, PanelY(), PANEL_W, PANEL_H,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_visible = true;
}
static void StartHide() {
    g_targetX = PanelHiddenX();
    g_animating = true;
}
static void TogglePanel() {
    if (g_visible && !g_animating) StartHide();
    else if (!g_visible) StartShow();
}
static void RepositionPanel() {
    if (g_visible) { g_x = PanelHiddenX(); StartShow(); }
}

// ---------- پنجره‌ی تنظیمات (نسخه 3.1 — طراحی دوباره) ----------
//  تم تیره‌ی شیشه‌ای هماهنگ با پنل. تغییرات بلافاصله ذخیره و
//  اعمال می‌شوند و پنل تا وقتی تنظیمات باز است، باز می‌ماند تا
//  نتیجه را همان‌جا ببینید.
static LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HFONT hFontLbl, hFontBold, hFontSmall, hFontTitle;
    static HBRUSH hBrushBg, hBrushCard, hBrushBlue, hBrushBlueHover;
    switch (msg) {
    case WM_CREATE: {
        hFontTitle = CreateFontW(-21, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hFontBold = CreateFontW(-16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hFontLbl = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hFontSmall = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hBrushBg = CreateSolidBrush(RGB(0x20, 0x24, 0x2E));
        hBrushCard = CreateSolidBrush(RGB(0x2A, 0x2F, 0x3C));
        hBrushBlue = CreateSolidBrush(RGB(0x4A, 0x90, 0xD9));
        hBrushBlueHover = CreateSolidBrush(RGB(0x5B, 0x9E, 0xE6));

        // عنوان + نسخه + بستن
        HWND hTitle = CreateWindowExW(0, L"STATIC", L"تنظیمات",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 16, 240, 28, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hTitle, WM_SETFONT, (WPARAM)hFontTitle, TRUE);
        HWND hVer = CreateWindowExW(0, L"STATIC", L"تلفظ‌یار — نسخه 3.2",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 46, 240, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hVer, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        HWND hX = CreateWindowExW(0, L"BUTTON", L"✕",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            SET_W - 48, 14, 30, 30, hwnd, (HMENU)IDC_SET_CLOSE, g_hInst, NULL);
        SendMessageW(hX, WM_SETFONT, (WPARAM)hFontLbl, TRUE);

        // مانیتور
        HWND hLbl1 = CreateWindowExW(0, L"STATIC", L"مانیتور",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 84, 320, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hLbl1, WM_SETFONT, (WPARAM)hFontBold, TRUE);
        HWND hCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            20, 106, 320, 150, hwnd, (HMENU)IDC_MON_COMBO, g_hInst, NULL);
        SendMessageW(hCombo, WM_SETFONT, (WPARAM)hFontLbl, TRUE);
        int sel = 0;
        for (int i = 0; i < g_monCount; i++) {
            wchar_t item[96];
            wsprintfW(item, L"مانیتور %d%s", i + 1,
                g_mons[i].primary ? L"  (اصلی)" : L"");
            int idx = (int)SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)item);
            SendMessageW(hCombo, CB_SETITEMDATA, idx, (LPARAM)i);
            if (g_monDevice[0] && wcscmp(g_mons[i].name, g_monDevice) == 0) sel = idx;
            else if (!g_monDevice[0] && g_mons[i].primary) sel = idx;
        }
        SendMessageW(hCombo, CB_SETCURSEL, sel, 0);

        // لبه‌ی پنل — انتخاب‌کننده‌ی دوتایی
        HWND hLbl2 = CreateWindowExW(0, L"STATIC", L"لبه‌ی پنل",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 148, 320, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hLbl2, WM_SETFONT, (WPARAM)hFontBold, TRUE);
        CreateWindowExW(0, L"BUTTON", L"راست",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            20, 170, 156, 36, hwnd, (HMENU)IDC_EDGE_RIGHT, g_hInst, NULL);
        CreateWindowExW(0, L"BUTTON", L"چپ",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            184, 170, 156, 36, hwnd, (HMENU)IDC_EDGE_LEFT, g_hInst, NULL);

        // شفافیت + درصد زنده
        HWND hLbl3 = CreateWindowExW(0, L"STATIC", L"شفافیت پنل",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 222, 240, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hLbl3, WM_SETFONT, (WPARAM)hFontBold, TRUE);
        wchar_t alphaTxt[16];
        wsprintfW(alphaTxt, L"%d%%", g_alpha * 100 / 255);
        HWND hAlphaVal = CreateWindowExW(0, L"STATIC", alphaTxt,
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            280, 222, 60, 20, hwnd, (HMENU)IDC_ALPHA_VAL, g_hInst, NULL);
        SendMessageW(hAlphaVal, WM_SETFONT, (WPARAM)hFontLbl, TRUE);
        HWND hTrack = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS,
            20, 244, 320, 30, hwnd, (HMENU)IDC_ALPHA_TRACK, g_hInst, NULL);
        SendMessageW(hTrack, TBM_SETRANGE, TRUE, MAKELPARAM(180, 255));
        SendMessageW(hTrack, TBM_SETPOS, TRUE, g_alpha);
        SendMessageW(hTrack, TBM_SETTICFREQ, 15, 0);

        // اجرای خودکار
        HWND hLbl4 = CreateWindowExW(0, L"STATIC", L"راه‌اندازی",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 288, 320, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hLbl4, WM_SETFONT, (WPARAM)hFontBold, TRUE);
        HWND hAuto = CreateWindowExW(0, L"BUTTON",
            L"با روشن شدن ویندوز اجرا شود",
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_RIGHT,
            20, 310, 320, 24, hwnd, (HMENU)IDC_AUTOSTART, g_hInst, NULL);
        SendMessageW(hAuto, WM_SETFONT, (WPARAM)hFontLbl, TRUE);
        SendMessageW(hAuto, BM_SETCHECK,
            IsAutoStart() ? BST_CHECKED : BST_UNCHECKED, 0);

        // راهنما + بستن
        HWND hHint = CreateWindowExW(0, L"STATIC",
            L"پنل هنگام تنظیم باز می‌ماند تا تغییرات را همان‌جا ببینید.",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            20, 346, 320, 20, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hHint, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        HWND hOk = CreateWindowExW(0, L"BUTTON", L"بستن",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            SET_W - 120, SET_H - 48, 100, 34, hwnd, (HMENU)IDC_SET_OK, g_hInst, NULL);
        return 0;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH hOld = (HBRUSH)SelectObject(hdc, hBrushBg);
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0x3A, 0x41, 0x52));
        HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 24, 24);
        SelectObject(hdc, hOldPen);
        SelectObject(hdc, hOld);
        DeleteObject(hPen);
        // نقطه‌ی آبی کنار عنوان
        HBRUSH hDot = CreateSolidBrush(RGB(0x4A, 0x90, 0xD9));
        HBRUSH hOldDot = (HBRUSH)SelectObject(hdc, hDot);
        HPEN hNoPen = (HPEN)GetStockObject(NULL_PEN);
        HPEN hOldPen2 = (HPEN)SelectObject(hdc, hNoPen);
        Ellipse(hdc, SET_W - 58, 26, SET_W - 48, 36);
        SelectObject(hdc, hOldPen2);
        SelectObject(hdc, hOldDot);
        DeleteObject(hDot);
        return 1;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND hCtl = (HWND)lParam;
        SetBkMode(hdc, TRANSPARENT);
        if (hCtl == GetDlgItem(hwnd, IDC_MON_COMBO)) {
            // نمایش کمبو: متن سفید روی کارت تیره
            SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
            return (LRESULT)hBrushCard;
        }
        HFONT hCtlFont = (HFONT)SendMessageW(hCtl, WM_GETFONT, 0, 0);
        if (hCtlFont == hFontBold || hCtlFont == hFontTitle) {
            // برچسب بخش‌ها و عنوان: سفید
            SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
        } else {
            // نسخه و راهنما: خاکستری روشن
            SetTextColor(hdc, RGB(0x9A, 0xA3, 0xB2));
        }
        return (LRESULT)hBrushBg;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
        SetBkColor(hdc, RGB(0x2A, 0x2F, 0x3C));
        return (LRESULT)hBrushCard;
    }
    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
        SetBkMode(hdc, TRANSPARENT);
        return (LRESULT)hBrushBg;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        int id = (int)dis->CtlID;
        HDC hdc = dis->hDC;
        RECT rc = dis->rcItem;
        if (id == IDC_EDGE_RIGHT || id == IDC_EDGE_LEFT) {
            bool selected = (id == IDC_EDGE_RIGHT) ? (g_edge == 0) : (g_edge == 1);
            bool hover = (dis->itemState & ODS_HOTLIGHT) != 0;
            HPEN hPen = CreatePen(PS_SOLID, 1,
                selected ? RGB(0x4A, 0x90, 0xD9) : RGB(0x3A, 0x41, 0x52));
            HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
            HBRUSH hBrush = selected ? (hover ? hBrushBlueHover : hBrushBlue)
                                     : hBrushCard;
            HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);
            RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 18, 18);
            SelectObject(hdc, hOldBrush);
            SelectObject(hdc, hOldPen);
            DeleteObject(hPen);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, selected ? RGB(0xFF, 0xFF, 0xFF)
                                       : RGB(0xC8, 0xCD, 0xD8));
            HFONT hOldFont = (HFONT)SelectObject(hdc, hFontLbl);
            wchar_t txt[8];
            GetWindowTextW(dis->hwndItem, txt, 8);
            DrawTextW(hdc, txt, -1, &rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            SelectObject(hdc, hOldFont);
            return TRUE;
        }
        if (id == IDC_SET_OK) {
            bool hover = (dis->itemState & ODS_HOTLIGHT) != 0;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            HBRUSH hBrush = pressed ? hBrushBlue
                           : hover ? hBrushBlueHover : hBrushBlue;
            HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);
            HPEN hPen = (HPEN)GetStockObject(NULL_PEN);
            HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
            RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 17, 17);
            SelectObject(hdc, hOldBrush);
            SelectObject(hdc, hOldPen);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
            HFONT hOldFont = (HFONT)SelectObject(hdc, hFontBold);
            DrawTextW(hdc, L"بستن", -1, &rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            SelectObject(hdc, hOldFont);
            return TRUE;
        }
        return FALSE;
    }
    case WM_HSCROLL: {
        HWND hTrack = GetDlgItem(hwnd, IDC_ALPHA_TRACK);
        if ((HWND)lParam == hTrack) {
            g_alpha = (int)SendMessageW(hTrack, TBM_GETPOS, 0, 0);
            SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)g_alpha, LWA_ALPHA);
            SaveSettings();
            wchar_t txt[16];
            wsprintfW(txt, L"%d%%", g_alpha * 100 / 255);
            SetWindowTextW(GetDlgItem(hwnd, IDC_ALPHA_VAL), txt);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        if (id == IDC_MON_COMBO && code == CBN_SELCHANGE) {
            HWND hCombo = GetDlgItem(hwnd, IDC_MON_COMBO);
            int sel = (int)SendMessageW(hCombo, CB_GETCURSEL, 0, 0);
            int monIdx = (int)SendMessageW(hCombo, CB_GETITEMDATA, sel, 0);
            if (monIdx >= 0 && monIdx < g_monCount) {
                wcscpy(g_monDevice, g_mons[monIdx].name);
                SaveSettings();
                RepositionPanel();
            }
        } else if (id == IDC_EDGE_RIGHT) {
            g_edge = 0; SaveSettings(); RepositionPanel();
            InvalidateRect(hwnd, NULL, TRUE);
        } else if (id == IDC_EDGE_LEFT) {
            g_edge = 1; SaveSettings(); RepositionPanel();
            InvalidateRect(hwnd, NULL, TRUE);
        } else if (id == IDC_AUTOSTART) {
            bool on = SendMessageW(GetDlgItem(hwnd, IDC_AUTOSTART),
                BM_GETCHECK, 0, 0) == BST_CHECKED;
            SetAutoStart(on);
        } else if (id == IDC_SET_CLOSE || id == IDC_SET_OK) {
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_DESTROY: {
        DeleteObject(hFontLbl);
        DeleteObject(hFontBold);
        DeleteObject(hFontSmall);
        DeleteObject(hFontTitle);
        DeleteObject(hBrushBg);
        DeleteObject(hBrushCard);
        DeleteObject(hBrushBlue);
        DeleteObject(hBrushBlueHover);
        g_hSettingsWnd = NULL;
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void OpenSettings() {
    if (g_hSettingsWnd) { SetForegroundWindow(g_hSettingsWnd); return; }
    const MonInfo* m = SelectedMonitor();
    int x = m->rc.left + (m->rc.right - m->rc.left - SET_W) / 2;
    int y = m->rc.top + (m->rc.bottom - m->rc.top - SET_H) / 2;
    g_hSettingsWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"TalafozYarSettings", L"تنظیمات تلفظ‌یار",
        WS_POPUP, x, y, SET_W, SET_H, NULL, NULL, g_hInst, NULL);
    HRGN hRgn = CreateRoundRectRgn(0, 0, SET_W, SET_H, 24, 24);
    SetWindowRgn(g_hSettingsWnd, hRgn, TRUE);
    ShowWindow(g_hSettingsWnd, SW_SHOW);
    // پنل باز بماند تا تغییرات همان‌جا دیده شوند
    if (!g_visible) StartShow();
}

// ---------- رسم دکمه ----------
static void DrawButton(LPDRAWITEMSTRUCT dis, const wchar_t* line1,
                       const wchar_t* line2, HFONT hFont1, HFONT hFont2,
                       bool accent = false) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    bool hover = (dis->itemState & ODS_HOTLIGHT) != 0;

    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0x4A, 0x55, 0x68));
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
    HBRUSH hBrush = accent ? (pressed ? g_hBrushAccentHover
                              : hover ? g_hBrushAccentHover : g_hBrushAccent)
                   : pressed ? g_hBrushBtnDown
                   : hover ? g_hBrushBtnHover : g_hBrushBtn;
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 22, 22);
    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hPen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
    RECT rc1 = rc, rc2 = rc;
    if (line2) {
        rc1.bottom = rc.top + (rc.bottom - rc.top) * 58 / 100;
        rc2.top = rc.top + (rc.bottom - rc.top) * 52 / 100;
        SelectObject(hdc, hFont1);
        DrawTextW(hdc, line1, -1, &rc1, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(hdc, hFont2);
        SetTextColor(hdc, RGB(0xAA, 0xAA, 0xAA));
        DrawTextW(hdc, line2, -1, &rc2, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    } else {
        SelectObject(hdc, hFont1);
        DrawTextW(hdc, line1, -1, &rc1, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }
}

// ---------- پنجره‌ی پنل ----------
static LRESULT CALLBACK PanelProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        // فونت‌ها
        g_hFontBig = CreateFontW(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_hFontSmall = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_hFontBtn = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_hFontTitle = CreateFontW(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_hFontGear = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI Symbol");
        g_hBrushPanel = CreateSolidBrush(RGB(0x26, 0x2B, 0x36));
        g_hBrushBtn = CreateSolidBrush(RGB(0x33, 0x3A, 0x48));
        g_hBrushBtnHover = CreateSolidBrush(RGB(0x41, 0x4B, 0x5E));
        g_hBrushBtnDown = CreateSolidBrush(RGB(0x4A, 0x90, 0xD9));
        g_hBrushAccent = CreateSolidBrush(RGB(0x2F, 0x4A, 0x68));
        g_hBrushAccentHover = CreateSolidBrush(RGB(0x3A, 0x5A, 0x80));

        // عنوان + تنظیمات + بستن
        HWND hTitle = CreateWindowExW(0, L"STATIC", L"تلفظ‌یار",
            WS_CHILD | WS_VISIBLE | SS_RIGHT,
            12, 8, 188, 26, hwnd, NULL, g_hInst, NULL);
        SendMessageW(hTitle, WM_SETFONT, (WPARAM)g_hFontTitle, TRUE);
        CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            212, 8, 28, 28, hwnd, (HMENU)BTN_SETTINGS, g_hInst, NULL);
        CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            246, 8, 28, 28, hwnd, (HMENU)BTN_CLOSE, g_hInst, NULL);

        // دکمه‌های حرکه‌ها: ۴ ستون، ۳ ردیف
        int x0 = 13, y0 = 40;
        for (int i = 0; i < 12; i++) {
            int col = i % 4, row = i / 4;
            int x = x0 + col * (BTN_W + GAP);
            int y = y0 + row * (BTN_H + GAP);
            CreateWindowExW(0, L"BUTTON", L"",
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                x, y, BTN_W, BTN_H, hwnd, (HMENU)(INT_PTR)(BTN_MARK0 + i), g_hInst, NULL);
        }
        // ردیف پایین
        int y4 = y0 + 3 * (BTN_H + GAP);
        CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            13, y4, 130, 36, hwnd, (HMENU)(INT_PTR)BTN_ZWNJ, g_hInst, NULL);
        CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            149, y4, 66, 36, hwnd, (HMENU)(INT_PTR)BTN_BKSP, g_hInst, NULL);
        CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            221, y4, 66, 36, hwnd, (HMENU)(INT_PTR)BTN_CLOSE, g_hInst, NULL);

        // میانبرهای سراسری
        for (int i = 0; i < 12; i++)
            RegisterHotKey(hwnd, 1000 + i, MOD_ALT, MARKS[i].vk);
        RegisterHotKey(hwnd, 1100, MOD_ALT, 'N');           // نیم‌فاصله
        RegisterHotKey(hwnd, 1101, MOD_CONTROL | MOD_ALT, 'A'); // نمایش/پنهان

        SetTimer(hwnd, ID_TIMER, 30, NULL);
        return 0;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH hOld = (HBRUSH)SelectObject(hdc, g_hBrushPanel);
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0x4A, 0x55, 0x68));
        HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 32, 32);
        SelectObject(hdc, hOldPen);
        SelectObject(hdc, hOld);
        DeleteObject(hPen);
        // نقطه‌ی آبی کوچک کنار عنوان
        HBRUSH hDot = CreateSolidBrush(RGB(0x4A, 0x90, 0xD9));
        HBRUSH hOldDot = (HBRUSH)SelectObject(hdc, hDot);
        HPEN hNoPen = (HPEN)GetStockObject(NULL_PEN);
        HPEN hOldPen2 = (HPEN)SelectObject(hdc, hNoPen);
        Ellipse(hdc, 284, 18, 294, 28);
        SelectObject(hdc, hOldPen2);
        SelectObject(hdc, hOldDot);
        DeleteObject(hDot);
        return 1;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
        SetBkMode(hdc, TRANSPARENT);
        return (LRESULT)g_hBrushPanel;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        int id = (int)dis->CtlID;
        if (id >= BTN_MARK0 && id < BTN_MARK0 + 12) {
            const Mark& m = MARKS[id - BTN_MARK0];
            wchar_t sample[3] = { L'ب', m.ch, 0 };
            DrawButton(dis, sample, m.name, g_hFontBig, g_hFontSmall);
        } else if (id == BTN_ZWNJ) {
            DrawButton(dis, L"نیم‌فاصله", NULL, g_hFontBtn, NULL, true);
        } else if (id == BTN_BKSP) {
            DrawButton(dis, L"⌫", NULL, g_hFontBtn, NULL);
        } else if (id == BTN_CLOSE) {
            DrawButton(dis, L"✕", NULL, g_hFontBtn, NULL);
        } else if (id == BTN_SETTINGS) {
            DrawButton(dis, L"⚙", NULL, g_hFontGear, NULL);
        }
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= BTN_MARK0 && id < BTN_MARK0 + 12) {
            SendUnicodeChar(MARKS[id - BTN_MARK0].ch);
            g_awayTicks = 0; // بعد از زدن، پنل باز بماند
        } else if (id == BTN_ZWNJ) {
            SendUnicodeChar(ZWNJ);
            g_awayTicks = 0;
        } else if (id == BTN_BKSP) {
            SendBackspace();
            g_awayTicks = 0;
        } else if (id == BTN_CLOSE) {
            StartHide();
        } else if (id == BTN_SETTINGS) {
            OpenSettings();
        }
        return 0;
    }
    case WM_HOTKEY: {
        int id = (int)wParam;
        if (id >= 1000 && id < 1012) {
            SendUnicodeChar(MARKS[id - 1000].ch);
        } else if (id == 1100) {
            SendUnicodeChar(ZWNJ);
        } else if (id == 1101) {
            TogglePanel();
        }
        return 0;
    }
    case WM_DISPLAYCHANGE: {
        RefreshMonitors();
        if (g_visible) { g_x = PanelHiddenX(); StartShow(); }
        return 0;
    }
    case WM_TIMER: {
        POINT pt;
        GetCursorPos(&pt);
        if (g_animating) {
            int dx = g_targetX - g_x;
            int step = dx / 4;
            if (step == 0) step = (dx > 0) ? 1 : -1;
            if (abs(dx) <= 8) {
                g_x = g_targetX;
                g_animating = false;
                if (g_x == PanelHiddenX()) {
                    ShowWindow(hwnd, SW_HIDE);
                    g_visible = false;
                    // پنل بسته شد: تریگر لبه غیرفعال می‌ماند تا وقتی
                    // ماوس از نوار تریگر بیرون برود (رفع حلقه‌ی
                    // باز/بسته‌شدن نسخه ۳٫۲).
                    g_edgeArmed = false;
                }
            } else {
                g_x += step;
            }
            SetWindowPos(hwnd, HWND_TOPMOST, g_x, PanelY(), 0, 0,
                SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else if (!g_visible) {
            // ماوس به لبه‌ی مانیتور انتخاب‌شده رسید؟
            // فقط نوار میانی لبه تریگر می‌کند — یعنی محدوده‌ی عمودی
            // دور محل باز شدن پنل (۱۰۰ پیکسل بالا و پایین پنل)، نه
            // تمام ارتفاع لبه؛ گوشه‌های دیوار پنل را باز نمی‌کنند
            // (رفع باگ نسخه ۳٫۲).
            const MonInfo* m = SelectedMonitor();
            int py = PanelY();
            bool inZoneY = (pt.y >= py - 100 && pt.y < py + PANEL_H + 100);
            bool atEdge = inZoneY && ((g_edge == 0)
                ? (pt.x >= m->rc.right - 2)
                : (pt.x <= m->rc.left + 1));
            if (!atEdge) {
                g_edgeArmed = true;
                g_edgeDwell = 0;
            } else if (g_edgeArmed) {
                if (++g_edgeDwell >= 8) { // ~۲۴۰ میلی‌ثانیه مکث
                    g_edgeDwell = 0;
                    StartShow();
                }
            } else {
                // ماوس هنوز توی نوار تریگر است ولی پنل تازه بسته
                // شده — صبر می‌کنیم تا اول از نوار بیرون برود.
                g_edgeDwell = 0;
            }
        } else {
            // پنل باز است؛ ماوس بیرون رفت؟
            // تا وقتی تنظیمات باز است پنل بسته نمی‌شود تا تغییرات
            // همان‌جا دیده شوند (رفع باگ نسخه ۲).
            RECT rc;
            GetWindowRect(hwnd, &rc);
            InflateRect(&rc, 30, 30);
            if (PtInRect(&rc, pt)) g_awayTicks = 0;
            else if (g_hSettingsWnd) g_awayTicks = 0;
            else if (++g_awayTicks >= 40) { // ~۱٫۲ ثانیه
                g_awayTicks = 0;
                StartHide();
            }
        }
        return 0;
    }
    case WM_SHOW_PANEL: {
        // اجرای دوباره‌ی اپ: همان پنلِ باز را نشان بده
        if (!g_visible) StartShow();
        return 0;
    }
    case WM_QUIT_APP: {
        // نصب نسخه‌ی جدید: نسخه‌ی قدیمی اول بسته می‌شود
        DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY: {
        for (int i = 0; i < 12; i++) UnregisterHotKey(hwnd, 1000 + i);
        UnregisterHotKey(hwnd, 1100);
        UnregisterHotKey(hwnd, 1101);
        KillTimer(hwnd, ID_TIMER);
        DeleteObject(g_hFontBig);
        DeleteObject(g_hFontSmall);
        DeleteObject(g_hFontBtn);
        DeleteObject(g_hFontTitle);
        DeleteObject(g_hFontGear);
        DeleteObject(g_hBrushPanel);
        DeleteObject(g_hBrushBtn);
        DeleteObject(g_hBrushBtnHover);
        DeleteObject(g_hBrushBtnDown);
        DeleteObject(g_hBrushAccent);
        DeleteObject(g_hBrushAccentHover);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------- منوی سینی سیستم ----------
static void ShowTrayMenu() {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING | (g_edge == 0 ? MF_CHECKED : 0),
        IDM_EDGE_RIGHT, L"لبه‌ی راست صفحه");
    AppendMenuW(hMenu, MF_STRING | (g_edge == 1 ? MF_CHECKED : 0),
        IDM_EDGE_LEFT, L"لبه‌ی چپ صفحه");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING | (IsAutoStart() ? MF_CHECKED : 0),
        IDM_AUTOSTART, L"اجرای خودکار با ویندوز");
    AppendMenuW(hMenu, MF_STRING, IDM_SHOWPANEL,
        g_visible ? L"پنهان کردن پنل" : L"نمایش پنل");
    AppendMenuW(hMenu, MF_STRING, IDM_SETTINGS, L"تنظیمات...");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    if (g_installed)
        AppendMenuW(hMenu, MF_STRING, IDM_UNINSTALL, L"حذف نصب از سیستم");
    else
        AppendMenuW(hMenu, MF_STRING, IDM_INSTALL, L"نصب روی سیستم");
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"خروج");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g_hTrayWnd);
    int cmd = TrackPopupMenu(hMenu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
        pt.x, pt.y, 0, g_hTrayWnd, NULL);
    DestroyMenu(hMenu);

    switch (cmd) {
    case IDM_EDGE_RIGHT:
        g_edge = 0; SaveSettings();
        if (g_visible) { g_x = PanelHiddenX(); StartShow(); }
        break;
    case IDM_EDGE_LEFT:
        g_edge = 1; SaveSettings();
        if (g_visible) { g_x = PanelHiddenX(); StartShow(); }
        break;
    case IDM_AUTOSTART:
        SetAutoStart(!IsAutoStart());
        break;
    case IDM_SHOWPANEL:
        TogglePanel();
        break;
    case IDM_SETTINGS:
        OpenSettings();
        break;
    case IDM_INSTALL:
        if (DoInstall()) DestroyWindow(g_hwnd);
        break;
    case IDM_UNINSTALL:
        DoUninstall();
        break;
    case IDM_EXIT:
        DestroyWindow(g_hwnd);
        break;
    }
}

static LRESULT CALLBACK TrayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == ID_TRAY) {
        if (lParam == WM_RBUTTONUP) ShowTrayMenu();
        else if (lParam == WM_LBUTTONDBLCLK) TogglePanel();
        return 0;
    }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------- مهاجرت از نسخه‌ی قدیمی (اعراب‌یار) ----------
// تنظیمات نسخه‌ی قدیمی را به نسخه‌ی جدید می‌برد (فقط اگر نسخه‌ی
// جدید هنوز تنظیمی ندارد).
static void MigrateOldSettings() {
    wchar_t oldIni[MAX_PATH] = {0};
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, oldIni) == S_OK) {
        wcscat(oldIni, L"\\ArabYar\\ArabYar.ini");
        DWORD oldAttrs = GetFileAttributesW(oldIni);
        DWORD newAttrs = GetFileAttributesW(g_iniPath);
        if (oldAttrs != INVALID_FILE_ATTRIBUTES && newAttrs == INVALID_FILE_ATTRIBUTES)
            CopyFileW(oldIni, g_iniPath, TRUE);
    }
}

// میانبرها، اجرای خودکار و پوشه‌ی نصب نسخه‌ی قدیمی را حذف می‌کند.
static void RemoveOldVersion() {
    wchar_t localApp[MAX_PATH] = {0};
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, localApp) != S_OK) return;
    wchar_t oldDir[MAX_PATH];
    wcscpy(oldDir, localApp);
    wcscat(oldDir, L"\\ArabYar");
    wchar_t desktop[MAX_PATH], programs[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desktop) == S_OK) {
        wcscat(desktop, L"\\اعراب‌یار.lnk");
        DeleteFileW(desktop);
    }
    if (SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, 0, programs) == S_OK) {
        wcscat(programs, L"\\اعراب‌یار.lnk");
        DeleteFileW(programs);
    }
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        RegDeleteValueW(hKey, L"ArabYar");
        RegCloseKey(hKey);
    }
    wchar_t oldExe[MAX_PATH], oldIni[MAX_PATH];
    wcscpy(oldExe, oldDir); wcscat(oldExe, L"\\ArabYar.exe");
    wcscpy(oldIni, oldDir); wcscat(oldIni, L"\\ArabYar.ini");
    DeleteFileW(oldExe);
    DeleteFileW(oldIni);
    RemoveDirectoryW(oldDir);
}

// ---------- ورود ----------
// نسخه‌ی در حال اجرا را (اگر باز است) ببند تا فایلش جایگزین شود؛
// هم نسخه‌ی جدید و هم نسخه‌ی قدیمی (اعراب‌یار) بسته می‌شوند.
static bool CloseRunningInstance() {
    const wchar_t* classes[] = { L"TalafozYarPanel", L"ArabYarPanel" };
    for (int c = 0; c < 2; c++) {
        HWND h = FindWindowW(classes[c], NULL);
        if (!h) continue;
        PostMessageW(h, WM_QUIT_APP, 0, 0);
        for (int i = 0; i < 100; i++) {
            Sleep(20);
            if (!FindWindowW(classes[c], NULL)) break;
        }
    }
    return true;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    g_hInst = hInstance;
    GetModuleFileNameW(NULL, g_exePath, MAX_PATH);
    {
        wchar_t* slash = wcsrchr(g_exePath, L'\\');
        size_t dirLen = slash ? (size_t)(slash - g_exePath) : 0;
        wcsncpy(g_iniPath, g_exePath, dirLen);
        g_iniPath[dirLen] = 0;
        wcscat(g_iniPath, L"\\TalafozYar.ini");
    }
    MigrateOldSettings();
    LoadSettings();
    RefreshMonitors();

    // اگر هنوز نصب نشده، اول نصب کن و نسخه‌ی نصب‌شده را اجرا کن.
    // اگر نسخه‌ی قبلی باز است، اول آن را می‌بندیم تا فایلِ در حال
    // اجرا جلوی جایگزینی را نگیرد.
    GetInstallPaths();
    if (!g_installed) {
        CloseRunningInstance();
        RemoveOldVersion();
        if (DoInstall()) return 0;
        // اگر نصب نشد، همین نسخه‌ی قابل‌حمل اجرا می‌شود
    }

    // فقط یک نسخه: اگر نسخه‌ای باز است، همان پنل را نشان بده و برو.
    HANDLE hMutex = CreateMutexW(NULL, FALSE, L"TalafozYar_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hExisting = FindWindowW(L"TalafozYarPanel", NULL);
        if (hExisting) PostMessageW(hExisting, WM_SHOW_PANEL, 0, 0);
        return 0;
    }
    // نسخه‌ی قدیمی (اعراب‌یار) باز است؟ اول آن را ببند تا دو نسخه
    // هم‌زمان اجرا نشوند.
    {
        HWND hOld = FindWindowW(L"ArabYarPanel", NULL);
        if (hOld) {
            PostMessageW(hOld, WM_QUIT_APP, 0, 0);
            for (int i = 0; i < 100; i++) {
                Sleep(20);
                if (!FindWindowW(L"ArabYarPanel", NULL)) break;
            }
        }
    }

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    // کلاس پنل
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = PanelProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"TalafozYarPanel";
    RegisterClassExW(&wc);

    // کلاس پنجره‌ی تنظیمات
    WNDCLASSEXW wcS = { sizeof(WNDCLASSEXW) };
    wcS.lpfnWndProc = SettingsProc;
    wcS.hInstance = hInstance;
    wcS.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcS.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wcS.lpszClassName = L"TalafozYarSettings";
    RegisterClassExW(&wcS);

    // کلاس پنجره‌ی مخفی سینی
    WNDCLASSEXW wc2 = { sizeof(WNDCLASSEXW) };
    wc2.lpfnWndProc = TrayProc;
    wc2.hInstance = hInstance;
    wc2.lpszClassName = L"TalafozYarTray";
    RegisterClassExW(&wc2);
    g_hTrayWnd = CreateWindowExW(0, L"TalafozYarTray", L"", 0,
        0, 0, 0, 0, NULL, NULL, hInstance, NULL);

    // آیکن سینی
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hTrayWnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = ID_TRAY;
    nid.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP));
    wcscpy(nid.szTip, L"تلفظ‌یار — حرکه‌های فارسی");
    Shell_NotifyIconW(NIM_ADD, &nid);

    // ساخت پنل (مخفی، بیرون صفحه)
    g_x = PanelHiddenX();
    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        L"TalafozYarPanel", L"تلفظ‌یار",
        WS_POPUP, g_x, PanelY(), PANEL_W, PANEL_H,
        NULL, NULL, hInstance, NULL);
    SetLayeredWindowAttributes(g_hwnd, 0, (BYTE)g_alpha, LWA_ALPHA);
    HRGN hRgn = CreateRoundRectRgn(0, 0, PANEL_W, PANEL_H, 32, 32);
    SetWindowRgn(g_hwnd, hRgn, TRUE);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Shell_NotifyIconW(NIM_DELETE, &nid);
    return (int)msg.wParam;
}
