#pragma once
#include "exedit2_sdk.h"
#include <string>
#include <mutex>

enum class LogLevel { INFO, OK, WARN, ERR };

extern HMODULE      g_hModule;
extern LOG_HANDLE*  g_logger;
extern EDIT_HANDLE* g_edit_handle;

extern std::mutex   g_env_mutex;
extern std::wstring g_plugin_dir;
extern std::wstring g_current_aup2_path;
extern std::wstring g_last_valid_project_dir;
extern std::wstring g_cfg_sounds_dir;
extern std::wstring g_cfg_html_path;

std::wstring utf8_to_wide(const std::string& str);
std::string wide_to_utf8(const std::wstring& wstr);
std::wstring get_parent_dir(const std::wstring& path);
std::wstring get_stem_name(const std::wstring& path);
bool file_exists_w(const std::wstring& path);
bool dir_exists_w(const std::wstring& path);

void load_studio_config();
void save_studio_config();
std::wstring resolve_sounds_dir(LPCWSTR ui_folder_val);

void types_log(LogLevel lv, const std::wstring& msg, bool force_popup = false);
