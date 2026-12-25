#include "includes.hpp"

#include "third_party/7zip/C/7zTypes.h"
#include "third_party/7zip/C/ZstdDec.h"

static constexpr uint32_t SECTION_FILES = 0x71F617D0;
static constexpr uint32_t SECTION_INFO = 0x1F4812BE;
static constexpr uint32_t FLAG_FOLDER = 64;
static constexpr uint32_t FLAG_LINK = 512;
static constexpr size_t MANIFEST_MAX = 32 * 1024 * 1024;
static constexpr size_t NAME_MAX_SIZE = 512;
static constexpr size_t ZSTD_HEAD = 8;
static constexpr size_t ZSTD_TAIL = 15;
static constexpr size_t LZMA_HEAD = 7;
static constexpr size_t LZMA_TAIL = 10;
static constexpr int STATUS_OK = 200;

static void* unpack_alloc(ISzAllocPtr, size_t size)
{
    return codx_malloc(size);
}

static void unpack_free(ISzAllocPtr, void* address)
{
    codx_free(address);
}

static const ISzAlloc g_alloc = { unpack_alloc, unpack_free };

static bool open_sealed(const aes256_t& key, uint8_t* data, size_t size, uint8_t** plain, size_t* plain_size)
{
    uint8_t iv[AES_BLOCK];

    if (size < AES_BLOCK * 2)
        return false;

    aes256_ecb_decrypt(key, data, iv);
    *plain = data + AES_BLOCK;

    return aes256_cbc_decrypt(key, iv, *plain, size - AES_BLOCK, plain_size);
}

static int base64_digit(uint8_t c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;

    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

static size_t base64_read(const uint8_t* text, size_t size, uint8_t* out, size_t out_size)
{
    uint32_t held = 0;
    int bits = 0;
    size_t at = 0;

    for (size_t i = 0; i < size; ++i)
    {
        const int digit = base64_digit(text[i]);

        if (digit < 0)
            continue;

        held = (held << 6) | (uint32_t)digit;
        bits += 6;

        if (bits < 8)
            continue;

        bits -= 8;

        if (at == out_size)
            return 0;

        out[at++] = (uint8_t)(held >> bits);
    }

    return at;
}

static bool safe_name(const char* name)
{
    if (!name[0] || name[0] == '/' || strchr(name, ':'))
        return false;

    for (const char* part = name; part;)
    {
        const size_t size = strcspn(part, "/");

        if (!size || (size == 1 && part[0] == '.') || (size == 2 && part[0] == '.' && part[1] == '.'))
            return false;

        part = part[size] ? part + size + 1 : nullptr;
    }

    return true;
}

static bool read_name(const aes256_t* key, const proto_field_t& field, char* out, size_t* size)
{
    uint8_t sealed[NAME_MAX_SIZE * 2];
    const uint8_t* text = field.data;
    size_t length = field.size;

    if (key)
    {
        uint8_t* plain = nullptr;
        const size_t packed = base64_read(field.data, field.size, sealed, sizeof(sealed));

        if (!packed || !open_sealed(*key, sealed, packed, &plain, &length))
            return false;

        text = plain;
    }

    while (length && !text[length - 1])
        --length;

    if (!length || length >= NAME_MAX_SIZE)
        return false;

    for (size_t i = 0; i < length; ++i)
        out[i] = text[i] == '\\' ? '/' : (char)text[i];

    out[length] = 0;
    *size = length + 1;

    return safe_name(out);
}

static bool read_chunk(const proto_field_t& field, uint32_t file, uint64_t file_size, depot_chunk_t* chunk)
{
    proto_in_t in = { field.data, field.data + field.size };
    proto_field_t part;
    bool named = false;

    memset(chunk, 0, sizeof(*chunk));
    chunk->file = file;

    while (proto_next(&in, &part))
    {
        if (part.id == 1 && part.size == SHA1_SIZE)
        {
            memcpy(chunk->id, part.data, SHA1_SIZE);
            named = true;
        }
        else if (part.id == 3)
        {
            chunk->offset = part.value;
        }
        else if (part.id == 4)
        {
            chunk->size = (uint32_t)part.value;
        }
        else if (part.id == 5)
        {
            chunk->packed = (uint32_t)part.value;
        }
    }

    return named && chunk->size && chunk->size <= DEPOT_CHUNK_MAX && chunk->offset <= file_size && chunk->size <= file_size - chunk->offset;
}

struct counts_t
{
    uint32_t files;
    uint32_t chunks;
    size_t   names;
};

static bool count_all(const uint8_t* data, size_t size, counts_t* counts)
{
    proto_in_t in = { data, data + size };
    proto_field_t field;

    *counts = {};

    while (proto_next(&in, &field))
    {
        if (field.id != 1 || !field.data)
            continue;

        proto_in_t inside = { field.data, field.data + field.size };
        proto_field_t part;

        ++counts->files;

        while (proto_next(&inside, &part))
        {
            if (part.id == 6)
                ++counts->chunks;
            else if (part.id == 1)
                counts->names += part.size + 1;
        }
    }

    return counts->files && in.at == in.end;
}

static bool read_files(const uint8_t* data, size_t size, const aes256_t* key, depot_list_t* list)
{
    proto_in_t in = { data, data + size };
    proto_field_t field;
    char* name_at = list->names;

    while (proto_next(&in, &field))
    {
        if (field.id != 1 || !field.data)
            continue;

        const uint32_t flags = (uint32_t)proto_find_number(field.data, field.size, 3, 0);
        const uint64_t file_size = proto_find_number(field.data, field.size, 2, 0);
        char name[NAME_MAX_SIZE];
        size_t name_size = 0;
        proto_field_t part;

        if (flags & FLAG_LINK)
            continue;

        if (!proto_find(field.data, field.size, 1, &part) || !read_name(key, part, name, &name_size))
        {
            log_warning("steam", "the file list has a name that can't be used, so it is refused");
            return false;
        }

        depot_file_t* const file = &list->files[list->file_count];

        memcpy(name_at, name, name_size);
        file->name = name_at;
        file->size = file_size;
        file->folder = (flags & FLAG_FOLDER) != 0;
        file->first = list->chunk_count;
        file->count = 0;
        name_at += name_size;

        proto_in_t inside = { field.data, field.data + field.size };

        while (!file->folder && proto_next(&inside, &part))
        {
            if (part.id != 6 || !part.data)
                continue;

            if (!read_chunk(part, list->file_count, file_size, &list->chunks[list->chunk_count]))
                return false;

            ++list->chunk_count;
            ++file->count;
        }

        std::sort(list->chunks + file->first, list->chunks + list->chunk_count, [](const depot_chunk_t& a, const depot_chunk_t& b) { return a.offset < b.offset; });

        if (!file->folder)
            list->size += file_size;

        ++list->file_count;
    }

    return list->file_count > 0;
}

static bool read_manifest(const uint8_t* data, size_t size, const uint8_t key[STEAM_KEY], depot_list_t* list)
{
    const uint8_t* files = nullptr;
    size_t files_size = 0;
    bool sealed = false;

    for (size_t at = 0; at + 8 <= size;)
    {
        const uint32_t kind = read_u32(data + at);
        const size_t length = read_u32(data + at + 4);

        if (length > size - at - 8)
            break;

        if (kind == SECTION_FILES)
        {
            files = data + at + 8;
            files_size = length;
        }
        else if (kind == SECTION_INFO)
        {
            sealed = proto_find_number(data + at + 8, length, 4, 0) != 0;
        }

        at += 8 + length;
    }

    counts_t counts;

    if (!files || !count_all(files, files_size, &counts))
        return false;

    list->files = (depot_file_t*)codx_malloc(counts.files * sizeof(depot_file_t));
    list->chunks = (depot_chunk_t*)codx_malloc((counts.chunks + 1) * sizeof(depot_chunk_t));
    list->names = (char*)codx_malloc(counts.names);

    if (!list->files || !list->chunks || !list->names)
        return false;

    aes256_t schedule;

    aes256_decrypt_key(&schedule, key);

    return read_files(files, files_size, sealed ? &schedule : nullptr, list);
}

bool depot_list(http_t* http, const steam_hosts_t& hosts, uint32_t depot, uint64_t manifest, uint64_t code, const uint8_t key[STEAM_KEY], depot_list_t* out)
{
    bool done = false;

    memset(out, 0, sizeof(*out));

    for (int i = 0; i < hosts.count && !done; ++i)
    {
        char url[HTTP_URL_SIZE];
        size_t packed_size = 0;
        size_t size = 0;

        snprintf(url, sizeof(url), "https://%s/depot/%u/manifest/%llu/5/%llu", hosts.names[i], (unsigned)depot, (unsigned long long)manifest, (unsigned long long)code);

        const int status = http_get(http, url);

        if (status != STATUS_OK)
        {
            log_warning("steam", "%s answered %d for the file list", hosts.names[i], status);
            continue;
        }

        uint8_t* const packed = http_body(http, MANIFEST_MAX, &packed_size);

        if (packed && zip_first_size(packed, packed_size, &size) && size && size <= MANIFEST_MAX)
        {
            uint8_t* const plain = (uint8_t*)codx_malloc(size);
            size_t written = 0;

            if (plain && zip_first(packed, packed_size, plain, size, &written))
                done = read_manifest(plain, written, key, out);

            codx_free(plain);
        }

        codx_free(packed);

        if (!done)
        {
            depot_list_free(out);
            log_warning("steam", "the file list from %s could not be read", hosts.names[i]);
        }
    }

    return done;
}

void depot_list_free(depot_list_t* list)
{
    codx_free(list->files);
    codx_free(list->chunks);
    codx_free(list->names);
    memset(list, 0, sizeof(*list));
}

static bool unpack_zstd(depot_unpacker_t* unpacker, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size)
{
    if (!unpacker->zstd)
        unpacker->zstd = ZstdDec_Create(&g_alloc, &g_alloc);

    unpacker->no_memory = !unpacker->zstd;

    if (unpacker->no_memory)
        return false;

    const CZstdDecHandle decoder = (CZstdDecHandle)unpacker->zstd;
    CZstdDecState state;

    ZstdDec_Init(decoder);
    ZstdDecState_Clear(&state);
    state.disableHash = 1;
    state.outSize_Defined = 1;
    state.outSize = out_size;
    state.inBuf = in;
    state.inLim = in_size;
    state.outBuf_fromCaller = out;
    state.outBufSize_fromCaller = out_size;

    for (;;)
    {
        const size_t in_before = state.inPos;
        const uint64_t out_before = state.outProcessed;

        const SRes result = ZstdDec_Decode(decoder, &state);

        unpacker->no_memory = result == SZ_ERROR_MEM;

        if (result != SZ_OK)
            return false;

        if (state.status == ZSTD_STATUS_FINISHED_FRAME)
            return state.outProcessed == out_size;

        if (state.inPos == in_before && state.outProcessed == out_before)
            return state.outProcessed == out_size;
    }
}

bool depot_unpack(depot_unpacker_t* unpacker, const aes256_t& key, uint8_t* packed, size_t size, uint8_t* out, size_t out_size, const uint8_t id[SHA1_SIZE])
{
    uint8_t* plain = nullptr;
    uint8_t digest[SHA1_SIZE];
    size_t length = 0;
    size_t written = 0;
    bool ok = false;

    unpacker->no_memory = false;

    if (!open_sealed(key, packed, size, &plain, &length))
        return false;

    if (length > ZSTD_HEAD + ZSTD_TAIL && !memcmp(plain, "VSZa", 4))
        ok = unpack_zstd(unpacker, plain + ZSTD_HEAD, length - ZSTD_HEAD - ZSTD_TAIL, out, out_size);
    else if (length > LZMA_HEAD + LZMA_TAIL && !memcmp(plain, "VZa", 3))
    {
        ok = lzma_unpack(&unpacker->lzma, plain + LZMA_HEAD, length - LZMA_HEAD - LZMA_TAIL, out, out_size);
        unpacker->no_memory = unpacker->lzma.no_memory;
    }
    else if (length > 4 && !memcmp(plain, "PK\x03\x04", 4))
        ok = zip_first(plain, length, out, out_size, &written) && written == out_size;

    if (!ok)
        return false;

    sha1(out, out_size, digest);

    return !memcmp(digest, id, SHA1_SIZE);
}

void depot_unpacker_free(depot_unpacker_t* unpacker)
{
    if (unpacker->zstd)
        ZstdDec_Destroy((CZstdDecHandle)unpacker->zstd);

    unpacker->zstd = nullptr;
    lzma_unpacker_free(&unpacker->lzma);
}
