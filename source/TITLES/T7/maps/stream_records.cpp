#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

static constexpr int KEY_TAG_SHIFT = 61;
static constexpr uint64_t FNV_PRIME = 1099511628211ull;
static constexpr uint8_t FIELD_SEPARATOR = 0x1F;
static constexpr size_t STEM_HEX_MAX = 8;

match_t* t7_stream::g_matches = nullptr;
match_xpak_t* t7_stream::g_match_xpaks = nullptr;
uint32_t t7_stream::g_match_xpak_count = 0;
volatile bool t7_stream::g_matches_ready = false;

struct window_t
{
    int      fd;
    uint64_t end;
    uint64_t at;
    size_t   used;
    uint8_t* data;
};

uint64_t t7_stream::fnv(uint64_t hash, const void* data, size_t size)
{
    const uint8_t* const bytes = (const uint8_t*)data;

    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * FNV_PRIME;

    return hash;
}

uint64_t t7_stream::identity(const record_t* r, uint64_t key, bool with_model)
{
    const uint8_t tag = (uint8_t)(key >> KEY_TAG_SHIFT);
    uint64_t h = FNV_BASIS;

    h = fnv(h, r->type.text, r->type.length);
    h = fnv(h, &FIELD_SEPARATOR, 1);
    h = fnv(h, r->name.text, r->name.length);
    h = fnv(h, &FIELD_SEPARATOR, 1);

    if (with_model)
    {
        h = fnv(h, r->model.text, r->model.length);
        h = fnv(h, &FIELD_SEPARATOR, 1);
    }

    return fnv(h, &tag, 1);
}

static bool is_hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static const char* const MAP_OWN_TYPES[] = { "skybox", "probeVolume", "reflectionProbes", "SST" };

uint64_t t7_stream::stem_identity(const record_t* r, uint64_t key)
{
    const char* const text = r->name.text;
    size_t at = r->name.length;
    size_t digits = 0;

    while (at && digits <= STEM_HEX_MAX && is_hex(text[at - 1]))
    {
        --at;
        ++digits;
    }

    if (!digits || digits > STEM_HEX_MAX || !at || (text[at - 1] != '#' && text[at - 1] != '_'))
        return 0;

    for (const char* own : MAP_OWN_TYPES)
        if (r->type.length == strlen(own) && !strncmp(r->type.text, own, r->type.length))
            return 0;

    const uint8_t tag = (uint8_t)(key >> KEY_TAG_SHIFT);
    uint64_t h = FNV_BASIS;

    h = fnv(h, r->type.text, r->type.length);
    h = fnv(h, &FIELD_SEPARATOR, 1);
    h = fnv(h, text, at);
    h = fnv(h, &FIELD_SEPARATOR, 1);
    return fnv(h, &tag, 1);
}

static size_t shape_field(const char* key, size_t length)
{
    for (size_t i = 0; i < SHAPE_FIELD_COUNT; ++i)
        if (strlen(SHAPE_FIELDS[i]) == length && !memcmp(SHAPE_FIELDS[i], key, length))
            return i;

    return SHAPE_FIELD_COUNT;
}

uint64_t t7_stream::shape_of(const record_t* r)
{
    uint64_t h = FNV_BASIS;
    bool any = false;

    for (size_t i = 0; i < SHAPE_FIELD_COUNT; ++i)
    {
        if (r->shape[i].text)
        {
            h = fnv(h, r->shape[i].text, r->shape[i].length);
            any = true;
        }

        h = fnv(h, &FIELD_SEPARATOR, 1);
    }

    return any ? h : 0;
}

static bool same_shape(uint64_t wanted, uint64_t offered)
{
    return !wanted || !offered || wanted == offered;
}

static uint32_t first_stem(const scan_t* scan, uint64_t stem)
{
    uint32_t low = 0;
    uint32_t high = stem ? scan->stem_count : 0;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (scan->stems[middle].stem < stem)
            low = middle + 1;
        else
            high = middle;
    }

    return stem && low < scan->stem_count && scan->stems[low].stem == stem ? low : scan->stem_count;
}

static uint32_t first_named(const scan_t* scan, uint64_t name_only)
{
    uint32_t low = 0;
    uint32_t high = scan->count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (scan->wanted[middle].name_only < name_only)
            low = middle + 1;
        else
            high = middle;
    }

    return low < scan->count && scan->wanted[low].name_only == name_only ? low : scan->count;
}

static void offer_match(scan_t* scan, const match_t& m, uint32_t stem_at, uint32_t named_at)
{
    for (uint32_t i = stem_at; i < scan->stem_count && scan->stems[i].stem == m.stem; ++i)
    {
        wanted_t& w = scan->wanted[scan->stems[i].index];

        if (w.tier || m.size != w.size || !same_shape(w.shape, m.shape))
            continue;

        w.best = m.key;
        w.tier = TIER_STEM;
        w.size_ok = true;
    }

    if (named_at >= scan->count)
        return;

    for (uint32_t i = named_at; i < scan->count && scan->wanted[i].name_only == m.name_only; ++i)
    {
        wanted_t& w = scan->wanted[i];
        const int tier = m.full == w.full ? TIER_FULL : TIER_NAME;
        const bool shape_ok = same_shape(w.shape, m.shape);
        const bool size_ok = (m.size == w.size || (w.stored && m.size == w.stored)) && shape_ok;

        if (!size_ok)
            continue;

        if (tier > w.tier || (tier == w.tier && !w.size_ok))
        {
            w.best = m.key;
            w.tier = tier;
            w.size_ok = true;
        }
    }
}

void t7_stream::parse_record(const char* text, size_t length, record_t* out)
{
    memset(out, 0, sizeof(*out));

    bool have_type = false;
    bool have_name = false;
    bool have_model = false;
    size_t at = 0;

    while (at < length)
    {
        size_t end = at;

        while (end < length && text[end] != '\n')
            ++end;

        size_t colon = at;

        while (colon < end && text[colon] != ':')
            ++colon;

        if (colon < end)
        {
            size_t key_start = at;
            size_t key_end = colon;
            size_t value_start = colon + 1;
            size_t value_end = end;

            while (key_start < key_end && is_line_blank(text[key_start]))
                ++key_start;

            while (key_end > key_start && is_line_blank(text[key_end - 1]))
                --key_end;

            while (value_start < value_end && is_line_blank(text[value_start]))
                ++value_start;

            while (value_end > value_start && is_line_blank(text[value_end - 1]))
                --value_end;

            const char* const key = text + key_start;
            const size_t key_length = key_end - key_start;
            const field_t value = { text + value_start, value_end - value_start };

            if (key_length == 4 && !memcmp(key, "type", 4) && !have_type)
            {
                out->type = value;
                have_type = true;
            }
            else if (key_length == 4 && !memcmp(key, "name", 4) && !have_name)
            {
                out->name = value;
                have_name = true;
            }
            else if (key_length == 5 && !memcmp(key, "model", 5) && !have_model)
            {
                out->model = value;
                have_model = true;
            }
            else if (shape_field(key, key_length) < SHAPE_FIELD_COUNT && !out->shape[shape_field(key, key_length)].text)
            {
                out->shape[shape_field(key, key_length)] = value;
            }
            else if (key_length > 4 && !memcmp(key, "size", 4))
            {
                int64_t number = 0;

                for (size_t i = 0; i < value.length && value.text[i] >= '0' && value.text[i] <= '9'; ++i)
                    number = number * 10 + (value.text[i] - '0');

                out->size += number;
            }
        }

        at = end + 1;
    }
}

static const uint8_t* window_at(window_t* w, uint64_t at, size_t size)
{
    if (at + size > w->end || size > WINDOW)
        return nullptr;

    if (at >= w->at && at + size <= w->at + w->used)
        return w->data + (at - w->at);

    const uint64_t left = w->end - at;
    const size_t want = left < WINDOW ? (size_t)left : WINDOW;

    if (!read_fd((void*)(intptr_t)w->fd, at, w->data, want))
        return nullptr;

    w->at = at;
    w->used = want;

    return w->data;
}

bool t7_stream::next_name(const char* text, size_t length, size_t* at, field_t* out)
{
    while (*at < length)
    {
        size_t start = *at;
        size_t end = start;

        while (end < length && text[end] != '\n')
            ++end;

        *at = end + 1;

        while (start < end && is_line_blank(text[start]))
            ++start;

        if (end - start <= 5 || memcmp(text + start, "name:", 5))
            continue;

        size_t value_start = start + 5;
        size_t value_end = end;

        while (value_start < value_end && is_line_blank(text[value_start]))
            ++value_start;

        while (value_end > value_start && is_line_blank(text[value_end - 1]))
            --value_end;

        if (value_end > value_start)
        {
            *out = field_t { text + value_start, value_end - value_start };
            return true;
        }
    }

    return false;
}

static void offer_named(scan_t* scan, const xpak_t* xpak, uint64_t key, const record_t& r);

static void offer(scan_t* scan, const xpak_t* xpak, uint64_t key, const char* text, size_t length)
{
    record_t r;

    parse_record(text, length, &r);

    if (!r.name.length)
        return;

    size_t at = 0;
    field_t name;

    while (next_name(text, length, &at, &name))
    {
        r.name = name;
        offer_named(scan, xpak, key, r);
    }
}

static void offer_named(scan_t* scan, const xpak_t* xpak, uint64_t key, const record_t& r)
{
    match_t m = {};

    m.key = key;
    m.stem = stem_identity(&r, key);
    m.name_only = identity(&r, key, false);

    const uint32_t stem_at = first_stem(scan, m.stem);
    const uint32_t named_at = first_named(scan, m.name_only);
    xpak_entry_t entry;

    if ((stem_at >= scan->stem_count && named_at >= scan->count) || !t7_xpak_find(xpak, key, &entry))
        return;

    m.full = identity(&r, key, true);
    m.shape = shape_of(&r);
    m.size = r.size;
    offer_match(scan, m, stem_at, named_at);
}

bool t7_stream::scan_xpak(const char* asked, scan_t* scan, uint8_t* buffer, bool scratch)
{
    char path[PATH_SIZE];

    str_copy(path, sizeof(path), asked);
    collapse_slashes(path);

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
    {
        log_warning("maps", "Couldn't open %s", path);
        return false;
    }

    xpak_t xpak;
    char error[XPAK_ERROR_SIZE];

    const bool opened = scratch ? t7_xpak_open_scratch(&xpak, read_fd, (void*)(intptr_t)fd, error, sizeof(error))
                                : t7_xpak_open(&xpak, read_fd, (void*)(intptr_t)fd, error, sizeof(error));

    if (!opened)
    {
        log_warning("maps", "Couldn't read %s: %s", path, error);
        sceKernelClose(fd);
        return false;
    }

    if (xpak.entry_count)
    {
        window_t w = { fd, xpak.index_data.offset + xpak.index_data.size, 0, 0, buffer };
        uint64_t at = xpak.index_data.offset;

        while (at + 16 <= w.end)
        {
            const uint8_t* const head = window_at(&w, at, 16);

            if (!head)
                break;

            const uint64_t key = *(const uint64_t*)head;
            const uint64_t length = *(const uint64_t*)(head + 8);

            if (length > w.end - at - 16)
                break;

            if (length && length <= WINDOW)
            {
                const uint8_t* const text = window_at(&w, at + 16, (size_t)length);

                if (!text)
                    break;

                offer(scan, &xpak, key, (const char*)text, (size_t)length);
            }

            at += 16 + length;
        }
    }

    t7_xpak_close(&xpak);
    sceKernelClose(fd);

    return true;
}

bool t7_stream::scan_matches(const char* asked, scan_t* scan)
{
    if (!g_matches_ready)
        return false;

    char path[PATH_SIZE];

    str_copy(path, sizeof(path), asked);
    collapse_slashes(path);

    for (uint32_t i = 0; i < g_match_xpak_count; ++i)
    {
        const match_xpak_t& x = g_match_xpaks[i];

        if (strcasecmp(x.path, path))
            continue;

        for (uint32_t k = 0; k < x.count; ++k)
        {
            const match_t& m = g_matches[x.first + k];

            offer_match(scan, m, first_stem(scan, m.stem), first_named(scan, m.name_only));
        }

        return true;
    }

    return false;
}
