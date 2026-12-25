#pragma once

extern "C" const unsigned char codx_logo_png[];
extern "C" const unsigned char codx_logo_png_end[];
extern "C" const unsigned char h1_cursor_png[];
extern "C" const unsigned char h1_cursor_png_end[];

bool iw_picture_find(uint32_t type, const char* name, uint64_t* material);
void iw_pictures_frame();
