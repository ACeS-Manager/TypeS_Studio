#include "../include/exedit2_sdk.h"
#include "../include/types_common.h"
#include "../include/types_log_window.h"
#include "../include/types_audio_cache.h"
#include "../include/types_video_engine.h"
#include "../include/types_audio_engine.h"

// ==============================================================================
// 1. AviUtl ExEdit2 双滤镜插件表定义 (.aux2 复合插件规范)
// ==============================================================================

static FILTER_PLUGIN_TABLE g_video_typewriter_table = {
    FILTER_PLUGIN_TABLE::FLAG_VIDEO,
    L"打字机 (TypeS_Typewriter)",
    L"TypeS",
    L"TypeS_Studio v1.0.0 - 逐字显隐、双通道保描边上色与震动滤镜",
    g_typewriter_items,
    func_proc_typewriter_video,
    nullptr,
    nullptr,
    nullptr
};

static FILTER_PLUGIN_TABLE g_audio_master_table = {
    FILTER_PLUGIN_TABLE::FLAG_AUDIO | FILTER_PLUGIN_TABLE::FLAG_INPUT,
    L"音频总控 (TypeS_AudioMaster)",
    L"TypeS",
    L"TypeS_Studio v1.0.0 - 实时无锁多轨混音、全局跨轨打断与WAV导出总控",
    g_audio_master_items,
    nullptr,
    func_proc_audio_master,
    nullptr,
    nullptr
};

static COMMON_PLUGIN_TABLE g_common_plugin_table = {
    L"TypeS 音画工作台 (TypeS_Studio)",
    L"TypeS_Studio v1.0.0 Dual-Core Engine for AviUtl ExEdit2"
};

// ==============================================================================
// 2. 宿主事件监听回调
// ==============================================================================

static void on_project_load_or_save(PROJECT_FILE* project) {
    std::lock_guard<std::mutex> lk(g_env_mutex);
    if (!project || !project->get_project_file_path) {
        g_current_aup2_path.clear();
        return;
    }
    LPCWSTR path = project->get_project_file_path();
    if (path && path[0] != L'\0') {
        g_current_aup2_path = path;
        g_last_valid_project_dir = get_parent_dir(path);
    } else {
        g_current_aup2_path.clear();
    }
}

static void on_clear_cache_event(EDIT_SECTION* edit) {
    clear_sound_cache();
    reset_audio_master_schedule();
    clear_visual_timeline_cache();
}

static void cb_menu_toggle_log(EDIT_SECTION* edit) {
    if (edit) run_project_health_check(edit);
    toggle_or_show_log_window(2);
}

static void cb_menu_open_html(EDIT_SECTION* edit) {
    if (g_audio_master_items && g_audio_master_items[7]) {
        auto* btn = static_cast<FILTER_ITEM_BUTTON*>(g_audio_master_items[7]);
        if (btn->callback) btn->callback(edit);
    }
}

static void cb_menu_export_wav(EDIT_SECTION* edit) {
    export_wav_and_script(edit);
}

static void cb_menu_reload_cache(EDIT_SECTION* edit) {
    on_clear_cache_event(edit);
    types_log(LogLevel::OK, L"音效与视觉缓存已通过菜单彻底清空！", true);
}

// ==============================================================================
// 3. DLL 标准生命周期与导出函数
// ==============================================================================

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        g_hModule = hModule;
        WCHAR modPath[MAX_PATH] = {0};
        if (GetModuleFileNameW(hModule, modPath, MAX_PATH)) {
            g_plugin_dir = get_parent_dir(modPath);
        }
        load_studio_config();
    }
    return TRUE;
}

EXTERN_C __declspec(dllexport) DWORD RequiredVersion() {
    return 2011700;
}

EXTERN_C __declspec(dllexport) void InitializeLogger(LOG_HANDLE* logger) {
    g_logger = logger;
}

EXTERN_C __declspec(dllexport) bool InitializePlugin(DWORD version) {
    return true;
}

EXTERN_C __declspec(dllexport) void UninitializePlugin() {
    free_log_window_resources();
    clear_visual_timeline_cache();
    clear_sound_cache();
}

EXTERN_C __declspec(dllexport) COMMON_PLUGIN_TABLE* GetCommonPluginTable(void) {
    return &g_common_plugin_table;
}

EXTERN_C __declspec(dllexport) void RegisterPlugin(HOST_APP_TABLE* host) {
    if (!host) return;
    if (host->create_edit_handle) {
        g_edit_handle = host->create_edit_handle();
    }
    if (host->register_filter_plugin) {
        host->register_filter_plugin(&g_video_typewriter_table);
        host->register_filter_plugin(&g_audio_master_table);
    }
    if (host->register_project_load_handler) {
        host->register_project_load_handler(on_project_load_or_save);
    }
    if (host->register_project_save_handler) {
        host->register_project_save_handler(on_project_load_or_save);
    }
    if (host->register_clear_cache_handler) {
        host->register_clear_cache_handler(on_clear_cache_event);
    }
    if (host->register_edit_menu) {
        host->register_edit_menu(L"TypeS 工作台 (TypeS_Studio)\\🖥 显示/隐藏 诊断日志窗", cb_menu_toggle_log);
        host->register_edit_menu(L"TypeS 工作台 (TypeS_Studio)\\🎭 打开 HTML 排练编辑器", cb_menu_open_html);
        host->register_edit_menu(L"TypeS 工作台 (TypeS_Studio)\\💾 导出当前工程独立 WAV 与帧表", cb_menu_export_wav);
        host->register_edit_menu(L"TypeS 工作台 (TypeS_Studio)\\🔄 重新加载音效库缓存", cb_menu_reload_cache);
    }
}
