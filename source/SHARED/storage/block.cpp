#include "includes.hpp"

static bool sibling(char* out, size_t size, const char* path, const char* extension)
{
    const char* slash = strrchr(path, '/');
    const char* backslash = strrchr(path, '\\');
    const char* dot = strrchr(path, '.');

    if (backslash > slash)
        slash = backslash;

    const size_t stem = dot && (!slash || dot > slash) ? (size_t)(dot - path) : strlen(path);

    return snprintf(out, size, "%.*s%s", (int)stem, path, extension) < (int)size;
}

static uint8_t* ready_block(const block_saver_t* saver)
{
    uint8_t* block = saver->ops->address(saver->user);

    if (!block || (saver->ops->ready && !saver->ops->ready(saver->user)))
        return nullptr;

    return block;
}

bool block_init(block_saver_t* saver, const char* name, const char* path, size_t size, const block_ops_t* ops, void* user)
{
    if (!saver || !name || !path || !path[0] || !size || size > BLOCK_SIZE_MAX || !ops || !ops->address)
        return false;

    memset(saver, 0, sizeof(*saver));

    if (strlen(path) >= sizeof(saver->path) || !sibling(saver->backup, sizeof(saver->backup), path, ".bak") || !sibling(saver->previous, sizeof(saver->previous), path, ".old"))
        return false;

    if (!strcmp(saver->backup, path) || !strcmp(saver->previous, path))
        return false;

    saver->name = name;
    str_copy(saver->path, sizeof(saver->path), path);
    saver->size = size;
    saver->ops = ops;
    saver->user = user;
    saver->gap = BLOCK_SAVE_GAP;

    return true;
}

bool block_save(block_saver_t* saver)
{
    if (saver->frozen)
    {
        printf("[%s] frozen after a wipe, not saving, restart the game\n", saver->name);
        return false;
    }

    uint8_t* block = ready_block(saver);

    if (!block)
    {
        printf("[%s] nothing to save, no block is loaded\n", saver->name);
        return false;
    }

    if (saver->ops->before_save)
        saver->ops->before_save(saver->user, block);

    const bool ok = file_write_atomic(saver->path, block, saver->size);

    if (!ok)
        printf("[%s] could not write %s\n", saver->name, saver->path);

    return ok;
}

bool block_load(block_saver_t* saver)
{
    uint8_t* block = saver->ops->address(saver->user);

    if (!block)
        return false;

    uint64_t length = 0;

    if (!file_size(saver->path, &length))
        return false;

    if (length != saver->size)
    {
        printf("[%s] %s is %u bytes, expected %u, ignoring it\n", saver->name, saver->path, (unsigned)length, (unsigned)saver->size);
        return false;
    }

    size_t got = 0;
    uint8_t* candidate = file_read_all(saver->path, saver->size, &got);

    if (!candidate)
        return false;

    if (got != saver->size)
    {
        printf("[%s] %s changed while it was being read, ignoring it\n", saver->name, saver->path);
        codx_free(candidate);
        return false;
    }

    if (saver->ops->accept && !saver->ops->accept(saver->user, candidate))
    {
        printf("[%s] %s did not pass validation, ignoring it\n", saver->name, saver->path);
        codx_free(candidate);
        return false;
    }

    memcpy(block, candidate, saver->size);
    codx_free(candidate);

    const bool accepted = !saver->ops->after_load || saver->ops->after_load(saver->user);

    printf("[%s] restored %u bytes from %s, the engine %s it\n", saver->name, (unsigned)saver->size, saver->path, accepted ? "accepted" : "still refused");

    return accepted;
}

bool block_backup(block_saver_t* saver)
{
    if (saver->backed_up)
        return true;

    uint64_t length = 0;

    if (!file_size(saver->path, &length))
        return false;

    if (length != saver->size)
    {
        printf("[%s] %s is %u bytes, expected %u, not backing it up\n", saver->name, saver->path, (unsigned)length, (unsigned)saver->size);
        return false;
    }

    if (!file_copy(saver->path, saver->backup))
    {
        printf("[%s] could not write %s\n", saver->name, saver->backup);
        return false;
    }

    saver->backed_up = true;

    return true;
}

bool block_restore(block_saver_t* saver)
{
    uint64_t length = 0;

    if (!file_size(saver->backup, &length))
    {
        printf("[%s] no %s to restore from\n", saver->name, saver->backup);
        return false;
    }

    if (length != saver->size)
    {
        printf("[%s] %s is %u bytes, expected %u, leaving %s alone\n", saver->name, saver->backup, (unsigned)length, (unsigned)saver->size, saver->path);
        return false;
    }

    if (!file_copy(saver->backup, saver->path))
    {
        printf("[%s] could not write %s\n", saver->name, saver->path);
        return false;
    }

    const bool loaded = block_load(saver);

    printf("[%s] restored from %s, reload %s\n", saver->name, saver->backup, loaded ? "accepted" : "refused, reboot to be sure");

    return loaded;
}

bool block_wipe(block_saver_t* saver)
{
    const bool exists = file_exists(saver->path);

    if (exists && !file_copy(saver->path, saver->previous))
    {
        printf("[%s] could not keep a copy as %s, leaving %s in place\n", saver->name, saver->previous, saver->path);
        return false;
    }

    const bool gone = !exists || file_remove(saver->path);

    saver->frozen = true;

    printf("[%s] %s, kept a copy as %s, saving is frozen, restart the game for a fresh start\n", saver->name, gone ? "file deleted" : "could not delete the file", saver->previous);

    return gone;
}

void block_tick(block_saver_t* saver)
{
    if (saver->frozen)
        return;

    uint8_t* block = ready_block(saver);

    if (!block)
        return;

    const uint32_t now = fnv1a(block, saver->size);

    if (!saver->primed)
    {
        saver->primed = true;
        saver->last_sample = now;
        saver->last_saved = now;
        return;
    }

    ++saver->since_save;

    const bool settled = now == saver->last_sample;

    saver->last_sample = now;

    if (!settled || now == saver->last_saved || saver->since_save < saver->gap)
        return;

    if (!block_save(saver))
        return;

    saver->last_saved = fnv1a(block, saver->size);
    saver->last_sample = saver->last_saved;
    saver->since_save = 0;
}
