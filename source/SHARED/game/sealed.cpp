#include "includes.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/game/sealed.hpp"

static constexpr size_t PATH_BUFFER = 256;

static bool open_sealed(const char* path, const char* label, uint32_t version, uint8_t* plain, uint8_t* sealed, size_t size)
{
    size_t sealed_size = 0;
    size_t plain_size = 0;
    uint32_t found = 0;

    if (!file_read(path, sealed, size + SEAL_OVERHEAD, &sealed_size) || !seal_open(label, iw_user_id(), sealed, sealed_size, plain, size, &plain_size) || plain_size != size)
        return false;

    memcpy(&found, plain, sizeof(found));
    return found == version;
}

bool iw_sealed_load(const char* tag, const char* file, const char* label, uint32_t version, void* out, size_t size)
{
    char path[PATH_BUFFER];

    if (!iw_user_file(file, path, sizeof(path)) || !file_exists(path))
        return false;

    uint8_t* const buffer = (uint8_t*)codx_malloc(size * 2 + SEAL_OVERHEAD);

    if (!buffer)
        return false;

    const bool opened = open_sealed(path, label, version, buffer, buffer + size, size);

    if (opened)
        memcpy(out, buffer, size);
    else
        log_warning(tag, "%s is damaged and is not used", path);

    codx_free(buffer);
    return opened;
}

bool iw_sealed_save(const char* tag, const char* file, const char* label, const void* data, size_t size)
{
    char path[PATH_BUFFER];

    if (!iw_user_file(file, path, sizeof(path)))
        return false;

    uint8_t* const buffer = (uint8_t*)codx_malloc(size + SEAL_OVERHEAD);
    const size_t sealed = buffer ? seal_pack(label, iw_user_id(), data, size, buffer, size + SEAL_OVERHEAD) : 0;
    const bool saved = sealed && file_write_atomic(path, buffer, sealed);

    codx_free(buffer);

    if (!saved)
        log_warning(tag, "could not save %s", path);

    return saved;
}

void iw_sealed_remove(const char* file)
{
    char path[PATH_BUFFER];

    if (iw_user_file(file, path, sizeof(path)) && file_exists(path))
        file_remove(path);
}
