#include "includes.hpp"

static constexpr char ASSET_PREFIX[] = "ui/";
static constexpr size_t ASSET_PREFIX_SIZE = sizeof(ASSET_PREFIX) - 1;
static constexpr size_t PATH_BUFFER = 512;

struct lua_slot_t
{
    char       asset[LUA_FILE_ASSET_MAX];
    lua_file_t file;
    int32_t    length;
    bool       served;
};

struct lua_files_t
{
    volatile int lock;
    int          count;
    char         folder[PATH_BUFFER];
    lua_slot_t   slots[LUA_FILE_SLOTS];
};

static lua_files_t g_files;

static lua_slot_t* slot_named_locked(const char* asset)
{
    for (int i = 0; i < g_files.count; ++i)
        if (path_equals_nocase(g_files.slots[i].asset, asset))
            return &g_files.slots[i];

    return nullptr;
}

static lua_slot_t* slot_owning_locked(const void* asset)
{
    for (int i = 0; i < g_files.count; ++i)
        if ((const void*)&g_files.slots[i].file == asset)
            return &g_files.slots[i];

    return nullptr;
}

static bool candidate_path(char* out, size_t size, const char* relative)
{
    char folder[PATH_BUFFER];

    spin_lock(&g_files.lock);
    str_copy(folder, sizeof(folder), g_files.folder);
    spin_unlock(&g_files.lock);

    if (!path_is_relative(relative))
        return false;

    if (folder[0])
        return snprintf(out, size, "%s/%s", folder, relative) < (int)size;

    char leaf[PATH_BUFFER];

    return snprintf(leaf, sizeof(leaf), "%s/%s", LUA_FILE_FOLDER, relative) < (int)sizeof(leaf) && data_path(out, size, leaf);
}

static char* read_override(const char* asset, int32_t* length, char* used_path, size_t used_size)
{
    const char* candidates[] = { asset + ASSET_PREFIX_SIZE, asset };

    for (const char* relative : candidates)
    {
        char path[PATH_BUFFER];
        uint64_t size = 0;

        if (!candidate_path(path, sizeof(path), relative) || !file_size(path, &size))
            continue;

        if (!size || size > LUA_FILE_BYTES_MAX)
        {
            printf("[lua] %s is %s, not serving it\n", path, size ? "too large" : "empty");
            continue;
        }

        size_t got = 0;
        char* text = (char*)file_read_all(path, LUA_FILE_BYTES_MAX, &got);

        if (!text || !got)
        {
            codx_free(text);
            printf("[lua] %s could not be read\n", path);
            continue;
        }

        *length = (int32_t)got;
        str_copy(used_path, used_size, path);

        return text;
    }

    return nullptr;
}

const lua_file_t* lua_file_find(const char* asset)
{
    if (!asset || strncmp(asset, ASSET_PREFIX, ASSET_PREFIX_SIZE) || strlen(asset) >= LUA_FILE_ASSET_MAX)
        return nullptr;

    spin_lock(&g_files.lock);

    if (lua_slot_t* hit = slot_named_locked(asset))
    {
        hit->file.length = hit->length;
        hit->served = false;
        spin_unlock(&g_files.lock);
        return &hit->file;
    }

    const bool full = g_files.count >= LUA_FILE_SLOTS;

    spin_unlock(&g_files.lock);

    if (full)
        return nullptr;

    int32_t length = 0;
    char path[PATH_BUFFER];
    char* text = read_override(asset, &length, path, sizeof(path));

    if (!text)
        return nullptr;

    spin_lock(&g_files.lock);

    if (lua_slot_t* raced = slot_named_locked(asset))
    {
        spin_unlock(&g_files.lock);
        codx_free(text);
        return &raced->file;
    }

    if (g_files.count >= LUA_FILE_SLOTS)
    {
        spin_unlock(&g_files.lock);
        codx_free(text);
        return nullptr;
    }

    lua_slot_t* slot = &g_files.slots[g_files.count++];

    str_copy(slot->asset, sizeof(slot->asset), asset);
    slot->file.name = slot->asset;
    slot->file.length = length;
    slot->file.reserved = 0;
    slot->file.buffer = text;
    slot->length = length;
    slot->served = false;

    spin_unlock(&g_files.lock);

    printf("[lua] serving \"%s\" from %s (%d bytes), the fastfile copy is ignored\n", asset, path, (int)length);

    return &slot->file;
}

bool lua_file_owns(const void* asset)
{
    spin_lock(&g_files.lock);

    const bool owned = asset && slot_owning_locked(asset);

    spin_unlock(&g_files.lock);

    return owned;
}

const char* lua_file_feed(const void* asset, uint64_t* size)
{
    const char* buffer = nullptr;
    uint64_t length = 0;

    spin_lock(&g_files.lock);

    lua_slot_t* slot = asset ? slot_owning_locked(asset) : nullptr;

    if (slot && !slot->served)
    {
        slot->served = true;
        buffer = slot->file.buffer;
        length = (uint64_t)slot->length;
    }

    spin_unlock(&g_files.lock);

    if (size)
        *size = length;

    return buffer;
}

int lua_file_count()
{
    spin_lock(&g_files.lock);

    const int count = g_files.count;

    spin_unlock(&g_files.lock);

    return count;
}

void lua_file_flush()
{
    spin_lock(&g_files.lock);

    for (int i = 0; i < g_files.count; ++i)
    {
        codx_free((void*)g_files.slots[i].file.buffer);
        memset(&g_files.slots[i], 0, sizeof(lua_slot_t));
    }

    g_files.count = 0;

    spin_unlock(&g_files.lock);
}

bool lua_file_use_folder(const char* directory)
{
    if (directory && strlen(directory) + 1 >= sizeof(g_files.folder))
        return false;

    spin_lock(&g_files.lock);
    str_copy(g_files.folder, sizeof(g_files.folder), directory ? directory : "");
    spin_unlock(&g_files.lock);

    return true;
}

const lua_file_t* lua_file_copy_find(lua_file_copy_t* copies, int count, const char* asset)
{
    if (!copies || !asset)
        return nullptr;

    for (int i = 0; i < count; ++i)
    {
        lua_file_copy_t& copy = copies[i];

        if (!path_equals_nocase(copy.asset, asset))
            continue;

        copy.file.name = copy.asset;
        copy.file.length = (int32_t)(copy.end - copy.begin);
        copy.file.reserved = 0;
        copy.file.buffer = (const char*)copy.begin;

        if (__sync_bool_compare_and_swap(&copy.logged, 0, 1))
            printf("[lua] %s is not in this game, serving the PC copy (%d bytes)\n", copy.asset, (int)copy.file.length);

        return &copy.file;
    }

    return nullptr;
}
