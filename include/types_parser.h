#pragma once
#include <string>
#include <vector>
#include <cstdint>

// 默认剧本数学常量
static constexpr double DEFAULT_TBS    = 66.0;
static constexpr double DEFAULT_VOLUME = 0.80;
static const char*      DEFAULT_VOICE  = "default";

// 跨平台精度银行家舍入法 (4舍6入5看偶)
int bankers_round(double x);

// 符号与空白字符判定
double get_punct_extra_ms(uint32_t cp);
bool is_zero_time_char(uint32_t cp);
bool is_silent_char(uint32_t cp);
uint32_t next_utf8_codepoint(const std::string& s, size_t& pos);

// 文本与指令拆分工具
std::string trim_str(const std::string& s);
std::string to_lower_ascii(std::string s);
std::string normalize_loop_key(const std::string& raw_name);
std::vector<std::string> split_ws(const std::string& s);

// 颜色标签与指令分析
bool parse_types_color(const std::string& raw_param, bool& out_override, uint8_t& out_r, uint8_t& out_g, uint8_t& out_b);
bool is_known_types_cmd(const std::string& cmd);
void split_cmd_head_param(const std::string& raw_tag, std::string& out_cmd, std::string& out_param);
bool parse_bracket_tag(const std::string& text, size_t pos, size_t& out_next_pos, std::string& out_inner);

// 剧本语法体检与预清洗
void diagnose_script_syntax(const std::string& raw_text, const std::wstring& loc);
bool has_types_commands(const std::string& raw);
std::string sanitize_raw_text(const char* raw_utf8);

// 带有 VF (淡入淡出) 预计算的片段分词结构体
struct ClipToken {
    bool is_cmd = false;
    std::string cmd;
    std::string param;
    uint32_t cp = 0;
    bool has_fade_vol = false;
    float fade_vol = 0.8f;
};

void tokenize_clip_with_vf(const std::string& raw_text, std::vector<ClipToken>& tokens);
