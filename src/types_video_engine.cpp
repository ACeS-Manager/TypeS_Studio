#include "../include/types_video_engine.h"
#include "../include/types_common.h"
#include "../include/types_parser.h"
#include "../include/types_log_window.h"
#include <unordered_map>
#include <mutex>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <shellapi.h>

// ==============================================================================
// 1. 跨语言文本属性动态探测机制
// ==============================================================================

struct TextEffectFieldMap {
    bool probed = false;
    std::wstring effect_name;
    std::wstring text_item;
    std::wstring speed_item;
    std::wstring per_char_item;
    std::wstring base_color_item;
    std::wstring edge_color_item;
};

static std::mutex g_lang_mutex;
static std::unordered_map<std::wstring, TextEffectFieldMap> g_effect_field_cache;

struct EnumItemCtx {
    std::vector<std::wstring> texts;
    std::vector<std::wstring> numbers;
    std::vector<std::wstring> checks;
    std::vector<std::wstring> colors;
};

static void cb_enum_effect_item(void* param, LPCWSTR name, int type) {
    if (!param || !name) return;
    auto* ctx = static_cast<EnumItemCtx*>(param);
    if (type == EDIT_HANDLE::EFFECT_ITEM_TYPE_TEXT) {
        ctx->texts.emplace_back(name);
    } else if (type == EDIT_HANDLE::EFFECT_ITEM_TYPE_NUMBER) {
        ctx->numbers.emplace_back(name);
    } else if (type == EDIT_HANDLE::EFFECT_ITEM_TYPE_CHECK) {
        ctx->checks.emplace_back(name);
    } else if (type == EDIT_HANDLE::EFFECT_ITEM_TYPE_COLOR) {
        ctx->colors.emplace_back(name);
    }
}

static const TextEffectFieldMap* get_or_probe_text_effect_map(LPCWSTR effect_name) {
    if (!effect_name || !effect_name[0]) return nullptr;
    std::lock_guard<std::mutex> lk(g_lang_mutex);
    auto& fm = g_effect_field_cache[effect_name];
    if (fm.probed) return &fm;

    fm.probed = true;
    fm.effect_name = effect_name;

    if (g_edit_handle && g_edit_handle->enum_effect_item) {
        EnumItemCtx ctx;
        if (g_edit_handle->enum_effect_item(effect_name, &ctx, cb_enum_effect_item)) {
            if (!ctx.texts.empty()) fm.text_item = ctx.texts[0];
            if (ctx.numbers.size() >= 4) fm.speed_item = ctx.numbers[3];
            for (const auto& ck : ctx.checks) {
                if (ck != L"B" && ck != L"I" && ck != L"Bold" && ck != L"Italic") {
                    fm.per_char_item = ck;
                    break;
                }
            }
            if (ctx.colors.size() >= 1) fm.base_color_item = ctx.colors[0];
            if (ctx.colors.size() >= 2) fm.edge_color_item = ctx.colors[1];
        }
    }
    return &fm;
}

static inline int hex_nibble_fast(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parse_hex6_rgb(const char* s, uint8_t& r, uint8_t& g, uint8_t& b) {
    if (!s) return false;
    while (*s == ' ' || *s == '#') ++s;
    if (std::strlen(s) < 6) return false;
    int h0 = hex_nibble_fast(s[0]), h1 = hex_nibble_fast(s[1]);
    int h2 = hex_nibble_fast(s[2]), h3 = hex_nibble_fast(s[3]);
    int h4 = hex_nibble_fast(s[4]), h5 = hex_nibble_fast(s[5]);
    if (h0 < 0 || h1 < 0 || h2 < 0 || h3 < 0 || h4 < 0 || h5 < 0) return false;
    r = (uint8_t)((h0 << 4) | h1);
    g = (uint8_t)((h2 << 4) | h3);
    b = (uint8_t)((h4 << 4) | h5);
    return true;
}

ObjectTextInspect inspect_text_object(EDIT_SECTION* edit, OBJECT_HANDLE obj, bool check_health, bool read_colors) {
    ObjectTextInspect res;
    if (!edit || !obj) return res;

    EFFECT_HANDLE eff0 = edit->find_effect ? edit->find_effect(obj, nullptr) : nullptr;
    if (eff0 && edit->get_effect_name && edit->get_effect_item_value) {
        LPCWSTR eff_name = edit->get_effect_name(eff0);
        const TextEffectFieldMap* fm = get_or_probe_text_effect_map(eff_name);

        LPCSTR val = nullptr;
        if (fm && !fm->text_item.empty()) {
            val = edit->get_effect_item_value(eff0, fm->text_item.c_str());
        }
        if (!val) {
            static const LPCWSTR kTextKeys[] = { L"テキスト", L"文本", L"文字", L"Text", L"text" };
            for (LPCWSTR k : kTextKeys) {
                val = edit->get_effect_item_value(eff0, k);
                if (val) break;
            }
        }

        if (val) {
            res.is_text_obj = true;
            res.raw_text = val;

            if (read_colors) {
                LPCSTR bc_val = nullptr;
                if (fm && !fm->base_color_item.empty()) bc_val = edit->get_effect_item_value(eff0, fm->base_color_item.c_str());
                if (!bc_val) {
                    static const LPCWSTR kBaseColKeys[] = { L"文字色", L"文本颜色", L"字体颜色", L"Text color", L"Color" };
                    for (LPCWSTR k : kBaseColKeys) { bc_val = edit->get_effect_item_value(eff0, k); if (bc_val) break; }
                }
                if (bc_val) parse_hex6_rgb(bc_val, res.base_r, res.base_g, res.base_b);

                LPCSTR ec_val = nullptr;
                if (fm && !fm->edge_color_item.empty()) ec_val = edit->get_effect_item_value(eff0, fm->edge_color_item.c_str());
                if (!ec_val) {
                    static const LPCWSTR kEdgeColKeys[] = { L"影・縁色", L"阴影/描边颜色", L"描边颜色", L"Shadow/Edge color", L"Outline color" };
                    for (LPCWSTR k : kEdgeColKeys) { ec_val = edit->get_effect_item_value(eff0, k); if (ec_val) break; }
                }
                if (ec_val) parse_hex6_rgb(ec_val, res.edge_r, res.edge_g, res.edge_b);
            }

            if (check_health) {
                LPCSTR pc_val = nullptr;
                if (fm && !fm->per_char_item.empty()) pc_val = edit->get_effect_item_value(eff0, fm->per_char_item.c_str());
                if (!pc_val) {
                    static const LPCWSTR kPerCharKeys[] = {
                        L"文字毎に個別オブジェクト", L"每字独立对象", L"按字符分割为独立对象",
                        L"每个字符作为独立对象", L"Individual objects"
                    };
                    for (LPCWSTR k : kPerCharKeys) { pc_val = edit->get_effect_item_value(eff0, k); if (pc_val) break; }
                }
                if (pc_val) res.per_char_enabled = (std::atoi(pc_val) != 0);

                LPCSTR sp_val = nullptr;
                if (fm && !fm->speed_item.empty()) sp_val = edit->get_effect_item_value(eff0, fm->speed_item.c_str());
                if (!sp_val) {
                    static const LPCWSTR kSpeedKeys[] = { L"表示速度", L"显示速度", L"顯示速度", L"Display speed" };
                    for (LPCWSTR k : kSpeedKeys) { sp_val = edit->get_effect_item_value(eff0, k); if (sp_val) break; }
                }
                if (sp_val) res.display_speed = std::atof(sp_val);
            }
        }
    } else if (edit->get_object_item_value) {
        static const LPCWSTR kEffNames[] = { L"テキスト", L"文本", L"Text" };
        for (LPCWSTR en : kEffNames) {
            for (LPCWSTR ik : kEffNames) {
                LPCSTR v = edit->get_object_item_value(obj, en, ik);
                if (v) { res.is_text_obj = true; res.raw_text = v; break; }
            }
            if (res.is_text_obj) break;
        }
    }

    if (res.is_text_obj && check_health && edit->find_effect) {
        EFFECT_HANDLE tw = edit->find_effect(obj, L"打字机 (TypeS_Typewriter)");
        if (tw) {
            res.has_typewriter_filter = edit->get_effect_enable ? edit->get_effect_enable(tw) : true;
        }
    }
    return res;
}

// ==============================================================================
// 2. 双通道保描边解混上色算法
// ==============================================================================

static void recolor_glyph_preserve_outline(
    PIXEL_RGBA* buf, size_t total_px,
    uint8_t base_r, uint8_t base_g, uint8_t base_b,
    uint8_t edge_r, uint8_t edge_g, uint8_t edge_b,
    uint8_t tgt_r,  uint8_t tgt_g,  uint8_t tgt_b
) {
    if (base_r == tgt_r && base_g == tgt_g && base_b == tgt_b) return;

    const float br = (float)base_r, bg = (float)base_g, bb = (float)base_b;
    const float er = (float)edge_r, eg = (float)edge_g, eb = (float)edge_b;
    const float tr = (float)tgt_r,  tg = (float)tgt_g,  tb = (float)tgt_b;

    const float vr = br - er;
    const float vg = bg - eg;
    const float vb = bb - eb;
    const float v_len2 = vr * vr + vg * vg + vb * vb;

    const float dr = tr - br;
    const float dg = tg - bg;
    const float db = tb - bb;

    if (v_len2 > 144.0f) {
        const float inv_len2 = 1.0f / v_len2;
        for (size_t i = 0; i < total_px; ++i) {
            PIXEL_RGBA& p = buf[i];
            if (p.a == 0) continue;

            float pr = (float)p.r;
            float pg = (float)p.g;
            float pb = (float)p.b;

            float t = ((pr - er) * vr + (pg - eg) * vg + (pb - eb) * vb) * inv_len2;
            if (t <= 0.0f) continue;
            if (t > 1.0f) t = 1.0f;

            int nr = (int)std::lround(pr + t * dr);
            int ng = (int)std::lround(pg + t * dg);
            int nb = (int)std::lround(pb + t * db);
            p.r = (uint8_t)std::clamp(nr, 0, 255);
            p.g = (uint8_t)std::clamp(ng, 0, 255);
            p.b = (uint8_t)std::clamp(nb, 0, 255);
        }
    } else {
        for (size_t i = 0; i < total_px; ++i) {
            PIXEL_RGBA& p = buf[i];
            if (p.a == 0) continue;
            p.r = tgt_r;
            p.g = tgt_g;
            p.b = tgt_b;
        }
    }
}

static inline float hash_signed_float(uint32_t seed) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return ((float)(seed & 0xFFFF) / 32767.5f) - 1.0f;
}

// ==============================================================================
// 3. 打字机视觉时间轴构造与状态求值
// ==============================================================================

static std::mutex g_vis_cache_mutex;
static std::unordered_map<int64_t, ParsedVisualTimeline> g_vis_cache;

void clear_visual_timeline_cache() {
    std::lock_guard<std::mutex> lk(g_vis_cache_mutex);
    g_vis_cache.clear();
}

static void build_visual_timeline(const char* raw_utf8, double fps, ParsedVisualTimeline& out) {
    out.raw_text = raw_utf8 ? raw_utf8 : "";
    out.fps = fps;
    out.chars_non_ws.clear();
    out.chars_with_space.clear();
    out.chars_all.clear();
    out.impacts.clear();

    std::string text = sanitize_raw_text(raw_utf8);
    double current_step_ms = DEFAULT_TBS;
    double rel_ms = 0.0;

    bool cur_shaking = false;
    float cur_shake_amp = 2.5f;
    std::vector<size_t> open_non_ws, open_space, open_all;

    bool cur_override_col = false;
    uint8_t cur_r = 255, cur_g = 255, cur_b = 255;

    size_t pos = 0;
    while (pos < text.size()) {
        if (pos + 2 < text.size() && text[pos] == '[' && text[pos + 1] == '#') {
            size_t next_pos = pos;
            std::string inner;
            if (parse_bracket_tag(text, pos, next_pos, inner)) {
                std::string cmd, param;
                split_cmd_head_param(inner, cmd, param);
                int now_frame = bankers_round((rel_ms / 1000.0) * fps);

                if (cmd == "cps" || cmd == "speed") {
                    double v = std::atof(param.c_str());
                    if (v > 0.0) current_step_ms = 1000.0 / v;
                } else if (cmd == "tbs") {
                    double v = std::atof(param.c_str());
                    if (v > 0.0) current_step_ms = v;
                } else if (cmd == "p" || cmd == "pause") {
                    double v = std::atof(param.c_str());
                    if (v > 0.0) rel_ms += v;
                } else if (cmd == "c") {
                    parse_types_color(param, cur_override_col, cur_r, cur_g, cur_b);
                } else if (cmd == "s" || cmd == "impact") {
                    double dur_ms = 280.0;
                    float amp = 6.0f;
                    auto parts = split_ws(param);
                    if (parts.size() >= 1) { double d = std::atof(parts[0].c_str()); if (d > 0) dur_ms = d; }
                    if (parts.size() >= 2) { float a = (float)std::atof(parts[1].c_str()); if (a > 0) amp = a; }
                    int dur_frames = std::max(1, bankers_round((dur_ms / 1000.0) * fps));
                    out.impacts.push_back({ now_frame, now_frame + dur_frames, amp });
                } else if (cmd == "shake-start") {
                    cur_shaking = true;
                    cur_shake_amp = 2.5f;
                    if (!param.empty()) {
                        float a = (float)std::atof(param.c_str());
                        if (a > 0.0f) cur_shake_amp = a;
                    }
                } else if (cmd == "shake-end" || cmd == "shake-stop") {
                    cur_shaking = false;
                    for (size_t idx : open_non_ws) out.chars_non_ws[idx].shake_end_frame = now_frame;
                    for (size_t idx : open_space)  out.chars_with_space[idx].shake_end_frame = now_frame;
                    for (size_t idx : open_all)    out.chars_all[idx].shake_end_frame = now_frame;
                    open_non_ws.clear();
                    open_space.clear();
                    open_all.clear();
                }
            }
            pos = next_pos;
            continue;
        }

        if (text[pos] == '#') {
            size_t j = pos + 1;
            while (j < text.size() && text[j] != ']' && text[j] != '\n' && text[j] != '\r' &&
                   !(j + 1 < text.size() && text[j] == '[' && text[j + 1] == '#')) {
                ++j;
            }
            if (j < text.size() && text[j] == ']') {
                std::string cmd, param;
                split_cmd_head_param(text.substr(pos + 1, j - (pos + 1)), cmd, param);
                if (is_known_types_cmd(cmd)) {
                    pos = j + 1;
                    continue;
                }
            }
        }

        uint32_t cp = next_utf8_codepoint(text, pos);
        int cur_appear_frame = bankers_round((rel_ms / 1000.0) * fps);
        CharVisualState st{
            cur_appear_frame, cur_shaking, cur_shake_amp, 2147483647,
            cur_override_col, cur_r, cur_g, cur_b
        };

        if (is_zero_time_char(cp)) {
            if (cp == ' ' || cp == '\t') {
                if (cur_shaking) open_space.push_back(out.chars_with_space.size());
                out.chars_with_space.push_back(st);
            }
            if (cp != '\r') {
                if (cur_shaking) open_all.push_back(out.chars_all.size());
                out.chars_all.push_back(st);
            }
            continue;
        }

        if (cur_shaking) {
            open_non_ws.push_back(out.chars_non_ws.size());
            open_space.push_back(out.chars_with_space.size());
            open_all.push_back(out.chars_all.size());
        }
        out.chars_non_ws.push_back(st);
        out.chars_with_space.push_back(st);
        out.chars_all.push_back(st);

        rel_ms += current_step_ms + get_punct_extra_ms(cp);
    }
}

// ==============================================================================
// 4. UI 控件与滤镜主逻辑
// ==============================================================================

static FILTER_ITEM_SELECT::ITEM g_index_mode_list[] = {
    { L"自动对齐 (推荐)", 0 },
    { L"跳过空白与换行 (标准)", 1 },
    { L"空格占序号 / 换行不占", 2 },
    { L"空白与换行均占序号", 3 },
    { nullptr, 0 }
};

static void cb_tw_toggle_log_window(EDIT_SECTION* edit) {
    toggle_or_show_log_window(2);
}

static void cb_tw_open_html_editor(EDIT_SECTION* edit) {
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

static FILTER_ITEM_SELECT g_tw_item_mode(L"序号对齐模式", 0, g_index_mode_list);
static FILTER_ITEM_TRACK  g_tw_item_offset(L"帧偏移微调", 0.0, -60.0, 60.0, 1.0);
static FILTER_ITEM_TRACK  g_tw_item_shake_scale(L"震动幅度倍率", 100.0, 0.0, 300.0, 1.0);
static FILTER_ITEM_BUTTON g_tw_btn_logwin(L"🖥 显示/隐藏 诊断日志窗", cb_tw_toggle_log_window);
static FILTER_ITEM_BUTTON g_tw_btn_html(L"🎭 打开 HTML 排练编辑器", cb_tw_open_html_editor);

void* g_typewriter_items[] = {
    &g_tw_item_mode,
    &g_tw_item_offset,
    &g_tw_item_shake_scale,
    &g_tw_btn_logwin,
    &g_tw_btn_html,
    nullptr
};

bool func_proc_typewriter_video(FILTER_PROC_VIDEO* video) {
    if (!video || !video->object || !video->scene || !video->edit || !video->param) return true;

    const int char_idx     = video->object->index;
    const int total_num    = video->object->num;
    const int cur_frame    = video->object->frame;
    const int frame_offset = static_cast<int>(std::llround(g_tw_item_offset.value));
    const int mode         = g_tw_item_mode.value;
    const float shake_mul  = static_cast<float>(g_tw_item_shake_scale.value / 100.0);

    double fps = 30.0;
    if (video->scene->rate > 0) {
        fps = (video->scene->scale > 0)
            ? ((double)video->scene->rate / (double)video->scene->scale)
            : (double)video->scene->rate;
    }

    ObjectTextInspect insp = inspect_text_object(video->edit, video->object->handle, false, true);
    if (!insp.is_text_obj || insp.raw_text.empty()) return true;

    CharVisualState char_state;
    bool has_target = false;
    float impact_dx = 0.0f, impact_dy = 0.0f;

    {
        std::lock_guard<std::mutex> lk(g_vis_cache_mutex);
        if (g_vis_cache.size() > 512) g_vis_cache.clear();

        ParsedVisualTimeline& tl = g_vis_cache[video->object->id];
        if (std::abs(tl.fps - fps) > 1e-6 || tl.raw_text != insp.raw_text) {
            build_visual_timeline(insp.raw_text.c_str(), fps, tl);
        }

        const std::vector<CharVisualState>* active_vec = &tl.chars_non_ws;
        if (mode == 0 && total_num > 0) {
            if ((int)tl.chars_non_ws.size() == total_num) active_vec = &tl.chars_non_ws;
            else if ((int)tl.chars_with_space.size() == total_num) active_vec = &tl.chars_with_space;
            else if ((int)tl.chars_all.size() == total_num) active_vec = &tl.chars_all;
        } else if (mode == 2) {
            active_vec = &tl.chars_with_space;
        } else if (mode == 3) {
            active_vec = &tl.chars_all;
        }

        if (char_idx >= 0 && char_idx < (int)active_vec->size()) {
            char_state = (*active_vec)[char_idx];
            char_state.appear_frame += frame_offset;
            if (char_state.shake_end_frame < 2000000000) char_state.shake_end_frame += frame_offset;
            has_target = true;
        }

        if (shake_mul > 0.001f) {
            int tick = (int)((cur_frame / fps) * 60.0);
            for (const auto& imp : tl.impacts) {
                int s_f = imp.start_frame + frame_offset;
                int e_f = imp.end_frame + frame_offset;
                if (cur_frame >= s_f && cur_frame < e_f && e_f > s_f) {
                    float decay = 1.0f - (float)(cur_frame - s_f) / (float)(e_f - s_f);
                    float amp = imp.amp_px * decay * shake_mul;
                    impact_dx += hash_signed_float((uint32_t)(tick * 2654435761u + 17u)) * amp;
                    impact_dy += hash_signed_float((uint32_t)(tick * 2246822519u + 97u)) * amp;
                }
            }
        }
    }

    if (has_target && cur_frame < char_state.appear_frame) {
        video->param->alpha = 0.0f;
        return true;
    }

    if (has_target && char_state.override_color &&
        !(insp.base_r == char_state.col_r && insp.base_g == char_state.col_g && insp.base_b == char_state.col_b)) {
        const int w = video->object->width;
        const int h = video->object->height;
        if (w > 0 && h > 0 && video->get_image_data && video->set_image_data) {
            thread_local std::vector<PIXEL_RGBA> pix_buf;
            size_t total_px = (size_t)w * (size_t)h;
            if (pix_buf.size() < total_px) pix_buf.resize(total_px);

            video->get_image_data(pix_buf.data());
            recolor_glyph_preserve_outline(
                pix_buf.data(), total_px,
                insp.base_r, insp.base_g, insp.base_b,
                insp.edge_r, insp.edge_g, insp.edge_b,
                char_state.col_r, char_state.col_g, char_state.col_b
            );
            video->set_image_data(pix_buf.data(), w, h);
        }
    }

    float dx = impact_dx;
    float dy = impact_dy;
    if (has_target && char_state.shake_enabled && cur_frame < char_state.shake_end_frame && shake_mul > 0.001f) {
        int tick = (int)((cur_frame / fps) * 45.0);
        float amp = char_state.shake_amp_px * shake_mul;
        dx += hash_signed_float((uint32_t)(tick * 747796405u + char_idx * 2891336453u + 1u)) * amp;
        dy += hash_signed_float((uint32_t)(tick * 1664525u   + char_idx * 1013904223u + 2u)) * amp;
    }

    video->param->x += dx;
    video->param->y += dy;
    return true;
}
