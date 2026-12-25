#pragma once

enum class t7_download_stage_t : uint8_t
{
    None,
    Loading,
    Done
};

struct t7_download_progress_t
{
    t7_download_stage_t stage;
    int                 percent;
    char                map[64];
    char                title[48];
    uint8_t             from[4];
};

void t7_download_progress(t7_download_progress_t* progress);
bool t7_download_lobby_waits(const t7_lobby_host_t& host);

bool t7_download_before_join(const char* address, int32_t session_mode, const char* map, const char* game_type, const char* host, const char* password);
void t7_download_map_changed(const char* map);
void t7_download_frame();
bool t7_download_borrows_mods();
void t7_download_menus_load();
void t7_download_accept();
void t7_download_cancel();
const char* t7_download_path();
bool t7_download_set_path(const char* wanted);
