#include "TITLES/IW6/includes.hpp"

bool iw6_config_ready()
{
    return iw6_unlock_ready() && iw6_name_ready() && iw_server_ready();
}

void iw6_config_after()
{
    iw6_graphics_load();
    iw_binds_load();
}
