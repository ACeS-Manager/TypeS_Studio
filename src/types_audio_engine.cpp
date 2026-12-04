#include "../include/types_audio_engine.h"
#include "../include/types_common.h"
#include "../include/types_parser.h"
#include "../include/types_audio_cache.h"
#include "../include/types_video_engine.h"
#include "../include/types_log_window.h"
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <mutex>
#include <shellapi.h>

// ==============================================================================
// 1. 数据结构定义
// ==============================================================================

struct OneShotEvent {
    bool is_speech = true;
    int ui_layer = 1;
    size_t clip_idx = 0;
    int64_t obj_id = 0;
    int64_t logical_sample = 0;
    int64_t start_sample = 0;
    int64_t play_end_sample = 0;
    int64_t fade_out_samples = 0;
    const StereoBuffer* pcm = nullptr;
    float gain_l = 1.0f;
    float gain_r = 1.0f;
};

struct DeferredCutCmd {
    int64_t cut_sample = 0;
    size_t source_clip_idx = 0;
    int source_ui_layer = 1;
    int64_t source_obj_id = 0;
    std::string mode_raw;
};

enum class LoopCmdType { START, VOL, STOP };
enum class LoopStopScope { SINGLE_KEY, LAYER_ALL, GLOBAL_ALL };

struct LoopCmdEvent {
    int64_t sample_pos = 0;
    int ui_layer = 1;
    int clip_frame_start = 0;
    LoopCmdType type = LoopCmdType::START;
    LoopStopScope stop_scope = LoopStopScope::SINGLE_KEY;
    bool is_auto_clamped = false;
    std::string track_key;
    std::string raw_sound_name;
    float vol   = 1.0f;
    float pan_l = 1.0f;
    float pan_r = 1.0f;
    int64_t fade_samples = 0;
};

struct LoopSegment {
    const StereoBuffer* pcm = nullptr;
    int64_t seg_start   = 0;
    int64_t seg_end     = 0;
    int64_t loop_origin = 0;
    float vol_start = 1.0f;
    float vol_end   = 1.0f;
    float pan_l     = 1.0f;
    float pan_r     = 1.0f;
};

struct MasterAudioSchedule {
    uint64_t signature = 0;
    int sample_rate = 48000;
    double fps = 30.0;
    int64_t max_end_sample = 0;
    std::vector<OneShotEvent> oneshots;
    std::vector<LoopSegment> loop_segments;
    std::string exported_script_report;
};

struct TimelineClipItem {
    int frame_start = 0;
    int frame_end   = 0;
    int internal_layer = 0;
    int ui_layer       = 1;
    int64_t obj_id     = 0;
    std::string layer_name_utf8;
    std::string raw_text;
    bool per_char_ok = true;
    double speed_val = 0.0;
    bool has_tw_filter = true;
};

struct ClipCharTiming {
    int appear_frame = 0;
    int64_t logical_sample = 0;
    bool past_clip_end = false;
};

struct ClipRuntimeRecord {
    int ui_layer = 1;
    int64_t obj_id = 0;
    double start_time_ms = 0.0;
    int64_t clip_start_smp = 0;
    int64_t clip_end_smp = 0;
    int64_t active_audio_end_smp = 0;
    bool silenced_by_other = false;
    int64_t silenced_at_sample = LLONG_MAX;
    int silenced_by_ui_layer = 0;
    std::vector<ClipCharTiming> char_timings;
};

static std::mutex g_sched_mutex;
static MasterAudioSchedule g_master_sched;
static uint64_t g_last_health_sig = 0;

static inline void calc_pan_gains(float pan_percent, float& out_l, float& out_r) {
    float p = std::max(-100.0f, std::min(100.0f, pan_percent)) / 100.0f;
    out_l = (p <= 0.0f) ? 1.0f : (1.0f - p);
    out_r = (p >= 0.0f) ? 1.0f : (1.0f + p);
}

static inline uint64_t fnv1a_mix(uint64_t h, const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static std::string format_mm_ss_ms(double ms) {
    double total_sec = ms / 1000.0;
    int mins = (int)(total_sec / 60.0);
    double secs = total_sec - mins * 60.0;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "@%02d:%06.3f", mins, secs);
    return buf;
}

static inline float hash_signed_float(uint32_t seed) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return ((float)(seed & 0xFFFF) / 32767.5f) - 1.0f;
}

static bool is_pure_unsigned_num(const std::string& s) {
    if (s.empty()) return false;
    bool has_digit = false;
    for (char ch : s) {
        if (std::isdigit((unsigned char)ch)) has_digit = true;
        else if (ch != '.') return false;
    }
    return has_digit;
}

static inline std::string make_layer_loop_id(int ui_layer, const std::string& key) {
    return std::to_string(ui_layer) + "|" + key;
}

// 将每个非零时字符映射回 raw_text 原始字节偏移，用于在 _script.txt 精准插入截断标记
static void map_timed_char_raw_offsets(const std::string& raw, std::vector<size_t>& out_offsets) {
    out_offsets.clear();
    if (raw.empty()) return;

    auto is_sp = [](char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
    };
    auto is_wd = [](char c) {
        unsigned char uc = static_cast<unsigned char>(c);
        return std::isalnum(uc) || c == '_';
    };
    auto is_hx = [](char c) {
        return std::isxdigit(static_cast<unsigned char>(c)) != 0;
    };

    std::string s1;
    std::vector<size_t> m1;
    s1.reserve(raw.size());
    m1.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == 'n') {
            s1 += '\n'; m1.push_back(i); ++i;
        } else if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == 'r') {
            s1 += '\r'; m1.push_back(i); ++i;
        } else {
            s1 += raw[i]; m1.push_back(i);
        }
    }

    std::string s2;
    std::vector<size_t> m2;
    s2.reserve(s1.size());
    m2.reserve(s1.size());
    for (size_t i = 0; i < s1.size(); ) {
        if (i + 3 <= s1.size() && s1.compare(i, 3, "mes") == 0 && (i == 0 || !is_wd(s1[i - 1]))) {
            size_t p = i + 3;
            while (p < s1.size() && is_sp(s1[p])) ++p;
            if (p < s1.size() && s1[p] == '(') {
                ++p;
                while (p < s1.size() && is_sp(s1[p])) ++p;
                if (p < s1.size() && (s1[p] == '"' || s1[p] == '\'')) {
                    size_t q_open = p;
                    bool matched = false;
                    size_t sf = q_open + 1;
                    while (sf < s1.size()) {
                        size_t q_close = s1.find_first_of("\"'", sf);
                        if (q_close == std::string::npos) break;
                        size_t aq = q_close + 1;
                        while (aq < s1.size() && is_sp(s1[aq])) ++aq;
                        if (aq < s1.size() && s1[aq] == ')') {
                            for (size_t k = q_open + 1; k < q_close; ++k) {
                                s2 += s1[k];
                                m2.push_back(m1[k]);
                            }
                            i = aq + 1;
                            matched = true;
                            break;
                        }
                        sf = q_close + 1;
                    }
                    if (matched) continue;
                }
            }
        }
        s2 += s1[i];
        m2.push_back(m1[i]);
        ++i;
    }

    std::string s3;
    std::vector<size_t> m3;
    s3.reserve(s2.size());
    m3.reserve(s2.size());
    for (size_t pos = 0; pos < s2.size(); ) {
        size_t open_p = s2.find("<?", pos);
        if (open_p == std::string::npos) {
            for (size_t k = pos; k < s2.size(); ++k) { s3 += s2[k]; m3.push_back(m2[k]); }
            break;
        }
        for (size_t k = pos; k < open_p; ++k) { s3 += s2[k]; m3.push_back(m2[k]); }
        size_t close_p = s2.find("?>", open_p + 2);
        if (close_p == std::string::npos) {
            for (size_t k = open_p; k < s2.size(); ++k) { s3 += s2[k]; m3.push_back(m2[k]); }
            break;
        }
        pos = close_p + 2;
    }

    std::string s4;
    std::vector<size_t> m4;
    s4.reserve(s3.size());
    m4.reserve(s3.size());
    for (size_t i = 0; i < s3.size(); ) {
        if (i + 2 < s3.size() && s3[i] == '<' && s3[i + 1] == '#') {
            size_t p = i + 2;
            while (p < s3.size() && is_hx(s3[p])) ++p;
            if (p < s3.size() && s3[p] == '>') { i = p + 1; continue; }
        }
        s4 += s3[i];
        m4.push_back(m3[i]);
        ++i;
    }

    size_t pos = 0;
    while (pos < s4.size()) {
        if (pos + 2 < s4.size() && s4[pos] == '[' && s4[pos + 1] == '#') {
            size_t next_pos = pos;
            std::string inner;
            parse_bracket_tag(s4, pos, next_pos, inner);
            pos = next_pos;
            continue;
        }
        if (s4[pos] == '#') {
            size_t j = pos + 1;
            while (j < s4.size() && s4[j] != ']' && s4[j] != '\n' && s4[j] != '\r' &&
                   !(j + 1 < s4.size() && s4[j] == '[' && s4[j + 1] == '#')) {
                ++j;
            }
            if (j < s4.size() && s4[j] == ']') {
                std::string cmd, param;
                split_cmd_head_param(s4.substr(pos + 1, j - (pos + 1)), cmd, param);
                if (is_known_types_cmd(cmd)) { pos = j + 1; continue; }
            }
        }
        size_t char_start = pos;
        uint32_t cp = next_utf8_codepoint(s4, pos);
        if (!is_zero_time_char(cp)) {
            out_offsets.push_back(m4[char_start]);
        }
    }
}

// ==============================================================================
// 2. 调度器重建与多轨剧本体检扫描
// ==============================================================================

static void rebuild_or_update_schedule(
    EDIT_SECTION* edit,
    int sample_rate,
    double fps,
    int64_t master_total_samples,
    const std::wstring& sounds_dir,
    bool enable_console_check
) {
    if (!edit || sample_rate <= 0 || fps <= 0.0) return;

    int layer_max = 64;
    if (edit->info && edit->info->layer_max >= 0) {
        layer_max = std::min(512, edit->info->layer_max + 2);
    }

    std::vector<TimelineClipItem> clips;
    std::unordered_map<std::string, int> layer_name_to_ui;

    uint64_t sig = 14695981039346656037ULL;
    sig = fnv1a_mix(sig, &sample_rate, sizeof(sample_rate));
    sig = fnv1a_mix(sig, &fps, sizeof(fps));
    sig = fnv1a_mix(sig, &master_total_samples, sizeof(master_total_samples));
    sig = fnv1a_mix(sig, sounds_dir.data(), sounds_dir.size() * sizeof(wchar_t));
    sig = fnv1a_mix(sig, &enable_console_check, sizeof(enable_console_check));

    for (int lay = 0; lay <= layer_max; ++lay) {
        if (edit->get_layer_enable && !edit->get_layer_enable(lay)) continue;

        int ui_lay = lay + 1;
        std::string lname_u8;
        if (edit->get_layer_name) {
            LPCWSTR wln = edit->get_layer_name(lay);
            if (wln && wln[0]) {
                lname_u8 = wide_to_utf8(wln);
                layer_name_to_ui[lname_u8] = ui_lay;
                layer_name_to_ui[to_lower_ascii(lname_u8)] = ui_lay;
            }
        }

        int search_f = 0;
        int guard = 0;
        while (edit->find_object && guard++ < 4096) {
            OBJECT_HANDLE obj = edit->find_object(lay, search_f);
            if (!obj) break;

            OBJECT_LAYER_FRAME lf = edit->get_object_layer_frame(obj);
            if (lf.layer != lay || lf.end < search_f) break;
            search_f = lf.end + 1;

            ObjectTextInspect insp = inspect_text_object(edit, obj, true, false);
            if (!insp.is_text_obj || !has_types_commands(insp.raw_text)) continue;

            TimelineClipItem item;
            item.frame_start     = lf.start;
            item.frame_end       = lf.end;
            item.internal_layer  = lay;
            item.ui_layer        = ui_lay;
            item.obj_id          = edit->get_object_id ? edit->get_object_id(obj) : (int64_t)(uintptr_t)obj;
            item.layer_name_utf8 = lname_u8;
            item.raw_text        = std::move(insp.raw_text);
            item.per_char_ok     = insp.per_char_enabled;
            item.speed_val       = insp.display_speed;
            item.has_tw_filter   = insp.has_typewriter_filter;

            sig = fnv1a_mix(sig, &item.frame_start, sizeof(item.frame_start));
            sig = fnv1a_mix(sig, &item.frame_end, sizeof(item.frame_end));
            sig = fnv1a_mix(sig, &item.ui_layer, sizeof(item.ui_layer));
            sig = fnv1a_mix(sig, &item.obj_id, sizeof(item.obj_id));
            sig = fnv1a_mix(sig, item.layer_name_utf8.data(), item.layer_name_utf8.size());
            sig = fnv1a_mix(sig, item.raw_text.data(), item.raw_text.size());
            sig = fnv1a_mix(sig, &item.per_char_ok, sizeof(item.per_char_ok));
            sig = fnv1a_mix(sig, &item.speed_val, sizeof(item.speed_val));
            sig = fnv1a_mix(sig, &item.has_tw_filter, sizeof(item.has_tw_filter));

            clips.push_back(std::move(item));
        }
    }

    if (sig == g_master_sched.signature && g_master_sched.sample_rate == sample_rate) {
        return;
    }

    const bool emit_diag_logs = (sig != g_last_health_sig);
    if (emit_diag_logs) {
        g_last_health_sig = sig;
        if (enable_console_check) {
            toggle_or_show_log_window(0);
        }

        types_log(LogLevel::INFO, L"检测到工程剧本更新，共扫描到 " + std::to_wstring(clips.size()) +
               L" 个活动 TypeS 文本切片 (FPS=" + std::to_wstring((int)std::round(fps)) +
               L", Audio=" + std::to_wstring(sample_rate) + L"Hz)");

        for (const auto& c : clips) {
            std::wstring loc = L"UI轨道 " + std::to_wstring(c.ui_layer) +
                               (c.layer_name_utf8.empty() ? L"" : (L" [" + utf8_to_wide(c.layer_name_utf8) + L"]")) +
                               L" (起始帧 " + std::to_wstring(c.frame_start) + L")";
            if (!c.per_char_ok) {
                types_log(LogLevel::WARN, loc + L" 含有 TypeS 指令，但未勾选 [文字毎に個別オブジェクト (每字独立对象)]！");
            }
            if (std::abs(c.speed_val) > 1e-4) {
                types_log(LogLevel::WARN, loc + L" 的原生 [表示速度] 不为 0 (当前=" + std::to_wstring(c.speed_val) + L")，请归零以免冲突！");
            }
            if (!c.has_tw_filter) {
                types_log(LogLevel::WARN, loc + L" 未挂载或未启用 [打字机 (TypeS_Typewriter)] 滤镜！");
            }
            diagnose_script_syntax(c.raw_text, loc);
        }
    }

    std::sort(clips.begin(), clips.end(), [](const TimelineClipItem& a, const TimelineClipItem& b) {
        if (a.frame_start != b.frame_start) return a.frame_start < b.frame_start;
        return a.ui_layer < b.ui_layer;
    });

    MasterAudioSchedule next_sched;
    next_sched.signature   = sig;
    next_sched.sample_rate = sample_rate;
    next_sched.fps         = fps;

    std::vector<ClipRuntimeRecord> clip_records(clips.size());
    std::vector<DeferredCutCmd> deferred_cuts;
    std::vector<LoopCmdEvent> loop_cmds;

    const int64_t auto_clamp_fade_smp = std::max<int64_t>(16, (int64_t)(0.030 * sample_rate));

    std::vector<ClipToken> tokens;
    for (size_t c_idx = 0; c_idx < clips.size(); ++c_idx) {
        const auto& clip = clips[c_idx];
        auto& rec = clip_records[c_idx];

        tokenize_clip_with_vf(clip.raw_text, tokens);

        double start_time_ms   = ((double)clip.frame_start / fps) * 1000.0;
        int64_t clip_start_smp = (int64_t)((start_time_ms / 1000.0) * sample_rate);
        int64_t clip_end_smp   = (int64_t)((((double)(clip.frame_end + 1) / fps)) * sample_rate);
        if (clip_end_smp < clip_start_smp) clip_end_smp = clip_start_smp;

        rec.ui_layer       = clip.ui_layer;
        rec.obj_id         = clip.obj_id;
        rec.start_time_ms  = start_time_ms;
        rec.clip_start_smp = clip_start_smp;
        rec.clip_end_smp   = clip_end_smp;

        int64_t audio_cursor = clip_start_smp;
        double rel_ms = 0.0;

        double current_step_ms = DEFAULT_TBS;
        float volume = (float)DEFAULT_VOLUME;
        std::string voice = DEFAULT_VOICE;
        float pan_val = 0.0f;
        bool jitter_on = false;
        double jitter_max_ms = 6.0;

        std::unordered_set<std::string> local_started_loops;
        int char_counter = 0;

        for (const auto& tk : tokens) {
            const bool past_clip_end = (audio_cursor >= clip_end_smp);

            if (tk.is_cmd) {
                const std::string& cmd = tk.cmd;
                const std::string& prm = tk.param;

                if (cmd == "cut-speech") {
                    if (!past_clip_end) {
                        deferred_cuts.push_back({ audio_cursor, c_idx, clip.ui_layer, clip.obj_id, prm });
                    }
                } else if (cmd == "cps" || cmd == "speed") {
                    double v = std::atof(prm.c_str());
                    if (v > 0.0) current_step_ms = 1000.0 / v;
                } else if (cmd == "tbs") {
                    double v = std::atof(prm.c_str());
                    if (v > 0.0) current_step_ms = v;
                } else if (cmd == "p" || cmd == "pause") {
                    double p_ms = std::atof(prm.c_str());
                    if (p_ms > 0.0) {
                        audio_cursor += (int64_t)((p_ms / 1000.0) * sample_rate);
                        rel_ms += p_ms;
                    }
                } else if (cmd == "v") {
                    volume = std::max(0.0f, std::min(1.0f, (float)std::atof(prm.c_str()) / 100.0f));
                } else if (cmd == "voice") {
                    if (!prm.empty()) voice = prm;
                } else if (cmd == "pan") {
                    pan_val = prm.empty() ? 0.0f : (float)std::atof(prm.c_str());
                } else if (cmd == "pan-end" || cmd == "pan-stop") {
                    pan_val = 0.0f;
                } else if (cmd == "jitter-start") {
                    jitter_on = true;
                    jitter_max_ms = 6.0;
                    if (!prm.empty()) {
                        double jm = std::atof(prm.c_str());
                        if (jm > 0.0) jitter_max_ms = std::min(30.0, jm);
                    }
                } else if (cmd == "jitter-end" || cmd == "jitter-stop") {
                    jitter_on = false;
                } else if (cmd == "sfx") {
                    if (!past_clip_end) {
                        std::string sfx_name = prm;
                        float sfx_vol = 1.0f;
                        size_t lsp = prm.find_last_of(" \t");
                        if (lsp != std::string::npos) {
                            std::string tail = trim_str(prm.substr(lsp + 1));
                            if (is_pure_unsigned_num(tail)) {
                                sfx_name = trim_str(prm.substr(0, lsp));
                                sfx_vol = std::max(0.0f, std::min(1.0f, (float)std::atof(tail.c_str()) / 100.0f));
                            }
                        }
                        const StereoBuffer* pcm = load_sound_cached(sounds_dir, sfx_name, sample_rate);
                        if (pcm) {
                            float gl, gr;
                            calc_pan_gains(pan_val, gl, gr);
                            int64_t end_s = audio_cursor + (int64_t)pcm->left.size();
                            next_sched.oneshots.push_back({
                                false, clip.ui_layer, c_idx, clip.obj_id,
                                audio_cursor, audio_cursor, end_s, 0,
                                pcm, sfx_vol * gl, sfx_vol * gr
                            });
                        }
                    }
                } else if (cmd == "loop-start") {
                    if (!past_clip_end) {
                        std::string lname = prm;
                        float lvol = 1.0f;
                        size_t lsp = prm.find_last_of(" \t");
                        if (lsp != std::string::npos) {
                            std::string tail = trim_str(prm.substr(lsp + 1));
                            if (is_pure_unsigned_num(tail)) {
                                lname = trim_str(prm.substr(0, lsp));
                                lvol = std::max(0.0f, std::min(1.0f, (float)std::atof(tail.c_str()) / 100.0f));
                            }
                        }
                        std::string norm_key = normalize_loop_key(lname);
                        if (!norm_key.empty()) {
                            float pl, pr;
                            calc_pan_gains(pan_val, pl, pr);
                            loop_cmds.push_back({
                                audio_cursor, clip.ui_layer, clip.frame_start,
                                LoopCmdType::START, LoopStopScope::SINGLE_KEY, false,
                                norm_key, lname, lvol, pl, pr, 0
                            });
                            local_started_loops.insert(norm_key);
                        }
                    }
                } else if (cmd == "loop-vol") {
                    std::string vname;
                    float nv = 1.0f;
                    bool parsed_vol = false;
                    size_t lsp = prm.find_last_of(" \t");
                    if (lsp != std::string::npos) {
                        std::string tail = trim_str(prm.substr(lsp + 1));
                        if (is_pure_unsigned_num(tail)) {
                            vname = trim_str(prm.substr(0, lsp));
                            nv = std::max(0.0f, std::min(1.0f, (float)std::atof(tail.c_str()) / 100.0f));
                            parsed_vol = !vname.empty();
                        }
                    }
                    if (parsed_vol) {
                        std::string norm_key = normalize_loop_key(vname);
                        if (!past_clip_end) {
                            loop_cmds.push_back({
                                audio_cursor, clip.ui_layer, clip.frame_start,
                                LoopCmdType::VOL, LoopStopScope::SINGLE_KEY, false,
                                norm_key, vname, nv, 1.0f, 1.0f, 0
                            });
                        } else if (local_started_loops.count(norm_key)) {
                            loop_cmds.push_back({
                                clip_end_smp, clip.ui_layer, clip.frame_start,
                                LoopCmdType::VOL, LoopStopScope::SINGLE_KEY, true,
                                norm_key, vname, nv, 1.0f, 1.0f, 0
                            });
                        }
                    }
                } else if (cmd == "loop-stop" || cmd == "loop-end") {
                    std::string p_trim = trim_str(prm);
                    LoopStopScope scope = LoopStopScope::LAYER_ALL;
                    std::string target_raw;
                    std::string target_key;
                    double fade_ms = 0.0;

                    if (p_trim.empty()) {
                        scope = LoopStopScope::LAYER_ALL;
                    } else if (is_pure_unsigned_num(p_trim)) {
                        scope = LoopStopScope::LAYER_ALL;
                        fade_ms = std::atof(p_trim.c_str());
                    } else {
                        size_t lsp = p_trim.find_last_of(" \t");
                        if (lsp != std::string::npos) {
                            std::string tail = trim_str(p_trim.substr(lsp + 1));
                            if (is_pure_unsigned_num(tail)) {
                                target_raw = trim_str(p_trim.substr(0, lsp));
                                fade_ms = std::atof(tail.c_str());
                            } else {
                                target_raw = p_trim;
                            }
                        } else {
                            target_raw = p_trim;
                        }
                        target_key = normalize_loop_key(target_raw);
                        scope = (target_key == "all") ? LoopStopScope::GLOBAL_ALL : LoopStopScope::SINGLE_KEY;
                    }

                    int64_t fade_smp = (int64_t)((std::max(0.0, fade_ms) / 1000.0) * sample_rate);
                    if (!past_clip_end) {
                        loop_cmds.push_back({
                            audio_cursor, clip.ui_layer, clip.frame_start,
                            LoopCmdType::STOP, scope, false,
                            target_key, target_raw, 0.0f, 1.0f, 1.0f, fade_smp
                        });
                        if (scope == LoopStopScope::GLOBAL_ALL || scope == LoopStopScope::LAYER_ALL) {
                            local_started_loops.clear();
                        } else {
                            local_started_loops.erase(target_key);
                        }
                    } else {
                        int64_t clamped_fade = (fade_smp > 0) ? fade_smp : auto_clamp_fade_smp;
                        if (scope == LoopStopScope::SINGLE_KEY) {
                            if (local_started_loops.count(target_key)) {
                                loop_cmds.push_back({
                                    clip_end_smp, clip.ui_layer, clip.frame_start,
                                    LoopCmdType::STOP, LoopStopScope::SINGLE_KEY, true,
                                    target_key, target_raw, 0.0f, 1.0f, 1.0f, clamped_fade
                                });
                                local_started_loops.erase(target_key);
                            }
                        } else if (!local_started_loops.empty()) {
                            for (const auto& lk_key : local_started_loops) {
                                loop_cmds.push_back({
                                    clip_end_smp, clip.ui_layer, clip.frame_start,
                                    LoopCmdType::STOP, LoopStopScope::SINGLE_KEY, true,
                                    lk_key, lk_key, 0.0f, 1.0f, 1.0f, clamped_fade
                                });
                            }
                            local_started_loops.clear();
                        }
                    }
                }
                continue;
            }

            if (is_zero_time_char(tk.cp)) continue;

            int char_frame = bankers_round((rel_ms / 1000.0) * fps);
            rec.char_timings.push_back({ char_frame, audio_cursor, past_clip_end });

            if (tk.has_fade_vol) volume = tk.fade_vol;

            if (!past_clip_end && !is_silent_char(tk.cp)) {
                const StereoBuffer* pcm = load_sound_cached(sounds_dir, voice, sample_rate);
                if (pcm) {
                    float gl, gr;
                    calc_pan_gains(pan_val, gl, gr);

                    int64_t jitter_smp = 0;
                    if (jitter_on) {
                        float r01 = (hash_signed_float((uint32_t)(clip.ui_layer * 1315423911u + char_counter * 2654435761u)) + 1.0f) * 0.5f;
                        jitter_smp = (int64_t)(((r01 * jitter_max_ms) / 1000.0) * sample_rate);
                    }
                    int64_t fire_smp = audio_cursor + jitter_smp;
                    int64_t end_s    = fire_smp + (int64_t)pcm->left.size();
                    next_sched.oneshots.push_back({
                        true, clip.ui_layer, c_idx, clip.obj_id,
                        audio_cursor, fire_smp, end_s, 0,
                        pcm, volume * gl, volume * gr
                    });
                }
            }

            double step_ms = current_step_ms + get_punct_extra_ms(tk.cp);
            audio_cursor += (int64_t)((step_ms / 1000.0) * sample_rate);
            rel_ms += step_ms;
            ++char_counter;
        }

        rec.active_audio_end_smp = std::min<int64_t>(audio_cursor, clip_end_smp);
        next_sched.max_end_sample = std::max<int64_t>(next_sched.max_end_sample, clip_end_smp);
    }

    // ==========================================================================
    // Pass 2: 全局拓扑 cut-speech 手术
    // ==========================================================================
    if (!deferred_cuts.empty()) {
        std::stable_sort(deferred_cuts.begin(), deferred_cuts.end(), [](const DeferredCutCmd& a, const DeferredCutCmd& b) {
            return a.cut_sample < b.cut_sample;
        });

        const int64_t micro_fade_smp = std::max<int64_t>(16, (int64_t)(0.008 * sample_rate));

        for (const auto& dc : deferred_cuts) {
            if (dc.source_clip_idx >= clip_records.size()) continue;
            const auto& src_rec = clip_records[dc.source_clip_idx];

            // 死人不能反杀：若发令切片在此时刻之前已被其他切片封嘴，则其后续 cut-speech 作废
            if (src_rec.silenced_by_other && dc.cut_sample >= src_rec.silenced_at_sample) {
                continue;
            }

            std::string m = trim_str(dc.mode_raw);
            std::string m_low = to_lower_ascii(m);
            bool cut_all = false;
            bool cut_others = false;
            std::unordered_set<int> target_layers;

            if (m.empty() || m_low == "default" || m_low == "self") {
                target_layers.insert(dc.source_ui_layer);
            } else {
                auto it_whole = layer_name_to_ui.find(m);
                if (it_whole == layer_name_to_ui.end()) it_whole = layer_name_to_ui.find(m_low);
                if (it_whole != layer_name_to_ui.end()) {
                    target_layers.insert(it_whole->second);
                } else {
                    auto tokens_m = split_ws(m);
                    for (const auto& tok : tokens_m) {
                        std::string tl = to_lower_ascii(tok);
                        if (tl == "all") {
                            cut_all = true;
                        } else if (tl == "others" || tl == "other") {
                            cut_others = true;
                        } else if (tl == "self" || tl == "default") {
                            target_layers.insert(dc.source_ui_layer);
                        } else {
                            auto it_n = layer_name_to_ui.find(tok);
                            if (it_n == layer_name_to_ui.end()) it_n = layer_name_to_ui.find(tl);
                            if (it_n != layer_name_to_ui.end()) {
                                target_layers.insert(it_n->second);
                            } else {
                                bool all_digits = !tok.empty();
                                for (char ch : tok) if (!std::isdigit((unsigned char)ch)) { all_digits = false; break; }
                                if (all_digits) target_layers.insert(std::atoi(tok.c_str()));
                            }
                        }
                    }
                }
            }

            // 标记在 dc.cut_sample 时刻正处于物理生命周期内的受影响外人活跃切片 (Active Clips)
            std::unordered_set<size_t> hit_other_clips;
            for (size_t i = 0; i < clip_records.size(); ++i) {
                auto& cr = clip_records[i];
                if (i == dc.source_clip_idx || cr.obj_id == dc.source_obj_id) continue;

                // 只切在 cut_sample 这一刻正活着的切片，绝不株连后面新出场的独立文本框
                if (dc.cut_sample < cr.clip_start_smp || dc.cut_sample >= cr.clip_end_smp) continue;

                bool layer_hit = false;
                if (cut_all) {
                    layer_hit = true;
                } else if (cut_others && cr.ui_layer != dc.source_ui_layer) {
                    layer_hit = true;
                } else if (target_layers.count(cr.ui_layer)) {
                    layer_hit = true;
                }

                if (layer_hit) {
                    hit_other_clips.insert(i);
                    if (!cr.silenced_by_other || dc.cut_sample < cr.silenced_at_sample) {
                        cr.silenced_by_other    = true;
                        cr.silenced_at_sample   = dc.cut_sample;
                        cr.silenced_by_ui_layer = dc.source_ui_layer;
                    }
                }
            }

            const bool affect_self = (cut_all || target_layers.count(dc.source_ui_layer));

            if (!next_sched.oneshots.empty()) {
                std::vector<OneShotEvent> survived;
                survived.reserve(next_sched.oneshots.size());
                for (auto& ev : next_sched.oneshots) {
                    if (!ev.is_speech) {
                        // SFX 音效绝对免死保留
                        survived.push_back(ev);
                        continue;
                    }

                    const bool is_self_clip = (ev.clip_idx == dc.source_clip_idx || ev.obj_id == dc.source_obj_id);
                    if (is_self_clip) {
                        // 发令者自身豁免规则：无论写 self、all 还是本轨数字，>= cut_sample 的字一律放行不吞首字！
                        // 仅对 < cut_sample 的前字残留尾音施加 8ms 微淡出
                        if (affect_self && ev.logical_sample < dc.cut_sample &&
                            ev.start_sample < dc.cut_sample && ev.play_end_sample > dc.cut_sample) {
                            int64_t new_end = std::min<int64_t>(ev.play_end_sample, dc.cut_sample + micro_fade_smp);
                            ev.fade_out_samples = std::max<int64_t>(1, new_end - dc.cut_sample);
                            ev.play_end_sample  = new_end;
                        }
                        survived.push_back(ev);
                    } else if (hit_other_clips.count(ev.clip_idx)) {
                        // 外人当前活跃切片：>= cut_sample 的待发字音直接蒸发销毁
                        if (ev.logical_sample >= dc.cut_sample || ev.start_sample >= dc.cut_sample) {
                            continue;
                        }
                        // 正在跨越截断点的尾音施加 8ms 防爆音微淡出
                        if (ev.play_end_sample > dc.cut_sample) {
                            int64_t new_end = std::min<int64_t>(ev.play_end_sample, dc.cut_sample + micro_fade_smp);
                            ev.fade_out_samples = std::max<int64_t>(1, new_end - dc.cut_sample);
                            ev.play_end_sample  = new_end;
                        }
                        survived.push_back(ev);
                    } else {
                        survived.push_back(ev);
                    }
                }
                next_sched.oneshots.swap(survived);
            }
        }
    }

    std::sort(next_sched.oneshots.begin(), next_sched.oneshots.end(), [](const OneShotEvent& a, const OneShotEvent& b) {
        return a.start_sample < b.start_sample;
    });

    for (const auto& ev : next_sched.oneshots) {
        next_sched.max_end_sample = std::max<int64_t>(next_sched.max_end_sample, ev.play_end_sample);
    }

    // ==========================================================================
    // Pass 3: 循环音轨状态机 (严格绑定 ui_layer 轨道隔离 + 跨轨误操作拦截 WARN)
    // ==========================================================================
    if (!loop_cmds.empty()) {
        std::stable_sort(loop_cmds.begin(), loop_cmds.end(), [](const LoopCmdEvent& a, const LoopCmdEvent& b) {
            if (a.sample_pos != b.sample_pos) return a.sample_pos < b.sample_pos;
            return a.ui_layer < b.ui_layer;
        });

        int64_t timeline_horizon = std::max<int64_t>(next_sched.max_end_sample, master_total_samples);
        if (timeline_horizon <= 0) timeline_horizon = (int64_t)sample_rate * 300;

        struct ActiveLoopState {
            int owner_ui_layer = 1;
            std::string track_key;
            const StereoBuffer* pcm = nullptr;
            int64_t origin_sample = 0;
            int64_t cur_seg_start = 0;
            float cur_vol = 1.0f;
            float pan_l   = 1.0f;
            float pan_r   = 1.0f;
        };

        // 复合键: "ui_layer|track_key"，严格轨道隔离
        std::unordered_map<std::string, ActiveLoopState> active_loops;

        auto warn_cross_track_if_needed = [&](const LoopCmdEvent& lc, const wchar_t* action_verb) {
            if (!emit_diag_logs || lc.is_auto_clamped || lc.track_key.empty()) return;
            std::vector<int> other_owners;
            for (const auto& kv : active_loops) {
                if (kv.second.track_key == lc.track_key && kv.second.owner_ui_layer != lc.ui_layer) {
                    other_owners.push_back(kv.second.owner_ui_layer);
                }
            }
            if (!other_owners.empty()) {
                std::sort(other_owners.begin(), other_owners.end());
                other_owners.erase(std::unique(other_owners.begin(), other_owners.end()), other_owners.end());
                std::wstring owners_str;
                for (size_t idx = 0; idx < other_owners.size(); ++idx) {
                    if (idx > 0) owners_str += L", ";
                    owners_str += L"UI轨道 " + std::to_wstring(other_owners[idx]);
                }
                std::wstring disp_name = utf8_to_wide(lc.raw_sound_name.empty() ? lc.track_key : lc.raw_sound_name);
                types_log(LogLevel::WARN,
                       L"UI轨道 " + std::to_wstring(lc.ui_layer) + L" (起始帧 " + std::to_wstring(lc.clip_frame_start) +
                       L") 试图" + action_verb + L"循环音 [" + disp_name + L"]，但该循环音属于 " + owners_str +
                       L"！已自动拦截跨轨操作（请检查是否误将文本框拖到了其他轨道）。");
            }
        };

        for (const auto& lc : loop_cmds) {
            const std::string map_id = make_layer_loop_id(lc.ui_layer, lc.track_key);

            if (lc.type == LoopCmdType::START) {
                const StereoBuffer* pcm = load_sound_cached(sounds_dir, lc.raw_sound_name, sample_rate);
                if (!pcm || pcm->left.empty()) continue;

                auto it = active_loops.find(map_id);
                if (it != active_loops.end()) {
                    if (lc.sample_pos > it->second.cur_seg_start) {
                        next_sched.loop_segments.push_back({
                            it->second.pcm, it->second.cur_seg_start, lc.sample_pos,
                            it->second.origin_sample, it->second.cur_vol, it->second.cur_vol,
                            it->second.pan_l, it->second.pan_r
                        });
                    }
                    it->second.pcm           = pcm;
                    it->second.cur_seg_start = lc.sample_pos;
                    it->second.cur_vol       = lc.vol;
                    it->second.pan_l         = lc.pan_l;
                    it->second.pan_r         = lc.pan_r;
                } else {
                    active_loops[map_id] = {
                        lc.ui_layer, lc.track_key, pcm,
                        lc.sample_pos, lc.sample_pos, lc.vol, lc.pan_l, lc.pan_r
                    };
                }
            } else if (lc.type == LoopCmdType::VOL) {
                auto it = active_loops.find(map_id);
                if (it != active_loops.end()) {
                    if (lc.sample_pos > it->second.cur_seg_start) {
                        next_sched.loop_segments.push_back({
                            it->second.pcm, it->second.cur_seg_start, lc.sample_pos,
                            it->second.origin_sample, it->second.cur_vol, it->second.cur_vol,
                            it->second.pan_l, it->second.pan_r
                        });
                    }
                    int64_t ramp = (int64_t)(0.05 * sample_rate);
                    next_sched.loop_segments.push_back({
                        it->second.pcm, lc.sample_pos, lc.sample_pos + ramp,
                        it->second.origin_sample, it->second.cur_vol, lc.vol,
                        it->second.pan_l, it->second.pan_r
                    });
                    it->second.cur_seg_start = lc.sample_pos + ramp;
                    it->second.cur_vol = lc.vol;
                } else {
                    // 本轨道没有开启过该循环音，严禁跨轨调节并检查是否拖错轨
                    warn_cross_track_if_needed(lc, L"调节音量");
                }
            } else if (lc.type == LoopCmdType::STOP) {
                std::vector<std::string> ids_to_stop;

                if (lc.stop_scope == LoopStopScope::GLOBAL_ALL) {
                    // 唯独显式写 [#loop-stop all] 时享有全局全清特权
                    for (const auto& kv : active_loops) {
                        ids_to_stop.push_back(kv.first);
                    }
                } else if (lc.stop_scope == LoopStopScope::LAYER_ALL) {
                    // 无参裸写 [#loop-stop] 只安全关停本轨道自己的循环音
                    for (const auto& kv : active_loops) {
                        if (kv.second.owner_ui_layer == lc.ui_layer) {
                            ids_to_stop.push_back(kv.first);
                        }
                    }
                } else {
                    if (active_loops.count(map_id)) {
                        ids_to_stop.push_back(map_id);
                    } else {
                        // 本轨道未开启该循环音，严禁跨轨关停并检查是否拖错轨
                        warn_cross_track_if_needed(lc, L"关停");
                    }
                }

                for (const auto& id : ids_to_stop) {
                    auto& st = active_loops[id];
                    if (lc.sample_pos > st.cur_seg_start) {
                        next_sched.loop_segments.push_back({
                            st.pcm, st.cur_seg_start, lc.sample_pos,
                            st.origin_sample, st.cur_vol, st.cur_vol,
                            st.pan_l, st.pan_r
                        });
                    }
                    if (lc.fade_samples > 0) {
                        next_sched.loop_segments.push_back({
                            st.pcm, lc.sample_pos, lc.sample_pos + lc.fade_samples,
                            st.origin_sample, st.cur_vol, 0.0f,
                            st.pan_l, st.pan_r
                        });
                        next_sched.max_end_sample = std::max<int64_t>(next_sched.max_end_sample, lc.sample_pos + lc.fade_samples);
                    }
                    active_loops.erase(id);
                }
            }
        }

        timeline_horizon = std::max<int64_t>(timeline_horizon, next_sched.max_end_sample);
        for (const auto& kv : active_loops) {
            const auto& st = kv.second;
            if (timeline_horizon > st.cur_seg_start) {
                next_sched.loop_segments.push_back({
                    st.pcm, st.cur_seg_start, timeline_horizon,
                    st.origin_sample, st.cur_vol, st.cur_vol,
                    st.pan_l, st.pan_r
                });
                next_sched.max_end_sample = std::max<int64_t>(next_sched.max_end_sample, timeline_horizon);
            }
        }
    }

    // ==========================================================================
    // Pass 4: 生成 _script.txt 核对表 (保留全文，精准标注裁剪与 cut-speech 打断位置)
    // ==========================================================================
    std::string report =
        "// ==============================================================================\n"
        "// TypeS_Studio v1.0.0 剧本与出场帧同步核对表 (FPS: " + std::to_string((int)std::round(fps)) +
        " | SampleRate: " + std::to_string(sample_rate) + "Hz)\n"
        "// ==============================================================================\n\n";

    std::vector<size_t> raw_char_offsets;
    for (size_t c_idx = 0; c_idx < clips.size(); ++c_idx) {
        const auto& clip = clips[c_idx];
        const auto& rec  = clip_records[c_idx];

        std::string active_csv, cut_csv;
        int first_trim_char_idx = -1;
        int first_cut_char_idx  = -1;

        for (size_t k = 0; k < rec.char_timings.size(); ++k) {
            const auto& ct = rec.char_timings[k];
            const bool is_trimmed = ct.past_clip_end;
            const bool is_cut     = (rec.silenced_by_other && ct.logical_sample >= rec.silenced_at_sample);

            if (is_trimmed && first_trim_char_idx < 0) first_trim_char_idx = (int)k;
            if (!is_trimmed && is_cut && first_cut_char_idx < 0) first_cut_char_idx = (int)k;

            if (!is_trimmed && !is_cut) {
                if (!active_csv.empty()) active_csv += ",";
                active_csv += std::to_string(ct.appear_frame);
            } else {
                if (!cut_csv.empty()) cut_csv += ",";
                cut_csv += std::to_string(ct.appear_frame);
            }
        }

        std::string frames_line = active_csv;
        if (!cut_csv.empty()) {
            if (!frames_line.empty()) frames_line += " | ";
            frames_line += "(已截断/静音: " + cut_csv + ")";
        }

        // 在原始全文对应字节位置插入醒目标记
        std::string annotated_text = clip.raw_text;
        if (first_trim_char_idx >= 0 || first_cut_char_idx >= 0) {
            map_timed_char_raw_offsets(clip.raw_text, raw_char_offsets);

            struct MarkerIns {
                size_t byte_pos;
                int priority;
                std::string label;
            };
            std::vector<MarkerIns> markers;

            if (first_cut_char_idx >= 0 && (size_t)first_cut_char_idx < raw_char_offsets.size()) {
                markers.push_back({
                    raw_char_offsets[(size_t)first_cut_char_idx],
                    1,
                    "🔇【←此处起被 UI轨道" + std::to_string(rec.silenced_by_ui_layer) + " cut-speech 打断打字音】"
                });
            }
            if (first_trim_char_idx >= 0 && (size_t)first_trim_char_idx < raw_char_offsets.size()) {
                markers.push_back({
                    raw_char_offsets[(size_t)first_trim_char_idx],
                    2,
                    "✂️【←此处起超出文本框结束帧(" + std::to_string(clip.frame_end) + ")，后续已截断】"
                });
            }

            // 从后往前插入，保证前面的字节偏移不被破坏
            std::sort(markers.begin(), markers.end(), [](const MarkerIns& a, const MarkerIns& b) {
                if (a.byte_pos != b.byte_pos) return a.byte_pos > b.byte_pos;
                return a.priority > b.priority;
            });
            for (const auto& mk : markers) {
                if (mk.byte_pos <= annotated_text.size()) {
                    annotated_text.insert(mk.byte_pos, mk.label);
                }
            }
        }

        std::string lname_disp = clip.layer_name_utf8.empty()
            ? ("UI Layer " + std::to_string(clip.ui_layer))
            : clip.layer_name_utf8;
        report += "// [UI轨道 " + std::to_string(clip.ui_layer) + " / " + lname_disp +
                  "] (帧范围: " + std::to_string(clip.frame_start) + "~" + std::to_string(clip.frame_end) + ")\n";
        report += "// [出场帧表]: " + frames_line + "\n";
        report += format_mm_ss_ms(rec.start_time_ms) + " " + annotated_text + "\n\n";
    }

    next_sched.exported_script_report = std::move(report);
    g_master_sched = std::move(next_sched);
}

// ==============================================================================
// 3. 混音区间填入算法
// ==============================================================================

static void mix_audio_range(const MasterAudioSchedule& sched, int64_t chunk_start, int sample_num, float* out_l, float* out_r, float master_gain) {
    std::memset(out_l, 0, sizeof(float) * sample_num);
    std::memset(out_r, 0, sizeof(float) * sample_num);
    if (sample_num <= 0) return;

    int64_t chunk_end = chunk_start + sample_num;

    for (const auto& ev : sched.oneshots) {
        if (ev.start_sample >= chunk_end) break;
        if (!ev.pcm || ev.pcm->left.empty()) continue;

        int64_t natural_end = ev.start_sample + (int64_t)ev.pcm->left.size();
        int64_t ev_end = (ev.play_end_sample > 0) ? std::min<int64_t>(natural_end, ev.play_end_sample) : natural_end;
        if (ev_end <= chunk_start || ev_end <= ev.start_sample) continue;

        int64_t ov_s = std::max<int64_t>(chunk_start, ev.start_sample);
        int64_t ov_e = std::min<int64_t>(chunk_end, ev_end);
        float gl = ev.gain_l * master_gain;
        float gr = ev.gain_r * master_gain;
        int64_t fade_start_s = (ev.fade_out_samples > 0) ? (ev_end - ev.fade_out_samples) : ev_end;

        const float* pl = ev.pcm->left.data();
        const float* pr = ev.pcm->right.data();
        for (int64_t s = ov_s; s < ov_e; ++s) {
            size_t dst_i = (size_t)(s - chunk_start);
            size_t src_i = (size_t)(s - ev.start_sample);
            float env = 1.0f;
            if (s >= fade_start_s && ev.fade_out_samples > 0) {
                env = (float)(ev_end - s) / (float)ev.fade_out_samples;
            }
            out_l[dst_i] += pl[src_i] * (gl * env);
            out_r[dst_i] += pr[src_i] * (gr * env);
        }
    }

    for (const auto& seg : sched.loop_segments) {
        if (!seg.pcm || seg.pcm->left.empty()) continue;
        if (seg.seg_end <= chunk_start || seg.seg_start >= chunk_end) continue;

        int64_t ov_s = std::max<int64_t>(chunk_start, seg.seg_start);
        int64_t ov_e = std::min<int64_t>(chunk_end, seg.seg_end);
        size_t loop_len = seg.pcm->left.size();
        int64_t seg_total = std::max<int64_t>(1, seg.seg_end - seg.seg_start);
        bool ramping = (std::abs(seg.vol_end - seg.vol_start) > 1e-5f);

        const float* pl = seg.pcm->left.data();
        const float* pr = seg.pcm->right.data();

        for (int64_t s = ov_s; s < ov_e; ++s) {
            size_t dst_i = (size_t)(s - chunk_start);
            size_t src_i = (size_t)((s - seg.loop_origin) % (int64_t)loop_len);
            float v = seg.vol_start;
            if (ramping) {
                float t = (float)(s - seg.seg_start) / (float)seg_total;
                v = seg.vol_start + (seg.vol_end - seg.vol_start) * t;
            }
            float g = v * master_gain;
            out_l[dst_i] += pl[src_i] * (g * seg.pan_l);
            out_r[dst_i] += pr[src_i] * (g * seg.pan_r);
        }
    }

    for (int i = 0; i < sample_num; ++i) {
        if (out_l[i] > 1.0f) out_l[i] = 1.0f; else if (out_l[i] < -1.0f) out_l[i] = -1.0f;
        if (out_r[i] > 1.0f) out_r[i] = 1.0f; else if (out_r[i] < -1.0f) out_r[i] = -1.0f;
    }
}

// ==============================================================================
// 4. 音频总控面板控件与回调
// ==============================================================================

static FILTER_ITEM_FOLDER g_am_sounds_dir(L"音效库文件夹", L"");
static FILTER_ITEM_FILE   g_am_wav_out(L"自定义WAV导出路径(留空自动按工程名)", L"", L"WAV Audio (*.wav)\0*.wav\0");
static FILTER_ITEM_TRACK  g_am_master_vol(L"总控音量(%)", 100.0, 0.0, 200.0, 1.0);
static FILTER_ITEM_CHECK  g_am_console_chk(L"自动弹出彩色诊断日志窗", false);

static void cb_am_export_wav(EDIT_SECTION* edit) {
    export_wav_and_script(edit);
}

static void cb_am_toggle_log_window(EDIT_SECTION* edit) {
    if (edit) run_project_health_check(edit);
    toggle_or_show_log_window(2);
}

static void cb_am_reload_cache(EDIT_SECTION* edit) {
    clear_sound_cache();
    reset_audio_master_schedule();
    clear_visual_timeline_cache();
    types_log(LogLevel::OK, L"音画内存缓存已清空，下次播放将重新读取磁盘音频文件并重新体检剧本语法！", true);
}

static void cb_am_open_html_editor(EDIT_SECTION* edit) {
    std::vector<std::wstring> candidates;
    {
        std::lock_guard<std::mutex> lk(g_env_mutex);
        if (!g_cfg_html_path.empty()) candidates.push_back(g_cfg_html_path);
        if (!g_plugin_dir.empty()) {
            candidates.push_back(g_plugin_dir + L"\\TypeS_Rehearsal.html");
            std::wstring up = get_parent_dir(g_plugin_dir);
            if (!up.empty()) {
                candidates.push_back(up + L"\\TypeS_Rehearsal.html");
            }
        }
        if (!g_current_aup2_path.empty()) {
            std::wstring pdir = get_parent_dir(g_current_aup2_path);
            if (!pdir.empty()) {
                candidates.push_back(pdir + L"\\TypeS_Rehearsal.html");
            }
        }
    }

    for (const auto& p : candidates) {
        if (file_exists_w(p)) {
            {
                std::lock_guard<std::mutex> lk(g_env_mutex);
                g_cfg_html_path = p;
                save_studio_config();
            }
            ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
    }
    types_log(LogLevel::WARN, L"未找到 TypeS_Rehearsal.html！请将其放在插件同目录或工程同目录下。", true);
}

static FILTER_ITEM_BUTTON g_am_btn_export(L"💾 导出独立 WAV 与剧本帧表", cb_am_export_wav);
static FILTER_ITEM_BUTTON g_am_btn_logwin(L"🖥 显示/隐藏 诊断日志窗", cb_am_toggle_log_window);
static FILTER_ITEM_BUTTON g_am_btn_reload(L"🔄 重新加载音效缓存", cb_am_reload_cache);
static FILTER_ITEM_BUTTON g_am_btn_html(L"🎭 打开 HTML 排练编辑器", cb_am_open_html_editor);

void* g_audio_master_items[] = {
    &g_am_sounds_dir,
    &g_am_wav_out,
    &g_am_master_vol,
    &g_am_console_chk,
    &g_am_btn_export,
    &g_am_btn_logwin,
    &g_am_btn_reload,
    &g_am_btn_html,
    nullptr
};

// ==============================================================================
// 5. 对外核心接口实现
// ==============================================================================

void reset_audio_master_schedule() {
    std::lock_guard<std::mutex> lk(g_sched_mutex);
    g_master_sched.signature = 0;
    g_last_health_sig = 0;
}

void run_project_health_check(EDIT_SECTION* edit) {
    if (!edit) return;
    int sample_rate = (edit->info && edit->info->sample_rate > 0) ? edit->info->sample_rate : 48000;
    double fps = 30.0;
    if (edit->info && edit->info->rate > 0) {
        fps = (edit->info->scale > 0) ? ((double)edit->info->rate / (double)edit->info->scale) : (double)edit->info->rate;
    }
    int64_t scene_max_smp = 0;
    if (edit->info && edit->info->frame_max > 0) {
        scene_max_smp = (int64_t)(((double)(edit->info->frame_max + 1) / fps) * sample_rate);
    }
    std::wstring sdir = resolve_sounds_dir(g_am_sounds_dir.value);
    std::lock_guard<std::mutex> lk(g_sched_mutex);
    rebuild_or_update_schedule(edit, sample_rate, fps, scene_max_smp, sdir, false);
}

bool func_proc_audio_master(FILTER_PROC_AUDIO* audio) {
    if (!audio || !audio->object || !audio->scene || !audio->edit) return true;

    const int sample_rate = (audio->scene->sample_rate > 0) ? audio->scene->sample_rate : 48000;
    double fps = 30.0;
    if (audio->scene->rate > 0) {
        fps = (audio->scene->scale > 0)
            ? ((double)audio->scene->rate / (double)audio->scene->scale)
            : (double)audio->scene->rate;
    }

    const int sample_num = audio->object->sample_num;
    if (sample_num <= 0) return true;

    int64_t obj_start_scene_smp = (int64_t)std::llround(((double)audio->object->frame_s / fps) * sample_rate);
    int64_t global_sample_start = obj_start_scene_smp + audio->object->sample_index;
    int64_t horizon_samples     = obj_start_scene_smp + audio->object->sample_total;

    std::wstring sdir = resolve_sounds_dir(g_am_sounds_dir.value);
    float master_gain = (float)(g_am_master_vol.value / 100.0);

    thread_local std::vector<float> buf_l, buf_r;
    if ((int)buf_l.size() < sample_num) {
        buf_l.resize(sample_num);
        buf_r.resize(sample_num);
    }

    {
        std::lock_guard<std::mutex> lk(g_sched_mutex);
        rebuild_or_update_schedule(audio->edit, sample_rate, fps, horizon_samples, sdir, g_am_console_chk.value);
        mix_audio_range(g_master_sched, global_sample_start, sample_num, buf_l.data(), buf_r.data(), master_gain);
    }

    audio->set_sample_data(buf_l.data(), 0);
    if (audio->object->channel_num >= 2) {
        audio->set_sample_data(buf_r.data(), 1);
    }
    return true;
}

void export_wav_and_script(EDIT_SECTION* edit) {
    ensure_log_window_created();
    if (!edit) return;

    if (g_edit_handle && edit->get_project_file) {
        PROJECT_FILE* pf = edit->get_project_file(g_edit_handle);
        if (pf && pf->get_project_file_path) {
            LPCWSTR pp = pf->get_project_file_path();
            std::lock_guard<std::mutex> lk(g_env_mutex);
            if (pp && pp[0] != L'\0') {
                g_current_aup2_path = pp;
                g_last_valid_project_dir = get_parent_dir(pp);
            } else {
                g_current_aup2_path.clear();
            }
        }
    }

    int sample_rate = (edit->info && edit->info->sample_rate > 0) ? edit->info->sample_rate : 48000;
    double fps = 30.0;
    if (edit->info && edit->info->rate > 0) {
        fps = (edit->info->scale > 0) ? ((double)edit->info->rate / (double)edit->info->scale) : (double)edit->info->rate;
    }
    int64_t scene_max_smp = 0;
    if (edit->info && edit->info->frame_max > 0) {
        scene_max_smp = (int64_t)(((double)(edit->info->frame_max + 1) / fps) * sample_rate);
    }

    std::wstring sdir = resolve_sounds_dir(g_am_sounds_dir.value);
    float master_gain = (float)(g_am_master_vol.value / 100.0);

    std::wstring wav_path;
    if (g_am_wav_out.value && g_am_wav_out.value[0] != L'\0') {
        wav_path = g_am_wav_out.value;
    } else {
        std::lock_guard<std::mutex> lk(g_env_mutex);
        if (!g_current_aup2_path.empty()) {
            std::wstring dir  = get_parent_dir(g_current_aup2_path);
            std::wstring stem = get_stem_name(g_current_aup2_path);
            wav_path = dir + L"\\" + stem + L"_voices.wav";
        } else {
            std::wstring fallback_dir = !g_last_valid_project_dir.empty() ? g_last_valid_project_dir : g_plugin_dir;
            wav_path = (fallback_dir.empty() ? L"" : (fallback_dir + L"\\")) + L"未命名工程_voices.wav";
        }
    }

    if (file_exists_w(wav_path)) {
        HWND hwndHost = (g_edit_handle && g_edit_handle->get_host_app_window) ? g_edit_handle->get_host_app_window() : nullptr;
        std::wstring prompt = L"目标音频文件已存在：\n\n" + wav_path + L"\n\n是否覆盖该文件？";
        int ret = MessageBoxW(hwndHost, prompt.c_str(), L"TypeS_Studio 导出重名确认", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1);
        if (ret != IDYES) {
            types_log(LogLevel::INFO, L"已取消覆盖导出: " + wav_path, true);
            return;
        }
    }

    std::wstring parent_d = get_parent_dir(wav_path);
    std::wstring txt_path = (parent_d.empty() ? L"" : (parent_d + L"\\")) + get_stem_name(wav_path) + L"_script.txt";

    std::lock_guard<std::mutex> lk(g_sched_mutex);
    g_master_sched.signature = 0;
    g_last_health_sig = 0;
    rebuild_or_update_schedule(edit, sample_rate, fps, scene_max_smp, sdir, true);

    int64_t total_samples = g_master_sched.max_end_sample;
    if (total_samples <= 0) {
        types_log(LogLevel::WARN, L"当前打开的工程中未检测到任何未隐藏的 TypeS 剧本，取消导出。", true);
        return;
    }

    // 标准 32 位 RIFF/WAVE 最大容量安全钳制 (约 4GB / 4 字节每采样帧)
    const int64_t kMaxWavSamples = (0xFFFFFFFFLL - 44LL) / 4LL;
    if (total_samples > kMaxWavSamples) {
        types_log(LogLevel::WARN, L"导出音频总长度超过标准 WAV 4GB 上限，已自动钳制到最大安全长度！", true);
        total_samples = kMaxWavSamples;
    }

    {
        HANDLE hTxt = CreateFileW(txt_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hTxt != INVALID_HANDLE_VALUE) {
            DWORD wr = 0;
            WriteFile(hTxt, g_master_sched.exported_script_report.data(), (DWORD)g_master_sched.exported_script_report.size(), &wr, nullptr);
            CloseHandle(hTxt);
        }
    }

    HANDLE hWav = CreateFileW(wav_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hWav == INVALID_HANDLE_VALUE) {
        types_log(LogLevel::ERR, L"无法写入 WAV 文件 (可能正被其他软件锁定): " + wav_path, true);
        return;
    }

    uint32_t data_bytes = (uint32_t)(total_samples * 4);
    uint32_t riff_size  = 36 + data_bytes;
    uint8_t header[44];
    std::memcpy(header + 0,  "RIFF", 4);
    uint32_t u32 = riff_size;        std::memcpy(header + 4,  &u32, 4);
    std::memcpy(header + 8,  "WAVEfmt ", 8);
    u32 = 16;                        std::memcpy(header + 16, &u32, 4);
    uint16_t u16 = 1;                std::memcpy(header + 20, &u16, 2);
    u16 = 2;                         std::memcpy(header + 22, &u16, 2);
    u32 = (uint32_t)sample_rate;     std::memcpy(header + 24, &u32, 4);
    u32 = (uint32_t)sample_rate * 4; std::memcpy(header + 28, &u32, 4);
    u16 = 4;                         std::memcpy(header + 32, &u16, 2);
    u16 = 16;                        std::memcpy(header + 34, &u16, 2);
    std::memcpy(header + 36, "data", 4);
    u32 = data_bytes;                std::memcpy(header + 40, &u32, 4);

    DWORD wr = 0;
    WriteFile(hWav, header, 44, &wr, nullptr);

    constexpr int CHUNK = 16384;
    std::vector<float> fl(CHUNK), fr(CHUNK);
    std::vector<int16_t> pcm16(CHUNK * 2);

    int64_t cur = 0;
    while (cur < total_samples) {
        int n = (int)std::min<int64_t>(CHUNK, total_samples - cur);
        mix_audio_range(g_master_sched, cur, n, fl.data(), fr.data(), master_gain);
        for (int i = 0; i < n; ++i) {
            pcm16[i * 2]     = (int16_t)std::max(-32768.0f, std::min(32767.0f, std::round(fl[i] * 32767.0f)));
            pcm16[i * 2 + 1] = (int16_t)std::max(-32768.0f, std::min(32767.0f, std::round(fr[i] * 32767.0f)));
        }
        WriteFile(hWav, pcm16.data(), (DWORD)(n * 4), &wr, nullptr);
        cur += n;
    }
    CloseHandle(hWav);

    double dur_sec = (double)total_samples / (double)sample_rate;
    types_log(LogLevel::OK, L"独立 WAV 导出成功！时长: " + std::to_wstring(dur_sec) + L"s -> " + wav_path, true);
    types_log(LogLevel::OK, L"剧本出场帧核对表已同步 -> " + txt_path);
}
