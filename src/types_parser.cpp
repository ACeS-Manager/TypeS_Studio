#include "../include/types_parser.h"
#include "../include/types_common.h"
#include <cmath>
#include <cctype>
#include <cstring>
#include <algorithm>

int bankers_round(double x) {
    double fl = std::floor(x);
    double diff = x - fl;
    const double eps = 1e-12;
    if (diff < 0.5 - eps) return static_cast<int>(fl);
    if (diff > 0.5 + eps) return static_cast<int>(fl) + 1;
    long long i = static_cast<long long>(fl);
    return (i % 2 == 0) ? static_cast<int>(i) : static_cast<int>(i + 1);
}

double get_punct_extra_ms(uint32_t cp) {
    switch (cp) {
        case 0xFF0C: case 0x002C: return 100.0; // ， ,
        case 0x3001:              return 80.0;  // 、
        case 0x3002: case 0x002E:               // 。 .
        case 0xFF01: case 0x0021:               // ！ !
        case 0xFF1F: case 0x003F: return 260.0; // ？ ?
        case 0x2026:              return 320.0; // …
        case 0x2014:              return 220.0; // —
        case 0xFF5E: case 0x007E: return 100.0; // ～ ~
        case 0xFF1B: case 0x003B: return 150.0; // ； ;
        case 0xFF1A: case 0x003A: return 120.0; // ： :
        default:                  return 0.0;
    }
}

bool is_zero_time_char(uint32_t cp) {
    return (cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n');
}

bool is_silent_char(uint32_t cp) {
    if (is_zero_time_char(cp)) return true;
    switch (cp) {
        case 0xFF0C: case 0x3002: case 0xFF01: case 0xFF1F: case 0x3001:
        case 0xFF1B: case 0xFF1A: case 0x201C: case 0x201D: case 0x2018:
        case 0x2019: case 0xFF08: case 0xFF09: case 0x300A: case 0x300B:
        case 0x3010: case 0x3011: case 0x2026: case 0x2014: case 0xFF5E:
        case 0x00B7:
        case '!': case '?': case ',': case '.': case ':': case ';':
        case '"': case '\'': case '(': case ')': case '[': case ']':
        case '{': case '}': case '-': case '_': case '`': case '*':
        case '~': case '/': case '\\': case '<': case '>':
            return true;
        default:
            return false;
    }
}

uint32_t next_utf8_codepoint(const std::string& s, size_t& pos) {
    unsigned char b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80) { pos += 1; return b0; }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.size()) {
        uint32_t cp = ((b0 & 0x1F) << 6) | (static_cast<unsigned char>(s[pos + 1]) & 0x3F);
        pos += 2; return cp;
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.size()) {
        uint32_t cp = ((b0 & 0x0F) << 12) | ((static_cast<unsigned char>(s[pos + 1]) & 0x3F) << 6) |
                      (static_cast<unsigned char>(s[pos + 2]) & 0x3F);
        pos += 3; return cp;
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.size()) {
        uint32_t cp = ((b0 & 0x07) << 18) | ((static_cast<unsigned char>(s[pos + 1]) & 0x3F) << 12) |
                      ((static_cast<unsigned char>(s[pos + 2]) & 0x3F) << 6) | (static_cast<unsigned char>(s[pos + 3]) & 0x3F);
        pos += 4; return cp;
    }
    pos += 1;
    return b0;
}

static inline bool is_ascii_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}
static inline bool is_word_char(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    return std::isalnum(uc) || c == '_';
}
static inline bool is_hex_char(char c) {
    return std::isxdigit(static_cast<unsigned char>(c)) != 0;
}

std::string trim_str(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && is_ascii_space(s[a])) ++a;
    while (b > a && is_ascii_space(s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string normalize_loop_key(const std::string& raw_name) {
    std::string s = to_lower_ascii(trim_str(raw_name));
    static const char* kExts[] = { ".wav", ".mp3", ".ogg", ".flac", ".m4a", ".aac", ".opus", ".wma" };
    for (const char* ext : kExts) {
        size_t elen = std::strlen(ext);
        if (s.size() > elen && s.compare(s.size() - elen, elen, ext) == 0) {
            s.erase(s.size() - elen);
            break;
        }
    }
    return trim_str(s);
}

static inline int hex_nibble_fast(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parse_types_color(const std::string& raw_param, bool& out_override, uint8_t& out_r, uint8_t& out_g, uint8_t& out_b) {
    std::string p = to_lower_ascii(trim_str(raw_param));
    if (p.empty() || p == "reset" || p == "default" || p == "normal" || p == "clear") {
        out_override = false;
        return true;
    }

    std::string hex_s = (p[0] == '#') ? p.substr(1) : p;
    if (hex_s.size() == 6) {
        int h0 = hex_nibble_fast(hex_s[0]), h1 = hex_nibble_fast(hex_s[1]);
        int h2 = hex_nibble_fast(hex_s[2]), h3 = hex_nibble_fast(hex_s[3]);
        int h4 = hex_nibble_fast(hex_s[4]), h5 = hex_nibble_fast(hex_s[5]);
        if (h0 >= 0 && h1 >= 0 && h2 >= 0 && h3 >= 0 && h4 >= 0 && h5 >= 0) {
            out_r = (uint8_t)((h0 << 4) | h1);
            out_g = (uint8_t)((h2 << 4) | h3);
            out_b = (uint8_t)((h4 << 4) | h5);
            out_override = true;
            return true;
        }
    } else if (hex_s.size() == 3) {
        int h0 = hex_nibble_fast(hex_s[0]), h1 = hex_nibble_fast(hex_s[1]), h2 = hex_nibble_fast(hex_s[2]);
        if (h0 >= 0 && h1 >= 0 && h2 >= 0) {
            out_r = (uint8_t)(h0 * 17);
            out_g = (uint8_t)(h1 * 17);
            out_b = (uint8_t)(h2 * 17);
            out_override = true;
            return true;
        }
    }

    struct NamedCol { const char* name; uint8_t r, g, b; };
    static const NamedCol kNamedCols[] = {
        { "white",      255, 255, 255 },
        { "black",        0,   0,   0 },
        { "red",        231,  76,  60 },
        { "blue",        52, 152, 219 },
        { "skyblue",    135, 206, 235 },
        { "cyan",         0, 255, 255 },
        { "aqua",         0, 255, 255 },
        { "green",       46, 204, 113 },
        { "lime",         0, 255,   0 },
        { "yellow",     241, 196,  15 },
        { "gold",       255, 215,   0 },
        { "orange",     243, 156,  18 },
        { "purple",     211, 135, 255 },
        { "pink",       255, 105, 180 },
        { "gray",       170, 170, 170 },
        { "grey",       170, 170, 170 },
    };
    for (const auto& nc : kNamedCols) {
        if (p == nc.name) {
            out_r = nc.r; out_g = nc.g; out_b = nc.b;
            out_override = true;
            return true;
        }
    }
    return false;
}

std::vector<std::string> split_ws(const std::string& s) {
    std::vector<std::string> res;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && is_ascii_space(s[i])) ++i;
        if (i >= s.size()) break;
        size_t j = i;
        while (j < s.size() && !is_ascii_space(s[j])) ++j;
        res.push_back(s.substr(i, j - i));
        i = j;
    }
    return res;
}

bool is_known_types_cmd(const std::string& cmd) {
    static const char* kCmds[] = {
        "cps", "speed", "tbs", "p", "pause",
        "v", "voice", "sfx",
        "vf-start", "vf-end", "vf-stop",
        "loop-start", "loop-vol", "loop-stop", "loop-end",
        "cut-speech",
        "pan", "pan-end", "pan-stop",
        "jitter-start", "jitter-end", "jitter-stop",
        "s", "impact", "shake-start", "shake-end", "shake-stop",
        "c"
    };
    for (const char* k : kCmds) if (cmd == k) return true;
    return false;
}

void split_cmd_head_param(const std::string& raw_tag, std::string& out_cmd, std::string& out_param) {
    std::string t = trim_str(raw_tag);
    if (t.empty()) { out_cmd.clear(); out_param.clear(); return; }

    size_t sp = 0;
    while (sp < t.size() && !is_ascii_space(t[sp])) ++sp;
    if (sp < t.size()) {
        std::string head_low = to_lower_ascii(t.substr(0, sp));
        if (head_low.size() > 1 && head_low[0] == 'c' && head_low[1] == '#') {
            out_cmd = "c";
            out_param = trim_str(t.substr(1));
            return;
        }
        out_cmd   = head_low;
        out_param = trim_str(t.substr(sp + 1));
        return;
    }

    std::string t_low = to_lower_ascii(t);
    if (is_known_types_cmd(t_low)) {
        out_cmd = t_low;
        out_param.clear();
        return;
    }

    if (t_low.size() > 1 && t_low[0] == 'c' && t_low.rfind("cps", 0) != 0 && t_low.rfind("cut-speech", 0) != 0) {
        std::string cand_col = t.substr(1);
        bool dummy_ov = false; uint8_t dr = 0, dg = 0, db = 0;
        if (parse_types_color(cand_col, dummy_ov, dr, dg, db)) {
            out_cmd = "c";
            out_param = cand_col;
            return;
        }
    }

    size_t k = 0;
    while (k < t.size() && (std::isalpha((unsigned char)t[k]) || t[k] == '-')) ++k;
    if (k > 1 && t[k - 1] == '-' && k < t.size() && std::isdigit((unsigned char)t[k])) {
        std::string base_try = to_lower_ascii(t.substr(0, k - 1));
        if (is_known_types_cmd(base_try)) --k;
    }
    out_cmd   = to_lower_ascii(t.substr(0, k));
    out_param = trim_str(t.substr(k));
}

bool parse_bracket_tag(const std::string& text, size_t pos, size_t& out_next_pos, std::string& out_inner) {
    size_t j = pos + 2;
    while (j < text.size()) {
        if (text[j] == ']') {
            out_inner = text.substr(pos + 2, j - (pos + 2));
            out_next_pos = j + 1;
            return true;
        }
        if (text[j] == '\n' || text[j] == '\r') break;
        if (j + 1 < text.size() && text[j] == '[' && text[j + 1] == '#') break;
        ++j;
    }
    out_next_pos = j;
    return false;
}

static std::string unwrap_lua_block(const std::string& block) {
    std::string c = trim_str(block);
    if (c.size() >= 2 && c[0] == '-' && c[1] == '-') {
        size_t i = 2;
        while (i < c.size() && c[i] == '-') ++i;
        c.erase(0, i);
    }

    std::string out;
    out.reserve(c.size() + 16);
    size_t i = 0;
    while (i < c.size()) {
        if (i + 1 < c.size() && c[i] == '[' && c[i + 1] == '#') {
            size_t j = i + 2;
            bool closed = false;
            while (j < c.size()) {
                if (c[j] == ']') { closed = true; break; }
                if (c[j] == '\n' || c[j] == '\r') break;
                if (j + 1 < c.size() && c[j] == '[' && c[j + 1] == '#') break;
                ++j;
            }
            if (closed) {
                out.append(c, i, j - i + 1);
                i = j + 1;
            } else {
                i = j;
            }
            continue;
        }
        if (c[i] == ']') { ++i; continue; }
        if (c[i] == '#') {
            size_t j = i + 1;
            while (j < c.size() && c[j] != ']' && c[j] != '\n' && c[j] != '\r' &&
                   !(j + 1 < c.size() && c[j] == '[' && c[j + 1] == '#')) {
                ++j;
            }
            i = (j < c.size() && c[j] == ']') ? (j + 1) : j;
            continue;
        }
        if (is_word_char(c[i])) {
            size_t w_start = i;
            while (i < c.size() && is_word_char(c[i])) ++i;
            size_t w_end = i;
            size_t p = i;
            while (p < c.size() && is_ascii_space(c[p])) ++p;
            if (p < c.size() && c[p] == '=') {
                ++p;
                while (p < c.size() && is_ascii_space(c[p])) ++p;
                if (p < c.size() && (c[p] == '"' || c[p] == '\'')) ++p;
                size_t v_start = p;
                while (p < c.size() && c[p] != ';' && c[p] != '"' && c[p] != '\'') ++p;
                if (p > v_start) {
                    out += "[#" + c.substr(w_start, w_end - w_start) + " " + c.substr(v_start, p - v_start) + "]";
                    if (p < c.size() && (c[p] == '"' || c[p] == '\'')) ++p;
                    i = p;
                    continue;
                }
            }
            i = w_end;
        } else {
            ++i;
        }
    }
    return out;
}

void diagnose_script_syntax(const std::string& raw_text, const std::wstring& loc) {
    size_t pos = 0;
    int plain_bracket_depth = 0;
    bool in_lua = false;
    bool in_vf = false;
    bool warned_naked_tag = false;

    while (pos < raw_text.size()) {
        if (!in_lua && pos + 2 < raw_text.size() && raw_text[pos] == '<' && raw_text[pos + 1] == '#') {
            size_t p = pos + 2;
            while (p < raw_text.size() && is_hex_char(raw_text[p])) ++p;
            if (p < raw_text.size() && raw_text[p] == '>') {
                pos = p + 1;
                continue;
            }
        }

        if (!in_lua && pos + 1 < raw_text.size() && raw_text[pos] == '<' && raw_text[pos + 1] == '?') {
            in_lua = true;
            pos += 2;
            continue;
        }
        if (in_lua && pos + 1 < raw_text.size() && raw_text[pos] == '?' && raw_text[pos + 1] == '>') {
            in_lua = false;
            pos += 2;
            continue;
        }

        if (pos + 1 < raw_text.size() && raw_text[pos] == '[' && raw_text[pos + 1] == '#') {
            size_t j = pos + 2;
            bool closed = false;
            while (j < raw_text.size()) {
                if (raw_text[j] == ']') { closed = true; break; }
                if (raw_text[j] == '\n' || raw_text[j] == '\r') break;
                if (j + 1 < raw_text.size() && raw_text[j] == '[' && raw_text[j + 1] == '#') break;
                if (in_lua && j + 1 < raw_text.size() && raw_text[j] == '?' && raw_text[j + 1] == '>') break;
                ++j;
            }
            std::string snippet = raw_text.substr(pos, std::min<size_t>(48, j - pos));
            if (!closed) {
                types_log(LogLevel::WARN, loc + L" 语法错误 —— 指令缺少右括号 \"]\" (已自动跳过): " + utf8_to_wide(snippet));
                pos = j;
            } else {
                std::string inner_raw = raw_text.substr(pos + 2, j - (pos + 2));
                std::string cmd, param;
                split_cmd_head_param(inner_raw, cmd, param);
                if (!cmd.empty() && !is_known_types_cmd(cmd)) {
                    types_log(LogLevel::WARN, loc + L" 语法警告 —— 未知指令 [" + utf8_to_wide(cmd) + L"]: " + utf8_to_wide(snippet) + L"]");
                } else {
                    if (cmd == "vf-start") {
                        in_vf = true;
                    } else if (cmd == "vf-end" || cmd == "vf-stop") {
                        in_vf = false;
                    } else if (cmd == "v" && in_vf) {
                        types_log(LogLevel::WARN, loc + L" 语法警告 —— 在 [vf-start] 音量渐变未闭合区间内混用了固定音量 [#" +
                               utf8_to_wide(inner_raw) + L"]，已自动无视该固定音量！");
                    }

                    if (!in_lua && !warned_naked_tag) {
                        warned_naked_tag = true;
                        types_log(LogLevel::WARN, loc + L" 发现未包裹在 <?...?> 内的裸写指令 " + utf8_to_wide(snippet) + L"]，请套上 <?...?> 以免指令文字印在画面上！");
                    }
                }
                pos = j + 1;
            }
            continue;
        }

        if (!in_lua && raw_text[pos] == '[') {
            ++plain_bracket_depth;
            ++pos;
            continue;
        }

        if (raw_text[pos] == ']') {
            if (in_lua || plain_bracket_depth == 0) {
                size_t ctx_start = (pos > 20) ? (pos - 20) : 0;
                std::string ctx = raw_text.substr(ctx_start, std::min<size_t>(40, raw_text.size() - ctx_start));
                types_log(LogLevel::WARN, loc + L" 语法错误 —— 发现多余的右括号 \"]\" (附近: " + utf8_to_wide(ctx) + L")");
            } else {
                --plain_bracket_depth;
            }
            ++pos;
            continue;
        }

        if (raw_text[pos] == '#') {
            size_t j = pos + 1;
            while (j < raw_text.size() && raw_text[j] != ']' && raw_text[j] != '\n' && raw_text[j] != '\r' &&
                   !(j + 1 < raw_text.size() && raw_text[j] == '[' && raw_text[j + 1] == '#') &&
                   !(in_lua && j + 1 < raw_text.size() && raw_text[j] == '?' && raw_text[j + 1] == '>')) {
                ++j;
            }
            if (j < raw_text.size() && raw_text[j] == ']') {
                std::string inner = raw_text.substr(pos + 1, j - (pos + 1));
                std::string cmd, param;
                split_cmd_head_param(inner, cmd, param);
                if (in_lua || is_known_types_cmd(cmd)) {
                    types_log(LogLevel::WARN, loc + L" 语法错误 —— 指令缺少左括号 \"[\" (已自动跳过): #" + utf8_to_wide(inner) + L"]");
                    pos = j + 1;
                    continue;
                }
            }
        }
        ++pos;
    }

    if (in_lua) {
        types_log(LogLevel::WARN, loc + L" 语法错误 —— 存在未闭合的 \"<?\" (缺少 \"?>\")");
    }
}

bool has_types_commands(const std::string& raw) {
    if (raw.find("[#") != std::string::npos) return true;
    size_t p = raw.find("<?");
    if (p != std::string::npos && raw.find("?>", p + 2) != std::string::npos) {
        if (raw.find('#', p) != std::string::npos) return true;
    }
    return false;
}

std::string sanitize_raw_text(const char* raw_utf8) {
    if (!raw_utf8) return "";
    std::string s(raw_utf8);

    // 1. 转换字面量 \n \r
    {
        std::string tmp;
        tmp.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { tmp += '\n'; ++i; }
            else if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'r') { tmp += '\r'; ++i; }
            else tmp += s[i];
        }
        s.swap(tmp);
    }

    // 2. 剥离 mes("...")
    {
        std::string tmp;
        tmp.reserve(s.size());
        size_t i = 0;
        while (i < s.size()) {
            if (i + 3 <= s.size() && s.compare(i, 3, "mes") == 0 && (i == 0 || !is_word_char(s[i - 1]))) {
                size_t p = i + 3;
                while (p < s.size() && is_ascii_space(s[p])) ++p;
                if (p < s.size() && s[p] == '(') {
                    ++p;
                    while (p < s.size() && is_ascii_space(s[p])) ++p;
                    if (p < s.size() && (s[p] == '"' || s[p] == '\'')) {
                        size_t q_open = p;
                        bool matched = false;
                        size_t sf = q_open + 1;
                        while (sf < s.size()) {
                            size_t q_close = s.find_first_of("\"'", sf);
                            if (q_close == std::string::npos) break;
                            size_t aq = q_close + 1;
                            while (aq < s.size() && is_ascii_space(s[aq])) ++aq;
                            if (aq < s.size() && s[aq] == ')') {
                                tmp.append(s, q_open + 1, q_close - (q_open + 1));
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
            tmp += s[i++];
        }
        s.swap(tmp);
    }

    // 3. 解包 <?...?>
    {
        std::string tmp;
        tmp.reserve(s.size());
        size_t pos = 0;
        while (pos < s.size()) {
            size_t open_p = s.find("<?", pos);
            if (open_p == std::string::npos) { tmp.append(s, pos, std::string::npos); break; }
            tmp.append(s, pos, open_p - pos);
            size_t close_p = s.find("?>", open_p + 2);
            if (close_p == std::string::npos) { tmp.append(s, open_p, std::string::npos); break; }
            tmp += unwrap_lua_block(s.substr(open_p + 2, close_p - (open_p + 2)));
            pos = close_p + 2;
        }
        s.swap(tmp);
    }

    // 4. 剥离 AviUtl2 原生颜色控制码 <#RRGGBB> 与 <#>
    {
        std::string tmp;
        tmp.reserve(s.size());
        size_t i = 0;
        while (i < s.size()) {
            if (i + 2 < s.size() && s[i] == '<' && s[i + 1] == '#') {
                size_t p = i + 2;
                while (p < s.size() && is_hex_char(s[p])) ++p;
                if (p < s.size() && s[p] == '>') { i = p + 1; continue; }
            }
            tmp += s[i++];
        }
        s.swap(tmp);
    }
    return s;
}

void tokenize_clip_with_vf(const std::string& raw_text, std::vector<ClipToken>& tokens) {
    tokens.clear();
    std::string text = sanitize_raw_text(raw_text.c_str());

    size_t pos = 0;
    while (pos < text.size()) {
        if (pos + 2 < text.size() && text[pos] == '[' && text[pos + 1] == '#') {
            size_t next_pos = pos;
            std::string inner;
            if (parse_bracket_tag(text, pos, next_pos, inner)) {
                ClipToken tk;
                tk.is_cmd = true;
                split_cmd_head_param(inner, tk.cmd, tk.param);
                tokens.push_back(std::move(tk));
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

        ClipToken tk;
        tk.is_cmd = false;
        tk.cp = next_utf8_codepoint(text, pos);
        tokens.push_back(tk);
    }

    bool in_vf = false;
    float vf_v0 = 0.8f;
    bool has_preset_v1 = false;
    float preset_v1 = 0.1f;
    std::vector<size_t> char_indices;

    auto apply_fade_range = [&](float v_start, float v_end) {
        size_t n = char_indices.size();
        if (n == 0) return;
        for (size_t i = 0; i < n; ++i) {
            float ratio = (n == 1) ? 1.0f : ((float)i / (float)(n - 1));
            tokens[char_indices[i]].has_fade_vol = true;
            tokens[char_indices[i]].fade_vol = std::max(0.0f, std::min(1.0f, v_start + (v_end - v_start) * ratio));
        }
        char_indices.clear();
    };

    for (size_t i = 0; i < tokens.size(); ++i) {
        auto& tk = tokens[i];
        if (tk.is_cmd) {
            if (tk.cmd == "vf-start") {
                if (in_vf) apply_fade_range(vf_v0, has_preset_v1 ? preset_v1 : 0.1f);
                auto parts = split_ws(tk.param);
                vf_v0 = (parts.size() >= 1) ? ((float)std::atof(parts[0].c_str()) / 100.0f) : 0.8f;
                if (parts.size() >= 2) {
                    has_preset_v1 = true;
                    preset_v1 = (float)std::atof(parts[1].c_str()) / 100.0f;
                } else {
                    has_preset_v1 = false;
                    preset_v1 = 0.1f;
                }
                char_indices.clear();
                in_vf = true;
            } else if ((tk.cmd == "vf-end" || tk.cmd == "vf-stop") && in_vf) {
                float v_end = has_preset_v1 ? preset_v1 : 0.1f;
                if (!tk.param.empty()) v_end = (float)std::atof(tk.param.c_str()) / 100.0f;
                apply_fade_range(vf_v0, v_end);
                in_vf = false;
            } else if (tk.cmd == "v" && in_vf) {
                // 渐变区间内部混用的固定 [#v] 直接无视，避免覆盖渐变曲线
                tk.cmd = "v-ignored";
            }
        } else {
            if (in_vf && !is_zero_time_char(tk.cp)) char_indices.push_back(i);
        }
    }
    if (in_vf) apply_fade_range(vf_v0, has_preset_v1 ? preset_v1 : 0.1f);
}
