#pragma once

inline constexpr size_t MENU_PICTURE_ERROR = 192;

void t7_menu_pictures_start();
bool t7_menu_picture_draw(const char* name, uint8_t* pixels, int width, int height, int pitch, char* error, size_t error_size);
