#include "includes.hpp"

static constexpr int SEGMENTS_MAX = 4;
static constexpr int32_t PROTECTION_READ = 1;
static constexpr int32_t PROTECTION_EXEC = 4;

struct kernel_segment_t
{
    uint64_t base;
    uint32_t size;
    int32_t  protection;
};

struct kernel_module_t
{
    uint64_t         size;
    char             name[256];
    kernel_segment_t segments[SEGMENTS_MAX];
    uint32_t         segment_count;
    uint8_t          fingerprint[MODULE_FINGERPRINT_BYTES];
};

using get_module_list_t = int (*)(int32_t*, size_t, size_t*);
using get_module_info_t = int (*)(int32_t, void*);

static void add_segment(module_range_t* range, const kernel_segment_t& segment)
{
    const uint64_t end = segment.base + segment.size;

    if (segment.protection & PROTECTION_EXEC)
    {
        if (!range->text_start)
        {
            range->text_start = segment.base;
            range->text_end = end;
            range->execute_only = (segment.protection & PROTECTION_READ) == 0;
        }

        return;
    }

    if (!range->data_start || segment.base < range->data_start)
        range->data_start = segment.base;

    if (end > range->data_end)
        range->data_end = end;
}

void modules_collect(module_table_t* table)
{
    table->count = 0;

    static get_module_list_t get_list = nullptr;
    static get_module_info_t get_info = nullptr;

    if (!get_list)
        get_list = (get_module_list_t)resolve_import((const void*)&sceKernelGetModuleList, "sceKernelGetModuleList");

    if (!get_info)
        get_info = (get_module_info_t)resolve_import((const void*)&sceKernelGetModuleInfo, "sceKernelGetModuleInfo");

    if (!get_list || !get_info)
        return;

    int32_t handles[MODULES_MAX];
    size_t count = 0;

    if (get_list(handles, MODULES_MAX, &count) != 0)
        return;

    for (size_t i = 0; i < count && i < (size_t)MODULES_MAX && table->count < MODULES_MAX; ++i)
    {
        kernel_module_t info;

        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);

        if (get_info(handles[i], &info) != 0)
            continue;

        module_range_t& range = table->modules[table->count++];
        const char* slash = strrchr(info.name, '/');

        memset(&range, 0, sizeof(range));
        str_copy(range.name, sizeof(range.name), slash ? slash + 1 : info.name);
        memcpy(range.fingerprint, info.fingerprint, sizeof(range.fingerprint));
        range.handle = handles[i];
        range.segments = info.segment_count;

        for (uint32_t s = 0; s < info.segment_count && s < (uint32_t)SEGMENTS_MAX; ++s)
            add_segment(&range, info.segments[s]);
    }
}

const module_range_t* module_find(const module_table_t& table, uint64_t address)
{
    for (int i = 0; i < table.count; ++i)
        if (address >= table.modules[i].text_start && address < table.modules[i].text_end)
            return &table.modules[i];

    return nullptr;
}

bool module_loaded(const char* name)
{
    if (!name)
        return false;

    module_table_t table;

    modules_collect(&table);

    for (int i = 0; i < table.count; ++i)
        if (!strcmp(table.modules[i].name, name))
            return true;

    return false;
}

bool import_module(const void* stub, char* out, size_t size)
{
    if (!out || !size)
        return false;

    out[0] = 0;

    const uintptr_t target = import_target((uintptr_t)stub);

    if (!target)
        return false;

    module_table_t table;

    modules_collect(&table);

    const module_range_t* range = module_find(table, target);

    if (!range)
        return false;

    str_copy(out, size, range->name);
    return true;
}
