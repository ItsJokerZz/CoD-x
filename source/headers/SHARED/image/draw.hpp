#pragma once

using image_shape_t = double (*)(double x, double y);

void image_draw_shape(uint8_t* pixels, int width, int height, int pitch, image_shape_t shape);
void image_draw_lock(uint8_t* pixels, int width, int height, int pitch);
void image_draw_server(uint8_t* pixels, int width, int height, int pitch);
void image_draw_rank(uint8_t* pixels, int width, int height, int pitch);
void image_draw_skull(uint8_t* pixels, int width, int height, int pitch);

void image_draw_cells(uint8_t* pixels, int width, int height, int pitch, int columns, int rows);
void image_draw_scaled(const uint32_t* source, int source_width, int source_height, uint8_t* pixels, int width, int height, int pitch);
bool image_draw_fit(const png_image_t& picture, uint8_t* pixels, int width, int height, int pitch);
bool image_draw_file(const char* path, size_t max_size, uint8_t* pixels, int width, int height, int pitch);
