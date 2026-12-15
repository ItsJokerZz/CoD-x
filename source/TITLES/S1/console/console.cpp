#include "TITLES/S1/includes.hpp"

static constexpr char SETTINGS_FILE[] = "config.cfg";

bool s1_config_ready()
{
    return s1_name_ready() && iw_server_ready() && s1_unlock_ready();
}

bool s1_config_path(char* out, size_t size)
{
    return s1_user_id() && s1_user_file(SETTINGS_FILE, out, size);
}

void s1_config_after()
{
    s1_graphics_load();
    iw_binds_load();
}
