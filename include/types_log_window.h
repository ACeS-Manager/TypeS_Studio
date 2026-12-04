#pragma once
#include <windows.h>
#include <string>
#include "types_common.h"

// 投递日志行到窗口队列并通知刷新
void post_log_to_window(LogLevel lv, const std::wstring& full_line, bool force_popup);

// 获取或延迟创建日志窗口句柄
HWND ensure_log_window_created();

// 显示 / 隐藏 / 切换日志窗显示状态 (mode: 1=强制弹出, 2=切换Toggle, 0=后台静默准备)
void toggle_or_show_log_window(int mode);

// 彻底释放窗口相关 GDI 对象（DLL 卸载时调用）
void free_log_window_resources();
