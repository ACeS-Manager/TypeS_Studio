#include "../include/types_common.h"
#include "../include/types_log_window.h"
#include <cstdio>
#include <cwchar>

HMODULE      g_hModule     = nullptr;
LOG_HANDLE*  g_logger      = nullptr;
EDIT_HANDLE* g_edit_handle = nullptr;

std::mutex   g_env_mutex;
std::wstring g_plugin_dir;
std::wstring g_current_aup2_path;
std::wstring g_last_valid_project_dir;
std::wstring g_cfg_sounds_dir;
std::wstring g_cfg_html_path;

std::wstring utf8_to_wide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), &w[0], len);
    return w;
}

std::string wide_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string s(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), &s[0], len, nullptr, nullptr);
    return s;
}

std::wstring get_parent_dir(const std::wstring& path) {
    size_t p = path.find_last_of(L"\\/");
    return (p == std::wstring::npos) ? L"" : path.substr(0, p);
}

std::wstring get_stem_name(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    std::wstring fname = (slash == std::wstring::npos) ? path : path.substr(slash + 1);
    size_t dot = fname.find_last_of(L'.');
    return (dot == std::wstring::npos) ? fname : fname.substr(0, dot);
}

bool file_exists_w(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool dir_exists_w(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring get_config_ini_path() {
    return g_plugin_dir.empty() ? L"TypeS_Studio.ini" : (g_plugin_dir + L"\\TypeS_Studio.ini");
}

void load_studio_config() {
    std::wstring ini = get_config_ini_path();
    WCHAR buf[1024] = {0};
    GetPrivateProfileStringW(L"Settings", L"sounds_dir", L"", buf, 1024, ini.c_str());
    if (buf[0]) g_cfg_sounds_dir = buf;
    buf[0] = 0;
    GetPrivateProfileStringW(L"Settings", L"html_editor", L"", buf, 1024, ini.c_str());
    if (buf[0]) g_cfg_html_path = buf;
}

void save_studio_config() {
    std::wstring ini = get_config_ini_path();
    if (!g_cfg_sounds_dir.empty()) {
        WritePrivateProfileStringW(L"Settings", L"sounds_dir", g_cfg_sounds_dir.c_str(), ini.c_str());
    }
    if (!g_cfg_html_path.empty()) {
        WritePrivateProfileStringW(L"Settings", L"html_editor", g_cfg_html_path.c_str(), ini.c_str());
    }
}

std::wstring resolve_sounds_dir(LPCWSTR ui_folder_val) {
    if (ui_folder_val && ui_folder_val[0] != L'\0' && dir_exists_w(ui_folder_val)) {
        std::lock_guard<std::mutex> lk(g_env_mutex);
        if (g_cfg_sounds_dir != ui_folder_val) {
            g_cfg_sounds_dir = ui_folder_val;
            save_studio_config();
        }
        return ui_folder_val;
    }
    {
        std::lock_guard<std::mutex> lk(g_env_mutex);
        if (!g_cfg_sounds_dir.empty() && dir_exists_w(g_cfg_sounds_dir)) return g_cfg_sounds_dir;
        if (!g_current_aup2_path.empty()) {
            std::wstring pdir = get_parent_dir(g_current_aup2_path);
            if (!pdir.empty() && dir_exists_w(pdir + L"\\sounds")) return pdir + L"\\sounds";
        }
        if (!g_plugin_dir.empty()) {
            if (dir_exists_w(g_plugin_dir + L"\\sounds")) return g_plugin_dir + L"\\sounds";
            std::wstring up = get_parent_dir(g_plugin_dir);
            if (!up.empty() && dir_exists_w(up + L"\\sounds")) return up + L"\\sounds";
        }
    }
    return L"sounds";
}

void types_log(LogLevel lv, const std::wstring& msg, bool force_popup) {
    if (g_logger) {
        if (lv == LogLevel::ERR && g_logger->error) g_logger->error(g_logger, msg.c_str());
        else if (lv == LogLevel::WARN && g_logger->warn) g_logger->warn(g_logger, msg.c_str());
        else if (g_logger->info) g_logger->info(g_logger, msg.c_str());
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    WCHAR tbuf[32];
    std::swprintf(tbuf, 32, L"[%02d:%02d:%02d] ", st.wHour, st.wMinute, st.wSecond);

    LPCWSTR prefix = L"[*] ";
    if (lv == LogLevel::OK)   prefix = L"[+] ";
    if (lv == LogLevel::WARN) prefix = L"[体检警告] ";
    if (lv == LogLevel::ERR)  prefix = L"[错误!] ";

    std::wstring full_line = std::wstring(prefix) + tbuf + msg + L"\r\n";
    post_log_to_window(lv, full_line, force_popup);
}
