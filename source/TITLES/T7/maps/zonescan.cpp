#include "TITLES/T7/includes.hpp"

enum list_stage_t
{
    STAGE_HEADER,
    STAGE_STRING_CELLS,
    STAGE_STRING_TEXT,
    STAGE_DEPEND_CELLS,
    STAGE_DEPEND_TEXT,
    STAGE_ASSETS,
    STAGE_DONE,
    STAGE_BAD,
};

struct list_parser_t
{
    list_stage_t stage;
    uint8_t      pending[48];
    size_t       pending_size;
    bool         has_strings;
    bool         has_depends;
    bool         has_assets;
    uint32_t     cells_left;
    uint32_t     texts_left;
    uint32_t     assets_left;
    zone_scan_t* out;
};

static constexpr uint64_t ZONE_MAGIC = 0x3030303066664154ull;
static constexpr size_t HEADER_VERSION = 8;
static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr size_t HEADER_ENCRYPTED = 15;
static constexpr size_t HEADER_ZONE_SIZE = 0x90;
static constexpr size_t LIST_HEADER = 48;
static constexpr size_t STRING_CELL = 8;
static constexpr size_t ASSET_ENTRY = 16;
static constexpr uint32_t LIST_COUNT_MAX = 0x400000;

static bool gather(list_parser_t* parser, const uint8_t** data, size_t* size, size_t want)
{
    while (parser->pending_size < want && *size)
    {
        const size_t room = want - parser->pending_size;
        const size_t now = *size < room ? *size : room;

        memcpy(parser->pending + parser->pending_size, *data, now);
        parser->pending_size += now;
        *data += now;
        *size -= now;
    }

    if (parser->pending_size < want)
        return false;

    parser->pending_size = 0;

    return true;
}

static void next_after_strings(list_parser_t* parser)
{
    if (parser->has_depends && parser->out->depend_count)
    {
        parser->stage = STAGE_DEPEND_CELLS;
        parser->cells_left = parser->out->depend_count;
        parser->texts_left = 0;
        return;
    }

    parser->stage = parser->has_assets && parser->assets_left ? STAGE_ASSETS : STAGE_DONE;
}

static void next_after_depends(list_parser_t* parser)
{
    parser->stage = parser->has_assets && parser->assets_left ? STAGE_ASSETS : STAGE_DONE;
}

static void parse_header(list_parser_t* parser)
{
    zone_scan_t* const out = parser->out;
    const uint8_t* const header = parser->pending;

    out->string_count = read_u32(header);
    out->depend_count = read_u32(header + 0x10);
    out->asset_count = read_u32(header + 0x20);
    parser->has_strings = read_u64(header + 8) != 0;
    parser->has_depends = read_u64(header + 0x18) != 0;
    parser->has_assets = read_u64(header + 0x28) != 0;
    parser->assets_left = out->asset_count;

    if (out->string_count > LIST_COUNT_MAX || out->depend_count > LIST_COUNT_MAX || out->asset_count > LIST_COUNT_MAX)
    {
        parser->stage = STAGE_BAD;
        return;
    }

    if (parser->has_strings && out->string_count)
    {
        parser->stage = STAGE_STRING_CELLS;
        parser->cells_left = out->string_count;
        parser->texts_left = 0;
        return;
    }

    next_after_strings(parser);
}

static void skip_texts(list_parser_t* parser, const uint8_t** data, size_t* size)
{
    while (parser->texts_left && *size)
    {
        const uint8_t* const end = (const uint8_t*)memchr(*data, 0, *size);

        if (!end)
        {
            *data += *size;
            *size = 0;
            return;
        }

        const size_t used = (size_t)(end - *data) + 1;

        *data += used;
        *size -= used;
        --parser->texts_left;
    }
}

static void feed(list_parser_t* parser, const uint8_t* data, size_t size)
{
    while (size && parser->stage != STAGE_DONE && parser->stage != STAGE_BAD)
    {
        switch (parser->stage)
        {
        case STAGE_HEADER:
            if (gather(parser, &data, &size, LIST_HEADER))
                parse_header(parser);
            break;
        case STAGE_STRING_CELLS:
        case STAGE_DEPEND_CELLS:
            while (parser->cells_left && gather(parser, &data, &size, STRING_CELL))
            {
                if (read_u64(parser->pending) == ~0ull)
                    ++parser->texts_left;

                --parser->cells_left;
            }

            if (!parser->cells_left)
                parser->stage = parser->stage == STAGE_STRING_CELLS ? STAGE_STRING_TEXT : STAGE_DEPEND_TEXT;
            break;
        case STAGE_STRING_TEXT:
        case STAGE_DEPEND_TEXT:
            skip_texts(parser, &data, &size);

            if (!parser->texts_left)
            {
                if (parser->stage == STAGE_STRING_TEXT)
                    next_after_strings(parser);
                else
                    next_after_depends(parser);
            }
            break;
        case STAGE_ASSETS:
            while (parser->assets_left && gather(parser, &data, &size, ASSET_ENTRY))
            {
                const uint32_t type = read_u32(parser->pending);

                ++parser->out->type_counts[type < (uint32_t)ZONE_TYPE_SLOTS ? type : (uint32_t)ZONE_TYPE_SLOTS - 1];
                --parser->assets_left;
            }

            if (!parser->assets_left)
                parser->stage = STAGE_DONE;
            break;
        default:
            return;
        }
    }

    if (parser->stage == STAGE_HEADER || parser->stage == STAGE_DONE || parser->stage == STAGE_BAD)
        return;

    if ((parser->stage == STAGE_STRING_TEXT || parser->stage == STAGE_DEPEND_TEXT) && !parser->texts_left)
    {
        if (parser->stage == STAGE_STRING_TEXT)
            next_after_strings(parser);
        else
            next_after_depends(parser);
    }
}

static bool fail(zone_scan_t* out, const char* reason)
{
    str_copy(out->error, sizeof(out->error), reason);
    out->ok = false;

    return false;
}

static bool scan_list(zone_stream_t* stream, zone_scan_t* out)
{
    list_parser_t parser;
    const uint8_t* data;
    size_t size;

    memset(&parser, 0, sizeof(parser));
    parser.stage = STAGE_HEADER;
    parser.out = out;
    memset(out->type_counts, 0, sizeof(out->type_counts));

    while (parser.stage != STAGE_DONE && parser.stage != STAGE_BAD && t7_zone_stream_chunk(stream, &data, &size))
    {
        feed(&parser, data, size);
        t7_zone_stream_consume(stream, size);
    }

    if (parser.stage == STAGE_BAD)
        return fail(out, "the asset list is damaged");

    if (parser.stage != STAGE_DONE)
        return fail(out, stream->failed ? stream->error : "the asset list does not fit in the file");

    out->ok = true;

    return true;
}

bool t7_zone_header_magic(const uint8_t* header)
{
    return header && read_u64(header) == ZONE_MAGIC;
}

bool t7_zone_file_ported(const char* path)
{
    const int fd = path && path[0] ? sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0) : -1;

    if (fd < 0)
        return false;

    uint8_t header[ZONE_HEADER_PLATFORM + 1] = {};
    const bool read = sceKernelRead(fd, header, sizeof(header)) == (ssize_t)sizeof(header);

    sceKernelClose(fd);

    return read && t7_zone_header_magic(header) && header[ZONE_HEADER_PLATFORM] != ZONE_PLATFORM_PC;
}

bool t7_zone_scan(const char* path, zone_scan_t* out)
{
    zone_stream_t stream;

    memset(out, 0, sizeof(*out));

    const bool opened = t7_zone_stream_open(&stream, path);
    const uint8_t* const header = stream.header;

    out->file_size = stream.file_size;

    if (opened || t7_zone_header_magic(header))
    {
        out->version = read_u32(header + HEADER_VERSION);
        out->server = header[ZONE_HEADER_SERVER];
        out->compression = header[HEADER_COMPRESSION];
        out->platform = header[ZONE_HEADER_PLATFORM];
        out->encrypted = header[HEADER_ENCRYPTED];
        out->zone_size = read_u64(header + HEADER_ZONE_SIZE);
        memcpy(out->checksum, header + ZONE_HEADER_CHECKSUM, sizeof(out->checksum));
        memcpy(out->name, header + ZONE_HEADER_NAME, sizeof(out->name) - 1);
        out->name[sizeof(out->name) - 1] = 0;
    }

    const bool ok = opened ? scan_list(&stream, out) : fail(out, stream.error);

    t7_zone_stream_close(&stream);

    return ok;
}

const char* t7_zone_type_name(int type)
{
    static char unknown[16];

    if (type >= 0 && type < ZONE_TYPE_COUNT)
    {
        const uintptr_t table = (uintptr_t)get_base_address() + t7_addr::assets::g_assetNames;
        const char* const name = *(const char* const*)(table + (uintptr_t)type * sizeof(uintptr_t));

        if (name)
            return name;
    }

    snprintf(unknown, sizeof(unknown), "type %d", type);

    return unknown;
}
