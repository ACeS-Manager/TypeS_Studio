#pragma once
#include "exedit2_sdk.h"
#include <cstdint>

// 核心音频帧处理主函数 (实时预览与主线渲染时调用)
bool func_proc_audio_master(FILTER_PROC_AUDIO* audio);

// 供菜单栏与按钮调用的核心功能：导出独立 WAV 文件与剧本出场帧核对表
void export_wav_and_script(EDIT_SECTION* edit);

// 重置总控混音时间轴调度器缓存
void reset_audio_master_schedule();

// 供打字机 / 诊断菜单触发的主动全工程健康体检扫描
void run_project_health_check(EDIT_SECTION* edit);

// 音频总控面板控件数组 (供 dllmain 注册使用)
extern void* g_audio_master_items[];
