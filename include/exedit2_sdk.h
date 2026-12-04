#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <cstdint>

typedef void* OBJECT_HANDLE;
typedef void* EFFECT_HANDLE;

struct PIXEL_RGBA { unsigned char r, g, b, a; };
struct OBJECT_LAYER_FRAME { int layer, start, end; };
struct MEDIA_INFO { int video_track_num, audio_track_num; double total_time; int width, height; };
struct MODULE_INFO;
struct TRACK_INFO;
struct PALETTE_INFO;
struct BPM_INFO;
struct INPUT_PLUGIN_TABLE;
struct OUTPUT_PLUGIN_TABLE;
struct SCRIPT_MODULE_TABLE;
struct IDWriteFontCollection;
struct IDWriteFont;
struct ID3D11Device3;
struct ID3D11Texture2D;
struct ID3D11BlendState;
struct ID3D11SamplerState;
namespace DirectX { struct XMMATRIX; }

enum class EVENT_TYPE : int {
    UPDATE_OBJECT = 1,
    CHANGE_EDIT_FRAME = 2,
    CHANGE_EDIT_SCENE = 3,
    CHANGE_FOCUS_OBJECT = 4,
    CHANGE_EDIT_STATE = 5,
    RELOAD_LANGUAGE = 6,
};

enum class OBJECT_FLAG_TYPE : int {
    ENABLE_GROUP = 1,
    ENABLE_CAMERA = 2,
    CLIPPING_OBJECT = 3,
    CLIPPING_UPPER_OBJECT = 4,
};

struct LOG_HANDLE {
    void (*log)(LOG_HANDLE* handle, LPCWSTR text);
    void (*info)(LOG_HANDLE* handle, LPCWSTR text);
    void (*warn)(LOG_HANDLE* handle, LPCWSTR text);
    void (*error)(LOG_HANDLE* handle, LPCWSTR text);
    void (*verbose)(LOG_HANDLE* handle, LPCWSTR text);
};

struct EDIT_INFO {
    int width, height;
    int rate, scale;
    int sample_rate;
    int frame;
    int layer;
    int frame_max;
    int layer_max;
    int display_frame_start;
    int display_layer_start;
    int display_frame_num;
    int display_layer_num;
    int select_range_start;
    int select_range_end;
    float grid_bpm_tempo;
    int grid_bpm_beat;
    float grid_bpm_offset;
    int scene_id;
    struct COLOR { unsigned char r, g, b, a; } background;
};

struct PROJECT_FILE {
    LPCSTR  (*get_param_string)(LPCSTR key);
    void    (*set_param_string)(LPCSTR key, LPCSTR value);
    bool    (*get_param_binary)(LPCSTR key, void* data, int size);
    void    (*set_param_binary)(LPCSTR key, void* data, int size);
    void    (*clear_params)();
    LPCWSTR (*get_project_file_path)();
    void    (*clear_param)(LPCSTR key);
    LPCSTR  (*get_param_table_string)(LPCSTR table, LPCSTR key);
    void    (*set_param_table_string)(LPCSTR table, LPCSTR key, LPCSTR value);
    bool    (*get_param_table_binary)(LPCSTR table, LPCSTR key, void* data, int size);
    void    (*set_param_table_binary)(LPCSTR table, LPCSTR key, const void* data, int size);
    void    (*clear_param_table)(LPCSTR table);
};

struct EDIT_HANDLE;

struct EDIT_SECTION {
    EDIT_INFO* info;
    OBJECT_HANDLE (*create_object_from_alias)(LPCSTR alias, int layer, int frame, int length);
    OBJECT_HANDLE (*find_object)(int layer, int frame);
    int (*count_object_effect)(OBJECT_HANDLE object, LPCWSTR effect);
    OBJECT_LAYER_FRAME (*get_object_layer_frame)(OBJECT_HANDLE object);
    LPCSTR (*get_object_alias)(OBJECT_HANDLE object);
    LPCSTR (*get_object_item_value)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR item);
    bool (*set_object_item_value)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR item, LPCSTR value);
    bool (*move_object)(OBJECT_HANDLE object, int layer, int frame);
    void (*delete_object)(OBJECT_HANDLE object);
    OBJECT_HANDLE (*get_focus_object)();
    void (*set_focus_object)(OBJECT_HANDLE object);
    PROJECT_FILE* (*get_project_file)(EDIT_HANDLE* edit);
    OBJECT_HANDLE (*get_selected_object)(int index);
    int (*get_selected_object_num)();
    bool (*get_mouse_layer_frame)(int* layer, int* frame);
    bool (*pos_to_layer_frame)(int x, int y, int* layer, int* frame);
    bool (*is_support_media_file)(LPCWSTR file, bool strict);
    bool (*get_media_info)(LPCWSTR file, MEDIA_INFO* info, int info_size);
    OBJECT_HANDLE (*create_object_from_media_file)(LPCWSTR file, int layer, int frame, int length);
    OBJECT_HANDLE (*create_object)(LPCWSTR effect, int layer, int frame, int length);
    void (*set_cursor_layer_frame)(int layer, int frame);
    void (*set_display_layer_frame)(int layer, int frame);
    void (*set_select_range)(int start, int end);
    void (*set_grid_bpm)(float tempo, int beat, float offset);
    LPCWSTR (*get_object_name)(OBJECT_HANDLE object);
    void (*set_object_name)(OBJECT_HANDLE object, LPCWSTR name);
    LPCWSTR (*get_layer_name)(int layer);
    void (*set_layer_name)(int layer, LPCWSTR name);
    LPCWSTR (*get_scene_name)();
    void (*set_scene_name)(LPCWSTR name);
    void (*set_scene_size)(int width, int height);
    void (*set_scene_frame_rate)(int rate, int scale);
    void (*set_scene_sample_rate)(int sample_rate);
    bool (*get_layer_enable)(int layer);
    void (*set_layer_enable)(int layer, bool enable);
    bool (*get_layer_lock)(int layer);
    void (*set_layer_lock)(int layer, bool lock);
    int (*get_object_section_num)(OBJECT_HANDLE object);
    int (*get_focus_object_section)();
    int (*get_object_section_frame)(OBJECT_HANDLE object, int section);
    bool (*get_object_track_value)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR item, double frame, double* value);
    bool (*get_object_check_value)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR item, int frame, bool* value);
    bool (*get_object_track_info)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR item, TRACK_INFO* info, int info_size);
    LPCWSTR (*get_palette_name)();
    bool (*get_palette_info)(LPCWSTR name, PALETTE_INFO* info, int info_size);
    IDWriteFont* (*get_font)(LPCWSTR font);
    int (*get_object_track_group_names)(OBJECT_HANDLE object, LPCWSTR effect, LPCWSTR group_name, LPCWSTR* item_names, int item_num);
    int (*deprecated_get_grid_bpm_list)(BPM_INFO* bpm_list, int bpm_num);
    void (*deprecated_set_grid_bpm_list)(BPM_INFO* bpm_list, int bpm_num);
    EFFECT_HANDLE (*find_effect)(OBJECT_HANDLE object, LPCWSTR effect);
    int (*get_effect_list)(OBJECT_HANDLE object, EFFECT_HANDLE* effect_list, int effect_num);
    LPCWSTR (*get_effect_name)(EFFECT_HANDLE effect);
    bool (*get_effect_enable)(EFFECT_HANDLE effect);
    void (*set_effect_enable)(EFFECT_HANDLE effect, bool enable);
    bool (*get_effect_lock)(EFFECT_HANDLE effect);
    void (*set_effect_lock)(EFFECT_HANDLE effect, bool lock);
    LPCSTR (*get_effect_item_value)(EFFECT_HANDLE effect, LPCWSTR item);
    bool (*set_effect_item_value)(EFFECT_HANDLE effect, LPCWSTR item, LPCSTR value);
    bool (*get_effect_track_value)(EFFECT_HANDLE effect, LPCWSTR item, double frame, double* value);
    bool (*get_effect_check_value)(EFFECT_HANDLE effect, LPCWSTR item, int frame, bool* value);
    bool (*get_effect_track_info)(EFFECT_HANDLE effect, LPCWSTR item, TRACK_INFO* info, int info_size);
    int (*get_grid_bpm_list)(BPM_INFO* bpm_list, int bpm_num, int bpm_size);
    void (*set_grid_bpm_list)(BPM_INFO* bpm_list, int bpm_num, int bpm_size);
    EFFECT_HANDLE (*create_effect)(OBJECT_HANDLE object, LPCWSTR effect);
    bool (*delete_effect)(OBJECT_HANDLE object, EFFECT_HANDLE effect);
    bool (*create_object_section)(OBJECT_HANDLE object, int frame);
    bool (*delete_object_section)(OBJECT_HANDLE object, int section);
    bool (*move_object_section)(OBJECT_HANDLE object, int section, int frame);
    int (*move_effect)(OBJECT_HANDLE object, EFFECT_HANDLE effect, int index);
    int (*get_effect_data_value)(EFFECT_HANDLE effect, LPCWSTR item, void* data, int size);
    bool (*set_effect_data_value)(EFFECT_HANDLE effect, LPCWSTR item, void* data, int size);
    void (*set_edited_state)();
    int (*get_mark_frame_list)(int* frame_list, int frame_num);
    LPCWSTR (*get_mark_frame_memo)(int frame);
    void (*set_mark_frame)(int frame, LPCWSTR memo);
    void (*clear_mark_frame)(int frame);
    bool (*move_mark_frame)(int frame, int frame_to);
    bool (*set_palette_info)(LPCWSTR name, PALETTE_INFO* info, int info_size);
    bool (*get_object_flag)(OBJECT_HANDLE object, OBJECT_FLAG_TYPE type);
    void (*set_object_flag)(OBJECT_HANDLE object, OBJECT_FLAG_TYPE type, bool flag);
    int64_t (*get_object_id)(OBJECT_HANDLE object);
    int64_t (*get_effect_id)(EFFECT_HANDLE effect);
    PIXEL_RGBA (*get_layer_color)(int layer);
    void (*set_layer_color)(int layer, PIXEL_RGBA color);
};

struct EDIT_HANDLE {
    bool (*call_edit_section)(void (*func_proc_edit)(EDIT_SECTION* edit));
    bool (*call_edit_section_param)(void* param, void (*func_proc_edit)(void* param, EDIT_SECTION* edit));
    void (*get_edit_info)(EDIT_INFO* info, int info_size);
    void (*restart_host_app)();
    void (*enum_effect_name)(void* param, void (*func_proc_enum_effect)(void* param, LPCWSTR name, int type, int flag));
    void (*enum_module_info)(void* param, void (*func_proc_enum_module)(void* param, MODULE_INFO* info));
    HWND (*get_host_app_window)();
    int (*get_edit_state)();
    bool (*call_read_section)(void (*func_proc_read_section)(EDIT_SECTION* edit));
    bool (*call_read_section_param)(void* param, void (*func_proc_read_section)(void* param, EDIT_SECTION* edit));
    bool (*enum_effect_item)(LPCWSTR effect, void* param, void (*func_proc_enum_effect_item)(void* param, LPCWSTR name, int type));
    static constexpr int EFFECT_ITEM_TYPE_NUMBER = 2;
    static constexpr int EFFECT_ITEM_TYPE_CHECK  = 3;
    static constexpr int EFFECT_ITEM_TYPE_TEXT   = 4;
    static constexpr int EFFECT_ITEM_TYPE_COLOR  = 7;
};

struct SCENE_INFO {
    int width, height;
    int rate, scale;
    int sample_rate;
    int id;
    int origin_id;
    int flag;
    int64_t rendering_id;
};

struct OBJECT_INFO {
    int64_t id;
    int frame;
    int frame_total;
    double time;
    double time_total;
    int width, height;
    int64_t sample_index;
    int64_t sample_total;
    int sample_num;
    int channel_num;
    int64_t effect_id;
    int flag;
    int layer;
    int index;
    int num;
    int frame_s;
    int frame_e;
    int effect_layer;
    int origin_frame;
    OBJECT_HANDLE handle;
    EFFECT_HANDLE effect_handle;
};

struct OBJECT_IMAGE_PARAM {
    float x, y, z;
    float rx, ry, rz;
    float sx, sy, sz;
    float cx, cy, cz;
    float alpha;
};

struct OBJECT_AUDIO_PARAM {
    float vol_l, vol_r;
};

struct FILTER_PROC_VIDEO {
    const SCENE_INFO* scene;
    const OBJECT_INFO* object;
    void (*get_image_data)(PIXEL_RGBA* buffer);
    void (*set_image_data)(const PIXEL_RGBA* buffer, int width, int height);
    ID3D11Texture2D* (*get_image_texture2d)();
    ID3D11Texture2D* (*get_framebuffer_texture2d)();
    EDIT_SECTION* edit;
    OBJECT_IMAGE_PARAM* param;
};

struct FILTER_PROC_AUDIO {
    const SCENE_INFO* scene;
    const OBJECT_INFO* object;
    void (*get_sample_data)(float* buffer, int channel);
    void (*set_sample_data)(const float* buffer, int channel);
    EDIT_SECTION* edit;
    OBJECT_AUDIO_PARAM* param;
    bool (*get_output_audio_param)(OBJECT_HANDLE object, double offset, OBJECT_AUDIO_PARAM* param, int param_size);
    OBJECT_HANDLE (*get_audio_object)(int layer, double offset);
    void (*set_filter_item_data_size)(void* filter_item_data, int size);
    void* userdata;
    void (*get_audiobuffer_data)(float* buffer, int channel);
    void (*set_audiobuffer_data)(const float* buffer, int channel);
};

struct FILTER_ITEM_TRACK {
    FILTER_ITEM_TRACK(LPCWSTR name, double value, double s, double e, double step = 1.0, LPCWSTR zero_display = nullptr, double slider_ratio = 1.0)
        : name(name), value(value), s(s), e(e), step(step), zero_display(zero_display), slider_ratio(slider_ratio) {}
    LPCWSTR type = L"track2";
    LPCWSTR name;
    double value;
    const double s, e;
    const double step;
    LPCWSTR zero_display;
    const double slider_ratio;
};

struct FILTER_ITEM_CHECK {
    FILTER_ITEM_CHECK(LPCWSTR name, bool value) : name(name), value(value) {}
    LPCWSTR type = L"check";
    LPCWSTR name;
    bool value;
};

struct FILTER_ITEM_SELECT {
    struct ITEM { LPCWSTR name; int value; };
    FILTER_ITEM_SELECT(LPCWSTR name, int value, ITEM* list) : name(name), value(value), list(list) {}
    LPCWSTR type = L"select";
    LPCWSTR name;
    int value;
    ITEM* list;
};

struct FILTER_ITEM_FOLDER {
    FILTER_ITEM_FOLDER(LPCWSTR name, LPCWSTR value) : name(name), value(value) {}
    LPCWSTR type = L"folder";
    LPCWSTR name;
    LPCWSTR value;
};

struct FILTER_ITEM_FILE {
    FILTER_ITEM_FILE(LPCWSTR name, LPCWSTR value, LPCWSTR filefilter) : name(name), value(value), filefilter(filefilter) {}
    LPCWSTR type = L"file";
    LPCWSTR name;
    LPCWSTR value;
    LPCWSTR filefilter;
};

struct FILTER_ITEM_BUTTON {
    FILTER_ITEM_BUTTON(LPCWSTR name, void (*callback)(EDIT_SECTION* edit)) : name(name), callback(callback) {}
    LPCWSTR type = L"button";
    LPCWSTR name;
    void (*callback)(EDIT_SECTION*) = nullptr;
    void (*callback2)(EDIT_SECTION*, OBJECT_HANDLE, LPCWSTR, LPCWSTR) = nullptr;
};

struct FILTER_PLUGIN_TABLE {
    int flag;
    static constexpr int FLAG_VIDEO    = 1;
    static constexpr int FLAG_AUDIO    = 2;
    static constexpr int FLAG_INPUT    = 4;
    static constexpr int FLAG_FILTER   = 8;
    static constexpr int FLAG_USERDATA = 16;
    static constexpr int FLAG_HIDEMENU = 32;
    LPCWSTR name;
    LPCWSTR label;
    LPCWSTR information;
    void** items;
    bool (*func_proc_video)(FILTER_PROC_VIDEO* video);
    bool (*func_proc_audio)(FILTER_PROC_AUDIO* audio);
    void* (*func_create)(int64_t effect_id);
    void (*func_destroy)(int64_t effect_id, void* userdata);
};

struct COMMON_PLUGIN_TABLE {
    LPCWSTR name;
    LPCWSTR information;
};

struct HOST_APP_TABLE {
    void (*set_plugin_information)(LPCWSTR information);
    void (*register_input_plugin)(INPUT_PLUGIN_TABLE* input_plugin_table);
    void (*register_output_plugin)(OUTPUT_PLUGIN_TABLE* output_plugin_table);
    void (*register_filter_plugin)(FILTER_PLUGIN_TABLE* filter_plugin_table);
    void (*register_script_module)(SCRIPT_MODULE_TABLE* script_module_table);
    void (*register_import_menu)(LPCWSTR name, void (*func_proc_import)(EDIT_SECTION* edit));
    void (*register_export_menu)(LPCWSTR name, void (*func_proc_export)(EDIT_SECTION* edit));
    void (*register_window_client)(LPCWSTR name, HWND hwnd);
    EDIT_HANDLE* (*create_edit_handle)();
    void (*register_project_load_handler)(void (*func_project_load)(PROJECT_FILE* project));
    void (*register_project_save_handler)(void (*func_project_save)(PROJECT_FILE* project));
    void (*register_layer_menu)(LPCWSTR name, void (*func_proc_layer_menu)(EDIT_SECTION* edit));
    void (*register_object_menu)(LPCWSTR name, void (*func_proc_object_menu)(EDIT_SECTION* edit));
    void (*register_config_menu)(LPCWSTR name, void (*func_config)(HWND hwnd, HINSTANCE dll_hinst));
    void (*register_edit_menu)(LPCWSTR name, void (*func_proc_edit_menu)(EDIT_SECTION* edit));
    void (*register_clear_cache_handler)(void (*func_proc_clear_cache)(EDIT_SECTION* edit));
    void (*register_change_scene_handler)(void (*func_proc_change_scene)(EDIT_SECTION* edit));
};
