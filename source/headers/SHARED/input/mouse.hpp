#pragma once

struct mouse_record_t
{
    int32_t  dx;
    int32_t  dy;
    int32_t  wheel;
    uint32_t buttons;
};

bool mouse_start();
int mouse_poll(int32_t user, mouse_record_t* out, int max);
bool mouse_connected();
void mouse_stop();
