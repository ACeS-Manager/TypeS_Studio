#include "../include/types_log_window.h"
#include <richedit.h>
#include <vector>
#include <mutex>
#include <algorithm>
#include <cwchar>

struct PendingLogEntry {
    LogLevel level;
    std::wstring text;
};

static constexpr UINT WM_TYPES_FLUSH_LOGS = WM_APP + 0x331;
static constexpr UINT WM_TYPES_SHOW_LOG   = WM_APP + 0x332;
static constexpr int  IDC_BTN_CLEAR    = 1001;
static constexpr int  IDC_RICH_LOG     = 1002;
static constexpr int  TOP_BAR_HEIGHT   = 38;
static constexpr int  MAX_LOG_CHARS    = 48000;

static HMODULE    g_hRichEditMod  = nullptr;
static HWND       g_hwndLogWin    = nullptr;
static HWND       g_hwndRichEdit  = nullptr;
static HWND       g_hwndBtnClear  = nullptr;
static HFONT      g_hUiFont       = nullptr;
static HFONT      g_hLogFont      = nullptr;
static HBRUSH     g_hTopBarBrush  = nullptr;
static WNDPROC    g_origRichProc  = nullptr;
static bool       g_user_hid_log  = false;

static std::mutex g_log_queue_mutex;
static std::vector<PendingLogEntry> g_log_queue;

static LRESULT CALLBACK LogRichEditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_ESCAPE) {
            if (g_hwndLogWin) {
                g_user_hid_log = true;
                ShowWindow(g_hwndLogWin, SW_HIDE);
            }
            return 0;
        }
        if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
            DWORD selStart = 0, selEnd = 0;
            SendMessageW(hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);
            if (selStart == selEnd) {
                if (g_hwndLogWin) {
                    g_user_hid_log = true;
                    ShowWindow(g_hwndLogWin, SW_HIDE);
                }
                return 0;
            }
        }
        if (wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
            return 0;
        }
    }
    return CallWindowProcW(g_origRichProc, hwnd, msg, wParam, lParam);
}

static void append_colored_text_to_richedit(LogLevel lv, const std::wstring& line) {
    if (!g_hwndRichEdit || !IsWindow(g_hwndRichEdit)) return;

    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    LONG cur_len = (LONG)SendMessageW(g_hwndRichEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (cur_len > MAX_LOG_CHARS) {
        SendMessageW(g_hwndRichEdit, EM_SETSEL, 0, MAX_LOG_CHARS / 3);
        SendMessageW(g_hwndRichEdit, EM_REPLACESEL, FALSE, (LPARAM)L"");
        cur_len = (LONG)SendMessageW(g_hwndRichEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    }

    SendMessageW(g_hwndRichEdit, EM_SETSEL, cur_len, cur_len);

    CHARFORMAT2W cf = {};
    cf.cbSize  = sizeof(cf);
    cf.dwMask  = CFM_COLOR | CFM_FACE | CFM_SIZE;
    cf.yHeight = 240; // 12pt
    std::wcsncpy(cf.szFaceName, L"Microsoft YaHei UI", LF_FACESIZE - 1);

    switch (lv) {
        case LogLevel::OK:   cf.crTextColor = RGB(82, 232, 132);  break;
        case LogLevel::WARN: cf.crTextColor = RGB(255, 214, 70);  break;
        case LogLevel::ERR:  cf.crTextColor = RGB(255, 102, 102); break;
        default:             cf.crTextColor = RGB(222, 226, 234); break;
    }
    SendMessageW(g_hwndRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessageW(g_hwndRichEdit, EM_REPLACESEL, FALSE, (LPARAM)line.c_str());
    SendMessageW(g_hwndRichEdit, WM_VSCROLL, SB_BOTTOM, 0);
}

static LRESULT CALLBACK TypeSLogWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            if (!g_hUiFont) {
                g_hUiFont = CreateFontW(
                    -15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI"
                );
            }
            if (!g_hLogFont) {
                g_hLogFont = CreateFontW(
                    -17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI"
                );
            }
            if (!g_hTopBarBrush) {
                g_hTopBarBrush = CreateSolidBrush(RGB(32, 34, 38));
            }

            g_hwndBtnClear = CreateWindowExW(
                0, L"BUTTON", L"🧹 清空日志",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                8, 6, 106, 26, hwnd, (HMENU)(INT_PTR)IDC_BTN_CLEAR, g_hModule, nullptr
            );
            if (g_hwndBtnClear && g_hUiFont) {
                SendMessageW(g_hwndBtnClear, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
            }

            LPCWSTR richClass = MSFTEDIT_CLASS;
            g_hwndRichEdit = CreateWindowExW(
                0, richClass, L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_NOHIDESEL,
                0, TOP_BAR_HEIGHT, 780, 390, hwnd, (HMENU)(INT_PTR)IDC_RICH_LOG, g_hModule, nullptr
            );
            if (!g_hwndRichEdit) {
                g_hwndRichEdit = CreateWindowExW(
                    0, L"RichEdit20W", L"",
                    WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_NOHIDESEL,
                    0, TOP_BAR_HEIGHT, 780, 390, hwnd, (HMENU)(INT_PTR)IDC_RICH_LOG, g_hModule, nullptr
                );
            }
            if (g_hwndRichEdit) {
                SendMessageW(g_hwndRichEdit, EM_SETLANGOPTIONS, 0, 0);
                SendMessageW(g_hwndRichEdit, EM_SETBKGNDCOLOR, 0, (LPARAM)RGB(20, 21, 24));
                if (g_hLogFont) SendMessageW(g_hwndRichEdit, WM_SETFONT, (WPARAM)g_hLogFont, TRUE);

                RECT rcMargin = { 8, 6, 8, 6 };
                SendMessageW(g_hwndRichEdit, EM_SETRECTNP, 0, (LPARAM)&rcMargin);

                g_origRichProc = (WNDPROC)SetWindowLongPtrW(g_hwndRichEdit, GWLP_WNDPROC, (LONG_PTR)LogRichEditSubclassProc);

                append_colored_text_to_richedit(
                    LogLevel::OK,
                    L"======================================================================\r\n"
                    L"  TypeS_Studio v1.0.0 × AviUtl2 诊断与体检日志台\r\n"
                    L"  [操作] 拖选或 Ctrl+A 后按 Ctrl+C 复制 | Ctrl+滚轮缩放字号 | 点[X]/Esc/空选Ctrl+C 隐藏\r\n"
                    L"======================================================================\r\n"
                );
            }
            return 0;
        }
        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (g_hwndBtnClear) MoveWindow(g_hwndBtnClear, 8, 6, 106, 26, TRUE);
            if (g_hwndRichEdit) MoveWindow(g_hwndRichEdit, 0, TOP_BAR_HEIGHT, std::max(10, w), std::max(10, h - TOP_BAR_HEIGHT), TRUE);
            return 0;
        }
        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wParam;
            RECT rc;
            GetClientRect(hwnd, &rc);
            rc.bottom = TOP_BAR_HEIGHT;
            FillRect(hdc, &rc, g_hTopBarBrush ? g_hTopBarBrush : (HBRUSH)GetStockObject(BLACK_BRUSH));
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(160, 166, 176));
            HFONT oldF = g_hUiFont ? (HFONT)SelectObject(hdc, g_hUiFont) : nullptr;
            RECT rcTxt = { 124, 6, rc.right - 8, TOP_BAR_HEIGHT - 4 };
            DrawTextW(hdc, L"Ctrl+A/C 复制  |  Ctrl+滚轮缩放  |  未选中按 Ctrl+C / Esc 或点 [X] 隐藏回后台", -1, &rcTxt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if (oldF) SelectObject(hdc, oldF);
            return 1;
        }
        case WM_COMMAND: {
            if (LOWORD(wParam) == IDC_BTN_CLEAR && g_hwndRichEdit) {
                SetWindowTextW(g_hwndRichEdit, L"");
            }
            return 0;
        }
        case WM_TYPES_FLUSH_LOGS: {
            std::vector<PendingLogEntry> batch;
            {
                std::lock_guard<std::mutex> lk(g_log_queue_mutex);
                batch.swap(g_log_queue);
            }
            for (const auto& item : batch) {
                append_colored_text_to_richedit(item.level, item.text);
            }
            return 0;
        }
        case WM_TYPES_SHOW_LOG: {
            if (wParam == 1) {
                g_user_hid_log = false;
                ShowWindow(hwnd, SW_SHOWNORMAL);
                SetForegroundWindow(hwnd);
            } else if (wParam == 2) {
                if (IsWindowVisible(hwnd)) {
                    g_user_hid_log = true;
                    ShowWindow(hwnd, SW_HIDE);
                } else {
                    g_user_hid_log = false;
                    ShowWindow(hwnd, SW_SHOWNORMAL);
                    SetForegroundWindow(hwnd);
                }
            } else if (!g_user_hid_log && !IsWindowVisible(hwnd)) {
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            }
            return 0;
        }
        case WM_CLOSE: {
            g_user_hid_log = true;
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        }
        case WM_DESTROY: {
            g_hwndRichEdit = nullptr;
            g_hwndBtnClear = nullptr;
            g_hwndLogWin   = nullptr;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND ensure_log_window_created() {
    if (g_hwndLogWin && IsWindow(g_hwndLogWin)) return g_hwndLogWin;

    HWND hwndHost = (g_edit_handle && g_edit_handle->get_host_app_window) ? g_edit_handle->get_host_app_window() : nullptr;
    if (hwndHost && GetCurrentThreadId() != GetWindowThreadProcessId(hwndHost, nullptr)) {
        return g_hwndLogWin;
    }

    if (!g_hRichEditMod) {
        g_hRichEditMod = LoadLibraryW(L"Msftedit.dll");
        if (!g_hRichEditMod) g_hRichEditMod = LoadLibraryW(L"Riched20.dll");
    }

    static bool s_class_registered = false;
    if (!s_class_registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize        = sizeof(wc);
        wc.lpfnWndProc   = TypeSLogWndProc;
        wc.hInstance     = g_hModule;
        wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = L"TypeS_Studio_LogWindow_v100";
        RegisterClassExW(&wc);
        s_class_registered = true;
    }

    g_hwndLogWin = CreateWindowExW(
        WS_EX_TOOLWINDOW,
        L"TypeS_Studio_LogWindow_v100",
        L"TypeS_Studio v1.0.0 实时诊断日志台",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 820, 440,
        hwndHost, nullptr, g_hModule, nullptr
    );
    return g_hwndLogWin;
}

void post_log_to_window(LogLevel lv, const std::wstring& full_line, bool force_popup) {
    {
        std::lock_guard<std::mutex> lk(g_log_queue_mutex);
        if (g_log_queue.size() > 300) g_log_queue.erase(g_log_queue.begin(), g_log_queue.begin() + 100);
        g_log_queue.push_back({ lv, full_line });
    }

    HWND hWin = ensure_log_window_created();
    if (hWin && IsWindow(hWin)) {
        PostMessageW(hWin, WM_TYPES_FLUSH_LOGS, 0, 0);
        if (force_popup) {
            PostMessageW(hWin, WM_TYPES_SHOW_LOG, 1, 0);
        }
    }
}

void toggle_or_show_log_window(int mode) {
    HWND hWin = ensure_log_window_created();
    if (!hWin || !IsWindow(hWin)) return;
    SendMessageW(hWin, WM_TYPES_FLUSH_LOGS, 0, 0);
    SendMessageW(hWin, WM_TYPES_SHOW_LOG, mode, 0);
}

void free_log_window_resources() {
    if (g_hwndLogWin && IsWindow(g_hwndLogWin)) {
        DestroyWindow(g_hwndLogWin);
        g_hwndLogWin = nullptr;
    }
    if (g_hUiFont)      { DeleteObject(g_hUiFont);      g_hUiFont = nullptr; }
    if (g_hLogFont)     { DeleteObject(g_hLogFont);     g_hLogFont = nullptr; }
    if (g_hTopBarBrush) { DeleteObject(g_hTopBarBrush); g_hTopBarBrush = nullptr; }
}
