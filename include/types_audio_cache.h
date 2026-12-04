#pragma once
#include <vector>
#include <string>

// 立体声 PCM 内存缓冲区
struct StereoBuffer {
    int sample_rate = 0;
    std::vector<float> left;
    std::vector<float> right;
    bool valid = false;
};

// 带有缓存池机制的高性能音效加载器 (自动搜索 .wav/.mp3 并自动重采样到 target_sr)
const StereoBuffer* load_sound_cached(const std::wstring& sounds_dir, const std::string& name_utf8, int target_sr);

// 清空所有已加载的音效 PCM 内存（由工程事件或“重新加载音效缓存”按钮触发）
void clear_sound_cache();
