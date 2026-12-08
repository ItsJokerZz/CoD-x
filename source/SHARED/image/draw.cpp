#include "includes.hpp"

static constexpr double SHAPE_UNITS = 64.0;

static double clamp01(double value)
{
    return value < 0.0 ? 0.0 : value > 1.0 ? 1.0 : value;
}

static double cover(double distance)
{
    return clamp01(0.5 - distance);
}

static double larger(double a, double b)
{
    return a > b ? a : b;
}

static double circle_distance(double x, double y, double cx, double cy, double radius)
{
    const double dx = x - cx;
    const double dy = y - cy;

    return __builtin_sqrt(dx * dx + dy * dy) - radius;
}

static double box_distance(double x, double y, double cx, double cy, double half_x, double half_y, double radius)
{
    const double qx = __builtin_fabs(x - cx) - half_x + radius;
    const double qy = __builtin_fabs(y - cy) - half_y + radius;
    const double ox = qx > 0.0 ? qx : 0.0;
    const double oy = qy > 0.0 ? qy : 0.0;
    const double inner = qx > qy ? qx : qy;

    return __builtin_sqrt(ox * ox + oy * oy) + (inner < 0.0 ? inner : 0.0) - radius;
}

static double segment_distance(double x, double y, double ax, double ay, double bx, double by)
{
    const double pax = x - ax;
    const double pay = y - ay;
    const double bax = bx - ax;
    const double bay = by - ay;
    const double along = clamp01((pax * bax + pay * bay) / (bax * bax + bay * bay));
    const double dx = pax - bax * along;
    const double dy = pay - bay * along;

    return __builtin_sqrt(dx * dx + dy * dy);
}

static double ellipse_distance(double x, double y, double cx, double cy, double rx, double ry)
{
    const double dx = (x - cx) / rx;
    const double dy = (y - cy) / ry;

    return (__builtin_sqrt(dx * dx + dy * dy) - 1.0) * (rx < ry ? rx : ry);
}

static double lock_shape(double x, double y)
{
    const double body = cover(box_distance(x, y, 32, 41, 17, 15, 5));
    double shackle = 0.0;

    if (y <= 26.0)
        shackle = cover(__builtin_fabs(circle_distance(x, y, 32, 26, 11)) - 3.5);
    else
        shackle = larger(cover(segment_distance(x, y, 21, 26, 21, 33) - 3.5), cover(segment_distance(x, y, 43, 26, 43, 33) - 3.5));

    const double hole = larger(cover(circle_distance(x, y, 32, 38, 4.2)), cover(box_distance(x, y, 32, 45, 1.8, 5.5, 0.8)));

    return larger(body, shackle) * (1.0 - hole);
}

static double server_shape(double x, double y)
{
    static const double layers[3] = { 17.0, 30.0, 43.0 };
    double value = cover(ellipse_distance(x, y, 32, layers[0], 25, 10));

    for (int i = 1; i < 3; ++i)
    {
        const double layer = cover(ellipse_distance(x, y, 32, layers[i], 25, 10));
        const double gap = cover(ellipse_distance(x, y, 32, layers[i - 1], 28, 13));

        value = larger(value, layer * (1.0 - gap));
    }

    return value * (1.0 - 0.5 * cover(ellipse_distance(x, y, 32, layers[0], 14, 4)));
}

static double rank_shape(double x, double y)
{
    double value = 0.0;

    for (int i = 0; i < 3; ++i)
    {
        const double top = 10.0 + 15.0 * (double)i;

        value = larger(value, cover(segment_distance(x, y, 8, top + 15, 32, top) - 3.2));
        value = larger(value, cover(segment_distance(x, y, 56, top + 15, 32, top) - 3.2));
    }

    return value;
}

static double skull_shape(double x, double y)
{
    const double head = larger(cover(circle_distance(x, y, 32, 27, 21)), cover(box_distance(x, y, 32, 47, 12, 9, 4)));
    double holes = larger(cover(circle_distance(x, y, 23, 29, 6.5)), cover(circle_distance(x, y, 41, 29, 6.5)));

    holes = larger(holes, cover(circle_distance(x, y, 32, 40, 3.0)));
    holes = larger(holes, cover(box_distance(x, y, 26.5, 52.5, 0.7, 4.5, 0)));
    holes = larger(holes, cover(box_distance(x, y, 32.0, 52.5, 0.7, 4.5, 0)));
    holes = larger(holes, cover(box_distance(x, y, 37.5, 52.5, 0.7, 4.5, 0)));

    return head * (1.0 - holes);
}

void image_draw_shape(uint8_t* pixels, int width, int height, int pitch, image_shape_t shape)
{
    const double scale = SHAPE_UNITS / (double)width;

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const double value = clamp01(shape(((double)x + 0.5) * scale, ((double)y + 0.5) * scale));
            const uint8_t byte = (uint8_t)(value * 255.0 + 0.5);
            uint8_t* const pixel = pixels + ((size_t)y * (size_t)pitch + (size_t)x) * 4;

            pixel[0] = byte;
            pixel[1] = byte;
            pixel[2] = byte;
            pixel[3] = byte;
        }
    }
}

void image_draw_lock(uint8_t* pixels, int width, int height, int pitch)
{
    image_draw_shape(pixels, width, height, pitch, lock_shape);
}

void image_draw_server(uint8_t* pixels, int width, int height, int pitch)
{
    image_draw_shape(pixels, width, height, pitch, server_shape);
}

void image_draw_rank(uint8_t* pixels, int width, int height, int pitch)
{
    image_draw_shape(pixels, width, height, pitch, rank_shape);
}

void image_draw_skull(uint8_t* pixels, int width, int height, int pitch)
{
    image_draw_shape(pixels, width, height, pitch, skull_shape);
}

void image_draw_cells(uint8_t* pixels, int width, int height, int pitch, int columns, int rows)
{
    static const uint8_t colors[2][2][3] =
    {
        { { 79, 64, 57 }, { 39, 77, 80 } },
        { { 55, 44, 40 }, { 27, 52, 56 } },
    };

    for (int y = 0; y < height; ++y)
    {
        const int row = y * rows / height;

        for (int x = 0; x < width; ++x)
        {
            const int column = x * columns / width;
            const bool border = row == 0 || column == 0 || row == rows - 1 || column == columns - 1;
            const uint8_t* const color = colors[border ? 1 : 0][(row + column) & 1];
            uint8_t* const pixel = pixels + ((size_t)y * (size_t)pitch + (size_t)x) * 4;

            pixel[0] = color[0];
            pixel[1] = color[1];
            pixel[2] = color[2];
            pixel[3] = 255;
        }
    }
}

void image_draw_scaled(const uint32_t* source, int source_width, int source_height, uint8_t* pixels, int width, int height, int pitch)
{
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            memcpy(pixels + ((size_t)y * (size_t)pitch + (size_t)x) * 4, &source[(y * source_height / height) * source_width + x * source_width / width], sizeof(uint32_t));
}

bool image_draw_fit(const png_image_t& picture, uint8_t* pixels, int width, int height, int pitch)
{
    const int64_t across = (int64_t)picture.width * height;
    const int64_t down = (int64_t)picture.height * width;
    const size_t stride = (size_t)pitch * 4;

    memset(pixels, 0, stride * (size_t)height);

    if (across * 10 >= down * 9 && across * 9 <= down * 10)
        return png_scale(picture, pixels, width, height, stride, nullptr);

    int fit_width = width;
    int fit_height = height;

    if (across > down)
        fit_height = (int)((int64_t)width * picture.height / picture.width);
    else
        fit_width = (int)((int64_t)height * picture.width / picture.height);

    fit_width = fit_width < 1 ? 1 : fit_width;
    fit_height = fit_height < 1 ? 1 : fit_height;

    const int left = (width - fit_width) / 2;
    const int top = (height - fit_height) / 2;

    return png_scale(picture, pixels + ((size_t)top * (size_t)pitch + (size_t)left) * 4, fit_width, fit_height, stride, nullptr);
}

static bool draw_fill(const png_image_t& picture, uint8_t* pixels, int width, int height, int pitch)
{
    return png_scale(picture, pixels, width, height, (size_t)pitch * 4, nullptr);
}

static bool draw_mapped_file(const char* path, size_t max_size, uint8_t* pixels, int width, int height, int pitch, bool* tried)
{
    *tried = false;

    uint64_t length = 0;

    if (!file_size(path, &length) || !length || length > max_size)
        return false;

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return false;

    void* mapped = nullptr;
    const bool ok = sceKernelMmap(nullptr, (size_t)length, PROT_READ, MAP_PRIVATE, fd, 0, &mapped) >= 0 && mapped && mapped != MAP_FAILED;

    sceKernelClose(fd);

    if (!ok)
        return false;

    *tried = true;

    png_image_t image;
    const bool drawn = png_open((const uint8_t*)mapped, (size_t)length, &image, nullptr) && draw_fill(image, pixels, width, height, pitch);

    sceKernelMunmap(mapped, (size_t)length);

    return drawn;
}

bool image_draw_file(const char* path, size_t max_size, uint8_t* pixels, int width, int height, int pitch)
{
    bool tried = false;

    const bool mapped_drawn = draw_mapped_file(path, max_size, pixels, width, height, pitch, &tried);

    if (tried)
        return mapped_drawn;

    size_t size = 0;
    uint8_t* const file = file_read_all(path, max_size, &size);

    if (!file)
        return false;

    png_image_t image;
    const bool drawn = png_open(file, size, &image, nullptr) && draw_fill(image, pixels, width, height, pitch);

    codx_free(file);

    return drawn;
}
