#include "TITLES/T7/includes.hpp"
#include "SHARED/image/gif.hpp"
#include "SHARED/image/jpeg.hpp"
#include "SHARED/image/png.hpp"
#include "TITLES/T7/workshop/internal.hpp"

using namespace t7_workshop;

static constexpr int THREADS = 4;
static constexpr int PICTURES_MAX = 48;
static constexpr int SOURCE_MAX_SIDE = 2048;
static constexpr size_t FILE_MAX = 4 * 1024 * 1024;
static constexpr unsigned IDLE_US = 20 * 1000;
static constexpr int STATUS_OK = 200;
static constexpr int TRIES = 2;
static constexpr int BLUR_WIDTH = 16;
static constexpr int BLUR_HEIGHT = 9;
static constexpr int BLUR_SAMPLES = 6;
static constexpr float BLUR_LIGHT = 0.4f;
static constexpr int EDGE = 4;

enum class picture_state : uint8_t
{
    Free,
    Waiting,
    Loading,
    Ready,
    Shown,
    Failed
};

struct web_picture_t
{
    char          key[PICTURE_KEY];
    char          url[WORKSHOP_URL_SIZE + 96];
    int           width;
    int           height;
    picture_state state;
    uint32_t*     pixels;
    uint32_t      used;
};

struct color_t
{
    float part[3];
};

static volatile int g_lock = 0;
static volatile bool g_stop = false;
static web_picture_t g_list[PICTURES_MAX] = {};
static thread_t g_threads[THREADS] = {};
static volatile int g_running = 0;
static uint32_t g_use = 0;

bool t7_workshop::thread_begin(thread_t* thread, void* (*entry)(void*), const char* name)
{
    if (thread->running)
        return true;

    if (!thread->stack)
        thread->stack = (uint8_t*)codx_malloc(THREAD_STACK + THREAD_STACK_ALIGN);

    if (!thread->stack)
        return false;

    void* const stack = (void*)(((uintptr_t)thread->stack + THREAD_STACK_ALIGN - 1) & ~(uintptr_t)(THREAD_STACK_ALIGN - 1));

    thread->running = thread_start_background(&thread->thread, entry, name, stack, THREAD_STACK);

    return thread->running;
}

void t7_workshop::thread_end(thread_t* thread)
{
    if (thread->running)
        scePthreadJoin(thread->thread, nullptr);

    codx_free(thread->stack);
    *thread = {};
}

static bool stopped()
{
    return g_stop;
}

static color_t color_of(uint32_t pixel)
{
    return { { (float)(pixel & 255), (float)(pixel >> 8 & 255), (float)(pixel >> 16 & 255) } };
}

static uint32_t pixel_of(const color_t& color, float light)
{
    uint32_t out = 0xFF000000u;

    for (int i = 0; i < 3; ++i)
    {
        const float value = color.part[i] * light + 0.5f;

        out |= (value >= 255 ? 255u : value <= 0 ? 0u : (uint32_t)value) << (8 * i);
    }

    return out;
}

static color_t blend(const uint32_t* pixels, int width, int height, float x, float y)
{
    x = x < 0 ? 0 : x > (float)(width - 1) ? (float)(width - 1) : x;
    y = y < 0 ? 0 : y > (float)(height - 1) ? (float)(height - 1) : y;

    const int x0 = (int)x;
    const int y0 = (int)y;
    const int x1 = x0 + 1 < width ? x0 + 1 : x0;
    const int y1 = y0 + 1 < height ? y0 + 1 : y0;
    const float ax = x - (float)x0;
    const float ay = y - (float)y0;
    const color_t corners[4] = { color_of(pixels[y0 * width + x0]), color_of(pixels[y0 * width + x1]), color_of(pixels[y1 * width + x0]), color_of(pixels[y1 * width + x1]) };
    color_t out;

    for (int i = 0; i < 3; ++i)
        out.part[i] = (corners[0].part[i] * (1 - ax) + corners[1].part[i] * ax) * (1 - ay) + (corners[2].part[i] * (1 - ax) + corners[3].part[i] * ax) * ay;

    return out;
}

static void draw_blur(const jpeg_image_t& source, uint32_t* out, int width, int height)
{
    uint32_t small[BLUR_WIDTH * BLUR_HEIGHT];
    const float scale = (float)source.width * (float)height > (float)source.height * (float)width ? (float)source.height / (float)height : (float)source.width / (float)width;
    const float left = ((float)source.width - (float)width * scale) / 2;
    const float top = ((float)source.height - (float)height * scale) / 2;

    for (int y = 0; y < BLUR_HEIGHT; ++y)
    {
        for (int x = 0; x < BLUR_WIDTH; ++x)
        {
            color_t sum = {};

            for (int i = 0; i < BLUR_SAMPLES * BLUR_SAMPLES; ++i)
            {
                const float across = ((float)x + ((float)(i % BLUR_SAMPLES) + 0.5f) / BLUR_SAMPLES) / BLUR_WIDTH;
                const float down = ((float)y + ((float)(i / BLUR_SAMPLES) + 0.5f) / BLUR_SAMPLES) / BLUR_HEIGHT;
                const color_t one = blend(source.pixels, source.width, source.height, left + across * (float)width * scale, top + down * (float)height * scale);

                for (int part = 0; part < 3; ++part)
                    sum.part[part] += one.part[part] / (BLUR_SAMPLES * BLUR_SAMPLES);
            }

            small[y * BLUR_WIDTH + x] = pixel_of(sum, 1);
        }
    }

    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            out[y * width + x] = pixel_of(blend(small, BLUR_WIDTH, BLUR_HEIGHT, ((float)x + 0.5f) * BLUR_WIDTH / (float)width - 0.5f, ((float)y + 0.5f) * BLUR_HEIGHT / (float)height - 0.5f), BLUR_LIGHT);
}

static uint32_t* compose(const jpeg_image_t& source, int width, int height)
{
    uint32_t* const out = (uint32_t*)codx_malloc((size_t)width * (size_t)height * sizeof(uint32_t));

    if (!out)
        return nullptr;

    int fit_width = width;
    int fit_height = height;

    if ((int64_t)source.width * height > (int64_t)source.height * width)
        fit_height = (int)((int64_t)width * source.height / source.width);
    else
        fit_width = (int)((int64_t)height * source.width / source.height);

    fit_width = fit_width < 1 || fit_width > width - EDGE ? width : fit_width;
    fit_height = fit_height < 1 || fit_height > height - EDGE ? height : fit_height;

    if (fit_width < width || fit_height < height)
        draw_blur(source, out, width, height);

    const int left = (width - fit_width) / 2;
    const int top = (height - fit_height) / 2;

    for (int y = 0; y < fit_height; ++y)
        for (int x = 0; x < fit_width; ++x)
            out[(top + y) * width + left + x] = pixel_of(blend(source.pixels, source.width, source.height, ((float)x + 0.5f) * (float)source.width / (float)fit_width - 0.5f, ((float)y + 0.5f) * (float)source.height / (float)fit_height - 0.5f), 1);

    return out;
}

static bool read_picture(const uint8_t* file, size_t size, jpeg_image_t* image, const char** error)
{
    png_image_t png;

    if (jpeg_read(file, size, SOURCE_MAX_SIDE, image, error) || gif_read(file, size, SOURCE_MAX_SIDE, image, error))
        return true;

    if (!png_open(file, size, &png, nullptr) || png.width > SOURCE_MAX_SIDE || png.height > SOURCE_MAX_SIDE)
        return false;

    image->pixels = (uint32_t*)codx_malloc((size_t)png.width * (size_t)png.height * sizeof(uint32_t));
    image->width = png.width;
    image->height = png.height;

    if (image->pixels && png_scale(png, (uint8_t*)image->pixels, png.width, png.height, (size_t)png.width * sizeof(uint32_t), error))
        return true;

    jpeg_free(image);

    return false;
}

static uint32_t* fetch(http_t* http, const web_picture_t& wanted)
{
    const bool on_drive = wanted.url[0] == '/';
    size_t size = 0;
    int status = HTTP_NO_ANSWER;

    for (int i = 0; !on_drive && i < TRIES && status == HTTP_NO_ANSWER && !stopped(); ++i)
        status = http_get(http, wanted.url);

    uint8_t* const file = on_drive ? file_read_all(wanted.url, FILE_MAX, &size) : status == STATUS_OK ? http_body(http, FILE_MAX, &size) : nullptr;

    if (!file)
        return nullptr;

    jpeg_image_t image;
    const char* error = nullptr;
    uint32_t* pixels = nullptr;

    if (read_picture(file, size, &image, &error))
    {
        pixels = compose(image, wanted.width, wanted.height);
        jpeg_free(&image);
    }
    else
    {
        log_warning("workshop", "The picture %s can't be read: %s", wanted.key, error ? error : "it is damaged");
    }

    codx_free(file);

    return pixels;
}

static int take_waiting(web_picture_t* copy)
{
    int found = -1;

    spin_lock(&g_lock);

    for (int i = 0; i < PICTURES_MAX; ++i)
        if (g_list[i].state == picture_state::Waiting && (found < 0 || g_list[i].used < g_list[found].used))
            found = i;

    if (found >= 0)
    {
        g_list[found].state = picture_state::Loading;
        *copy = g_list[found];
    }

    spin_unlock(&g_lock);

    return found;
}

static void* picture_thread(void*)
{
    http_t* const http = http_create(stopped);

    while (http && !stopped())
    {
        web_picture_t wanted;
        const int index = take_waiting(&wanted);

        if (index < 0)
        {
            sceKernelUsleep(IDLE_US);
            continue;
        }

        uint32_t* const pixels = fetch(http, wanted);

        spin_lock(&g_lock);
        g_list[index].pixels = pixels;
        g_list[index].state = pixels ? picture_state::Ready : picture_state::Failed;
        spin_unlock(&g_lock);
    }

    http_free(http);
    __sync_fetch_and_sub(&g_running, 1);

    return nullptr;
}

void t7_workshop::pictures_start()
{
    g_stop = false;

    for (thread_t& thread : g_threads)
    {
        __sync_fetch_and_add(&g_running, 1);

        if (!thread_begin(&thread, picture_thread, "codx_pictures"))
            __sync_fetch_and_sub(&g_running, 1);
    }
}

bool t7_workshop::pictures_ended()
{
    return !g_running;
}

void t7_workshop::pictures_again()
{
    spin_lock(&g_lock);

    for (web_picture_t& picture : g_list)
        if (picture.state == picture_state::Shown)
            picture.state = picture_state::Ready;

    spin_unlock(&g_lock);
}

void t7_workshop::pictures_stop()
{
    g_stop = true;
}

void t7_workshop::pictures_free()
{
    for (thread_t& thread : g_threads)
        thread_end(&thread);

    spin_lock(&g_lock);

    for (web_picture_t& picture : g_list)
    {
        codx_free(picture.pixels);
        picture = {};
    }

    spin_unlock(&g_lock);
}

void t7_workshop::pictures_forget_waiting(bool failed)
{
    spin_lock(&g_lock);

    for (web_picture_t& picture : g_list)
        if (picture.state == picture_state::Waiting || (failed && picture.state == picture_state::Failed))
            picture = {};

    spin_unlock(&g_lock);
}

void t7_workshop::pictures_want(const char* key, const char* url, int width, int height)
{
    uint32_t* old = nullptr;

    if (!url[0])
        return;

    spin_lock(&g_lock);

    web_picture_t* slot = nullptr;
    bool known = false;

    for (web_picture_t& picture : g_list)
    {
        if (picture.state != picture_state::Free && !strcmp(picture.key, key))
        {
            picture.used = ++g_use;
            known = true;
            break;
        }

        if (picture.state == picture_state::Loading)
            continue;

        if (!slot || (slot->state != picture_state::Free && (picture.state == picture_state::Free || picture.used < slot->used)))
            slot = &picture;
    }

    if (!known && slot)
    {
        old = slot->pixels;
        *slot = {};
        str_copy(slot->key, sizeof(slot->key), key);

        if (url[0] == '/')
            str_copy(slot->url, sizeof(slot->url), url);
        else
            snprintf(slot->url, sizeof(slot->url), "%s?imw=%d&imh=%d&ima=fit&impolicy=Letterbox&letterbox=false", url, width, height);

        slot->width = width;
        slot->height = height;
        slot->used = ++g_use;
        slot->state = picture_state::Waiting;
    }

    spin_unlock(&g_lock);
    codx_free(old);
}

void t7_workshop::pictures_put(const char* key, uint32_t* pixels, int width, int height)
{
    web_picture_t* slot = nullptr;
    uint32_t* old = pixels;

    spin_lock(&g_lock);

    for (web_picture_t& picture : g_list)
        if (picture.state != picture_state::Loading && (!slot || (slot->state != picture_state::Free && (picture.state == picture_state::Free || picture.used < slot->used))))
            slot = &picture;

    if (slot)
    {
        old = slot->pixels;
        *slot = {};
        str_copy(slot->key, sizeof(slot->key), key);
        slot->width = width;
        slot->height = height;
        slot->pixels = pixels;
        slot->used = ++g_use;
        slot->state = picture_state::Ready;
    }

    spin_unlock(&g_lock);
    codx_free(old);
}

bool t7_workshop::pictures_take(char* key, size_t size)
{
    bool found = false;

    spin_lock(&g_lock);

    for (int i = 0; i < PICTURES_MAX && !found; ++i)
    {
        if (g_list[i].state != picture_state::Ready)
            continue;

        g_list[i].state = picture_state::Shown;
        str_copy(key, size, g_list[i].key);
        found = true;
    }

    spin_unlock(&g_lock);

    return found;
}

static web_picture_t* find_picture(const char* request)
{
    const char* const key = request + sizeof(T7_WORKSHOP_PICTURE) - 1;

    for (web_picture_t& picture : g_list)
        if (picture.pixels && !strcmp(picture.key, key))
            return &picture;

    return nullptr;
}

bool t7_workshop_picture_size(const char* request, int* width, int* height)
{
    spin_lock(&g_lock);

    web_picture_t* const picture = find_picture(request);

    if (picture)
    {
        *width = picture->width;
        *height = picture->height;
        picture->used = ++g_use;
    }

    spin_unlock(&g_lock);

    return picture != nullptr;
}

bool t7_workshop_picture_draw(const char* request, uint8_t* pixels, int width, int height, int pitch)
{
    spin_lock(&g_lock);

    const web_picture_t* const picture = find_picture(request);
    const bool fits = picture && picture->width == width && picture->height == height;

    for (int y = 0; fits && y < height; ++y)
        memcpy(pixels + (size_t)y * (size_t)pitch * 4, picture->pixels + (size_t)y * (size_t)width, (size_t)width * 4);

    spin_unlock(&g_lock);

    return fits;
}
