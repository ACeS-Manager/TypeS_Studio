#include "../include/types_audio_cache.h"
#include "../include/types_common.h"
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <cstring>

static std::mutex g_audio_cache_mutex;
static std::unordered_map<std::wstring, StereoBuffer> g_decoded_cache;
static std::unordered_set<std::wstring> g_missing_warned;

static inline uint16_t rd_u16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t rd_u32(const uint8_t* p) { return (uint32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24)); }

static bool decode_wav_bytes(const std::vector<uint8_t>& bytes, StereoBuffer& out) {
    if (bytes.size() < 44) return false;
    if (std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) return false;

    uint16_t audio_fmt = 0, channels = 0, bits_per_sample = 0;
    uint32_t sample_rate = 0;
    const uint8_t* data_ptr = nullptr;
    uint32_t data_size = 0;

    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint8_t* hdr = bytes.data() + pos;
        uint32_t csize = rd_u32(hdr + 4);
        pos += 8;
        if (pos + csize > bytes.size()) csize = (uint32_t)(bytes.size() - pos);

        if (std::memcmp(hdr, "fmt ", 4) == 0 && csize >= 16) {
            audio_fmt       = rd_u16(bytes.data() + pos);
            channels        = rd_u16(bytes.data() + pos + 2);
            sample_rate     = rd_u32(bytes.data() + pos + 4);
            bits_per_sample = rd_u16(bytes.data() + pos + 14);
            if (audio_fmt == 0xFFFE && csize >= 40) audio_fmt = rd_u16(bytes.data() + pos + 24);
        } else if (std::memcmp(hdr, "data", 4) == 0) {
            data_ptr  = bytes.data() + pos;
            data_size = csize;
            break;
        }
        pos += csize + (csize & 1);
    }

    if (!data_ptr || data_size == 0 || channels == 0 || sample_rate == 0) return false;
    if (audio_fmt != 1 && audio_fmt != 3) return false;

    int bytes_per_smp = bits_per_sample / 8;
    if (bytes_per_smp <= 0) return false;
    size_t frame_stride = (size_t)bytes_per_smp * channels;
    size_t total_frames = data_size / frame_stride;
    if (total_frames == 0) return false;

    out.sample_rate = (int)sample_rate;
    out.left.resize(total_frames);
    out.right.resize(total_frames);

    auto read_sample = [&](const uint8_t* sp) -> float {
        if (audio_fmt == 1) {
            if (bits_per_sample == 8) return ((int)sp[0] - 128) / 128.0f;
            if (bits_per_sample == 16) return ((int16_t)rd_u16(sp)) / 32768.0f;
            if (bits_per_sample == 24) {
                int32_t v = (sp[0]) | (sp[1] << 8) | (sp[2] << 16);
                if (v & 0x800000) v |= ~0xFFFFFF;
                return (float)(v / 8388608.0);
            }
            if (bits_per_sample == 32) return (float)(((int32_t)rd_u32(sp)) / 2147483648.0);
        } else if (audio_fmt == 3) {
            if (bits_per_sample == 32) { float fv = 0.0f; std::memcpy(&fv, sp, 4); return fv; }
            if (bits_per_sample == 64) { double dv = 0.0; std::memcpy(&dv, sp, 8); return (float)dv; }
        }
        return 0.0f;
    };

    for (size_t i = 0; i < total_frames; ++i) {
        const uint8_t* fp = data_ptr + i * frame_stride;
        float l = read_sample(fp);
        float r = (channels >= 2) ? read_sample(fp + bytes_per_smp) : l;
        out.left[i]  = l;
        out.right[i] = r;
    }
    out.valid = true;
    return true;
}

static bool read_file_bytes(const std::wstring& path, std::vector<uint8_t>& out) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(hFile, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 256 * 1024 * 1024) {
        CloseHandle(hFile);
        return false;
    }
    out.resize((size_t)sz.QuadPart);
    DWORD rd = 0;
    bool ok = ReadFile(hFile, out.data(), (DWORD)out.size(), &rd, nullptr) && (rd == out.size());
    CloseHandle(hFile);
    return ok;
}

static bool decode_via_ffmpeg(const std::wstring& filepath, int target_sr, StereoBuffer& out) {
    WCHAR tmpDir[MAX_PATH] = {0}, tmpFile[MAX_PATH] = {0};
    if (!GetTempPathW(MAX_PATH, tmpDir)) return false;
    if (!GetTempFileNameW(tmpDir, L"TPS", 0, tmpFile)) return false;

    std::wstring ffmpeg_exe = L"ffmpeg";
    if (!g_plugin_dir.empty()) {
        if (file_exists_w(g_plugin_dir + L"\\ffmpeg.exe")) ffmpeg_exe = L"\"" + g_plugin_dir + L"\\ffmpeg.exe\"";
        else {
            std::wstring up = get_parent_dir(g_plugin_dir);
            if (!up.empty() && file_exists_w(up + L"\\ffmpeg.exe")) ffmpeg_exe = L"\"" + up + L"\\ffmpeg.exe\"";
        }
    }

    std::wstring cmd = ffmpeg_exe + L" -y -v error -i \"" + filepath +
                       L"\" -f f32le -acodec pcm_f32le -ac 2 -ar " + std::to_wstring(target_sr) +
                       L" \"" + std::wstring(tmpFile) + L"\"";

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    std::vector<WCHAR> cmd_buf(cmd.begin(), cmd.end());
    cmd_buf.push_back(L'\0');

    bool ok = false;
    if (CreateProcessW(nullptr, cmd_buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 15000);
        DWORD exit_code = 1;
        GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        if (exit_code == 0) {
            std::vector<uint8_t> raw;
            if (read_file_bytes(tmpFile, raw) && raw.size() >= 8) {
                size_t frames = raw.size() / 8;
                out.sample_rate = target_sr;
                out.left.resize(frames);
                out.right.resize(frames);
                const float* fp = reinterpret_cast<const float*>(raw.data());
                for (size_t i = 0; i < frames; ++i) {
                    out.left[i]  = fp[i * 2];
                    out.right[i] = fp[i * 2 + 1];
                }
                out.valid = true;
                ok = true;
            }
        }
    }
    DeleteFileW(tmpFile);
    return ok;
}

static void resample_buffer(const StereoBuffer& src, int target_sr, StereoBuffer& dst) {
    if (src.sample_rate == target_sr || src.sample_rate <= 0 || src.left.empty()) {
        dst = src;
        dst.sample_rate = target_sr;
        return;
    }
    double ratio = (double)src.sample_rate / (double)target_sr;
    size_t new_len = (size_t)((double)src.left.size() / ratio);
    if (new_len == 0) new_len = 1;

    dst.sample_rate = target_sr;
    dst.left.resize(new_len);
    dst.right.resize(new_len);
    size_t max_idx = src.left.size() - 1;

    for (size_t i = 0; i < new_len; ++i) {
        double src_pos = i * ratio;
        size_t idx0 = (size_t)src_pos;
        if (idx0 >= max_idx) {
            dst.left[i]  = src.left[max_idx];
            dst.right[i] = src.right[max_idx];
        } else {
            float frac = (float)(src_pos - (double)idx0);
            dst.left[i]  = src.left[idx0]  + (src.left[idx0 + 1]  - src.left[idx0])  * frac;
            dst.right[i] = src.right[idx0] + (src.right[idx0 + 1] - src.right[idx0]) * frac;
        }
    }
    dst.valid = true;
}

const StereoBuffer* load_sound_cached(const std::wstring& sounds_dir, const std::string& name_utf8, int target_sr) {
    if (name_utf8.empty()) return nullptr;
    std::wstring wname = utf8_to_wide(name_utf8);

    std::wstring resolved_path;
    if (wname.find(L':') != std::wstring::npos && file_exists_w(wname)) {
        resolved_path = wname;
    } else {
        bool has_ext = (wname.find_last_of(L'.') != std::wstring::npos);
        if (has_ext && file_exists_w(sounds_dir + L"\\" + wname)) {
            resolved_path = sounds_dir + L"\\" + wname;
        } else {
            static const LPCWSTR kExts[] = { L".wav", L".mp3", L".ogg", L".flac", L".m4a", L".aac", L"" };
            for (LPCWSTR ext : kExts) {
                std::wstring cand = sounds_dir + L"\\" + wname + ext;
                if (file_exists_w(cand)) { resolved_path = cand; break; }
            }
        }
    }

    std::lock_guard<std::mutex> lk(g_audio_cache_mutex);
    if (resolved_path.empty()) {
        std::wstring warn_key = sounds_dir + L"|" + wname;
        if (g_missing_warned.insert(warn_key).second) {
            types_log(LogLevel::ERR, L"找不到音效文件: [" + wname + L"] (搜索目录: " + sounds_dir + L")");
        }
        return nullptr;
    }

    std::wstring cache_key = resolved_path + L"@" + std::to_wstring(target_sr);
    auto it = g_decoded_cache.find(cache_key);
    if (it != g_decoded_cache.end()) {
        return it->second.valid ? &it->second : nullptr;
    }

    StereoBuffer raw_buf, final_buf;
    std::vector<uint8_t> bytes;
    bool ok = false;

    if (read_file_bytes(resolved_path, bytes) && decode_wav_bytes(bytes, raw_buf)) {
        resample_buffer(raw_buf, target_sr, final_buf);
        ok = final_buf.valid;
    }
    if (!ok) ok = decode_via_ffmpeg(resolved_path, target_sr, final_buf);

    if (!ok) {
        types_log(LogLevel::ERR, L"音效解码失败 (请确认 WAV 有效或已安装 ffmpeg): " + resolved_path);
    } else {
        types_log(LogLevel::OK, L"音效已载入缓存: " + wname + L" (" + std::to_wstring(target_sr) + L"Hz)");
    }

    g_decoded_cache[cache_key] = std::move(final_buf);
    return g_decoded_cache[cache_key].valid ? &g_decoded_cache[cache_key] : nullptr;
}

void clear_sound_cache() {
    std::lock_guard<std::mutex> lk(g_audio_cache_mutex);
    g_decoded_cache.clear();
    g_missing_warned.clear();
}
