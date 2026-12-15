#include "includes.hpp"

static constexpr int FILE_MODE = 0777;
static constexpr size_t PATH_BUFFER = 512;
static constexpr size_t COPY_CHUNK = 0x4000;
static constexpr size_t DIR_BUFFER = 0x4000;
static constexpr size_t DIRENT_HEADER = 8;

static bool write_fully(int fd, const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;

    for (size_t done = 0; done < size;)
    {
        const ssize_t written = sceKernelWrite(fd, bytes + done, size - done);

        if (written <= 0)
            return false;

        done += (size_t)written;
    }

    return true;
}

static bool read_fully(int fd, void* out, size_t capacity, size_t* size)
{
    uint8_t* bytes = (uint8_t*)out;
    size_t done = 0;

    while (done < capacity)
    {
        const ssize_t got = sceKernelRead(fd, bytes + done, capacity - done);

        if (got < 0)
            return false;

        if (got == 0)
            break;

        done += (size_t)got;
    }

    *size = done;
    return true;
}

static bool write_with(const char* path, int flags, const void* data, size_t size)
{
    if (!path || (!data && size))
        return false;

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_WRONLY | SCE_KERNEL_O_CREAT | flags, FILE_MODE);

    if (fd < 0)
        return false;

    const bool ok = write_fully(fd, data, size);
    sceKernelClose(fd);
    return ok;
}

static bool temp_path(char* out, size_t size, const char* path)
{
    return path && snprintf(out, size, "%s.tmp", path) < (int)size;
}

bool file_exists(const char* path)
{
    SceKernelStat st;
    return path && sceKernelStat(path, &st) == SCE_OK && SCE_KERNEL_S_ISREG(st.st_mode);
}

bool dir_exists(const char* path)
{
    SceKernelStat st;
    return path && sceKernelStat(path, &st) == SCE_OK && SCE_KERNEL_S_ISDIR(st.st_mode);
}

bool file_size(const char* path, uint64_t* size)
{
    SceKernelStat st;

    if (!path || !size || sceKernelStat(path, &st) != SCE_OK || !SCE_KERNEL_S_ISREG(st.st_mode))
        return false;

    *size = (uint64_t)st.st_size;
    return true;
}

bool file_read(const char* path, void* out, size_t capacity, size_t* size)
{
    if (!path || !out || !size)
        return false;

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return false;

    const bool ok = read_fully(fd, out, capacity, size);
    sceKernelClose(fd);
    return ok;
}

uint8_t* file_read_all(const char* path, size_t max_size, size_t* size)
{
    uint64_t length;

    if (!size || !file_size(path, &length) || length > max_size)
        return nullptr;

    uint8_t* data = (uint8_t*)codx_malloc((size_t)length + 1);

    if (!data)
        return nullptr;

    size_t got = 0;

    if (!file_read(path, data, (size_t)length, &got))
    {
        codx_free(data);
        return nullptr;
    }

    data[got] = 0;
    *size = got;
    return data;
}

bool file_write(const char* path, const void* data, size_t size)
{
    return write_with(path, SCE_KERNEL_O_TRUNC, data, size);
}

bool file_append(const char* path, const void* data, size_t size)
{
    return write_with(path, SCE_KERNEL_O_APPEND, data, size);
}

bool file_write_atomic(const char* path, const void* data, size_t size)
{
    char temp[PATH_BUFFER];

    if (!temp_path(temp, sizeof(temp), path) || (!data && size))
        return false;

    const int fd = sceKernelOpen(temp, SCE_KERNEL_O_WRONLY | SCE_KERNEL_O_CREAT | SCE_KERNEL_O_TRUNC, FILE_MODE);

    if (fd < 0)
        return false;

    const bool written = write_fully(fd, data, size);

    if (written)
        sceKernelFsync(fd);

    sceKernelClose(fd);

    if (!written || sceKernelRename(temp, path) != SCE_OK)
    {
        sceKernelUnlink(temp);
        return false;
    }

    return true;
}

static constexpr size_t ASYNC_STACK = 0x8000;

static volatile int g_async_busy = 0;
static uint8_t* g_async_data = nullptr;
static size_t g_async_capacity = 0;
static size_t g_async_size = 0;
static char g_async_path[PATH_BUFFER];

static void* async_writer(void*)
{
    const bool saved = file_write_atomic(g_async_path, g_async_data, g_async_size);

    if (!saved)
        printf("[file] could not save %s\n", g_async_path);

    __sync_lock_release(&g_async_busy);

    return nullptr;
}

bool file_write_atomic_async(const char* path, const void* data, size_t size)
{
    if (!path || !data || !size || strlen(path) >= sizeof(g_async_path) || __sync_lock_test_and_set(&g_async_busy, 1))
        return false;

    if (size > g_async_capacity)
    {
        uint8_t* const grown = (uint8_t*)pool_alloc(size);

        if (!grown)
        {
            __sync_lock_release(&g_async_busy);
            return false;
        }

        if (g_async_data)
            pool_free(g_async_data);

        g_async_data = grown;
        g_async_capacity = size;
    }

    memcpy(g_async_data, data, size);
    g_async_size = size;
    snprintf(g_async_path, sizeof(g_async_path), "%s", path);

    ScePthread thread;

    if (!thread_start(&thread, async_writer, "CoD-x save", ASYNC_STACK, true))
    {
        __sync_lock_release(&g_async_busy);
        return false;
    }

    return true;
}

bool file_copy(const char* from, const char* to)
{
    char temp[PATH_BUFFER];

    if (!from || !temp_path(temp, sizeof(temp), to))
        return false;

    const int in = sceKernelOpen(from, SCE_KERNEL_O_RDONLY, 0);

    if (in < 0)
        return false;

    const int out = sceKernelOpen(temp, SCE_KERNEL_O_WRONLY | SCE_KERNEL_O_CREAT | SCE_KERNEL_O_TRUNC, FILE_MODE);
    uint8_t* chunk = (uint8_t*)codx_malloc(COPY_CHUNK);
    bool ok = out >= 0 && chunk;

    while (ok)
    {
        const ssize_t got = sceKernelRead(in, chunk, COPY_CHUNK);

        if (got < 0)
            ok = false;
        else if (got == 0)
            break;
        else
            ok = write_fully(out, chunk, (size_t)got);
    }

    codx_free(chunk);
    sceKernelClose(in);

    if (out >= 0)
        sceKernelClose(out);

    if (!ok || sceKernelRename(temp, to) != SCE_OK)
    {
        sceKernelUnlink(temp);
        return false;
    }

    return true;
}

bool file_backup_once(const char* path)
{
    char backup[PATH_BUFFER];

    if (!path || snprintf(backup, sizeof(backup), "%s.bak", path) >= (int)sizeof(backup))
        return false;

    if (file_exists(backup))
        return true;

    return file_exists(path) && file_copy(path, backup);
}

bool file_remove(const char* path)
{
    return path && (sceKernelUnlink(path) == SCE_OK || !file_exists(path));
}

bool dir_make_all(const char* path)
{
    char buffer[PATH_BUFFER];

    if (!path || !path[0] || snprintf(buffer, sizeof(buffer), "%s", path) >= (int)sizeof(buffer))
        return false;

    for (char* at = buffer + 1; *at; ++at)
    {
        if (*at != '/')
            continue;

        *at = 0;
        sceKernelMkdir(buffer, FILE_MODE);
        *at = '/';
    }

    sceKernelMkdir(buffer, FILE_MODE);
    return dir_exists(buffer);
}

bool dir_each(const char* path, dir_fn callback, void* user)
{
    if (!path || !callback)
        return false;

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY | SCE_KERNEL_O_DIRECTORY, 0);

    if (fd < 0)
        return false;

    char* buffer = (char*)codx_malloc(DIR_BUFFER);

    if (!buffer)
    {
        sceKernelClose(fd);
        return false;
    }

    bool more = true;

    while (more)
    {
        const int got = sceKernelGetdents(fd, buffer, DIR_BUFFER);

        if (got <= 0)
            break;

        for (int at = 0; more && at + (int)DIRENT_HEADER <= got;)
        {
            const SceKernelDirent* entry = (const SceKernelDirent*)(buffer + at);

            if (entry->d_reclen < DIRENT_HEADER || at + entry->d_reclen > got)
            {
                more = false;
                break;
            }

            at += entry->d_reclen;

            if (entry->d_fileno == 0 || !strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
                continue;

            more = callback(entry->d_name, entry->d_type == SCE_KERNEL_DT_DIR, user);
        }
    }

    codx_free(buffer);
    sceKernelClose(fd);
    return true;
}

bool path_is_relative(const char* name)
{
    if (!name || !name[0] || name[0] == '/' || name[0] == '\\' || strchr(name, ':'))
        return false;

    size_t part = 0;

    for (const char* p = name;; ++p)
    {
        const char c = *p;

        if (c == '/' || c == '\\' || !c)
        {
            if (!part || (part == 1 && p[-1] == '.') || (part == 2 && p[-1] == '.' && p[-2] == '.'))
                return false;

            if (!c)
                return true;

            part = 0;
        }
        else
        {
            if ((uint8_t)c < 32 || c == '"')
                return false;

            ++part;
        }
    }
}

bool path_with_extension(char* out, size_t size, const char* name, const char* extension)
{
    if (!out || !size || !name || !extension)
        return false;

    const char* slash = strrchr(name, '/');
    const char* backslash = strrchr(name, '\\');
    const char* dot = strrchr(name, '.');

    if (backslash > slash)
        slash = backslash;

    const bool has_extension = dot && (!slash || dot > slash);
    const int length = snprintf(out, size, "%s%s", name, has_extension ? "" : extension);

    return length >= 0 && (size_t)length < size;
}

bool file_backup_session(const char* path)
{
    static constexpr int SESSION_BACKUPS_MAX = 64;
    static uint32_t backed_up[SESSION_BACKUPS_MAX];
    static int backed_up_count = 0;

    if (!path)
        return false;

    const uint32_t hash = fnv1a(path, strlen(path));

    for (int i = 0; i < backed_up_count; ++i)
        if (backed_up[i] == hash)
            return true;

    if (backed_up_count < SESSION_BACKUPS_MAX)
        backed_up[backed_up_count++] = hash;

    char backup[PATH_BUFFER];

    if (snprintf(backup, sizeof(backup), "%s.bak", path) >= (int)sizeof(backup) || !file_exists(path))
        return false;

    return file_copy(path, backup);
}

void file_name_sanitize(char* name)
{
    for (char* p = name; p && *p; ++p)
    {
        const char c = *p;

        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
            *p = '_';
    }
}
