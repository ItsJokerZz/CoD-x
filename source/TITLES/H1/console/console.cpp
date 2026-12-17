#include "TITLES/H1/includes.hpp"

static constexpr char SETTINGS_FILE[] = "config.cfg";

bool h1_config_ready()
{
    return h1_name_ready() && iw_server_ready() && h1_unlock_ready();
}

bool h1_config_path(char* out, size_t size)
{
    return h1_user_id() && h1_user_file(SETTINGS_FILE, out, size);
}

void h1_config_after()
{
    h1_graphics_load();
    iw_binds_load();
}
