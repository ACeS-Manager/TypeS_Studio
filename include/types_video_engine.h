#pragma once
#include "exedit2_sdk.h"
#include <string>
#include <vector>
#include <cstdint>

// 文本对象静态体检与颜色探测结果
struct ObjectTextInspect {
    bool is_text_obj = false;
    std::string raw_text;
    bool per_char_enabled = true;
    double display_speed = 0.0;
    bool has_typewriter_filter = false;
    uint8_t base_r = 255, base_g = 255, base_b = 255;
    uint8_t edge_r = 0,   edge_g = 0,   edge_b = 0;
};

// 探测并解析 AviUtl2 原生文本对象的文本内容、是否开启每字独立对象、显示速度及字色/描边色
ObjectTextInspect inspect_text_object(EDIT_SECTION* edit, OBJECT_HANDLE obj, bool check_health, bool read_colors = false);

// 震屏脉冲结构体
struct ImpactPulse {
    int start_frame = 0;
    int end_frame   = 0;
    float amp_px    = 6.0f;
};

// 单字视觉状态
struct CharVisualState {
    int appear_frame     = 0;
    bool shake_enabled   = false;
    float shake_amp_px   = 2.5f;
    int shake_end_frame  = 2147483647;
    bool override_color  = false;
    uint8_t col_r        = 255;
    uint8_t col_g        = 255;
    uint8_t col_b        = 255;
};

// 单个文本对象的时间轴视觉预计算缓存
struct ParsedVisualTimeline {
    std::string raw_text;
    double fps = 0.0;
    std::vector<CharVisualState> chars_non_ws;
    std::vector<CharVisualState> chars_with_space;
    std::vector<CharVisualState> chars_all;
    std::vector<ImpactPulse> impacts;
};

// 清空视觉时间轴缓存
void clear_visual_timeline_cache();

// 核心视频帧渲染回调
bool func_proc_typewriter_video(FILTER_PROC_VIDEO* video);

// 打字机面板控件数组 (供 dllmain 注册使用)
extern void* g_typewriter_items[];
