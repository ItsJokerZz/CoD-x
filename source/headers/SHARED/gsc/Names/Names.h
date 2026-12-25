#pragma once

#include "Rows.h"

struct NameTable {
    std::vector<uint32_t> byName;
    std::vector<uint32_t> byId;
};

inline constexpr uint64_t g_hashSeed      = 0x79D6530B0BB9B5D1;
inline constexpr uint64_t g_hashPrime     = 0x10000000233;
inline constexpr uint64_t g_pathSeed      = 0x47F5817A5EF961BA;
inline constexpr uint64_t g_pathPrime     = 0x100000001B3;
inline constexpr uint64_t g_pathMask      = 0x7FFFFFFFFFFFFFFF;
inline constexpr std::string_view g_pathExtension = ".gsc";
inline constexpr uint64_t g_dvarSeed      = 0xD86A3B09566EBAAC;
inline constexpr std::string_view g_dvarSalt = "q6n-+7=tyytg94_*";
inline constexpr uint64_t g_statSeed      = 0xCBF29CE484222325;
inline constexpr uint64_t g_tagSeed       = 0x811C9DC5;
inline constexpr uint64_t g_tagPrime      = 0x1000193;

inline const NameSet& GetNames(Codename c, Platform p)
{
    static const NameSet none;
    const GscTitle* const title = GscFindTitle(c, p, g_mode);

    return title && title->names ? *title->names : none;
}

inline const NameTable& TableOf(const NameList& list)
{
    static std::map<const NameRow*, NameTable> tables;

    const auto found = tables.find(list.rows);

    if (found != tables.end())
        return found->second;

    NameTable& table = tables[list.rows];

    const NameRow* const rows = list.rows;

    table.byName.resize(list.count);
    table.byId.resize(list.count);

    for (size_t i = 0; i < list.count; i++)
        table.byName[i] = table.byId[i] = (uint32_t)i;

    std::sort(table.byName.begin(), table.byName.end(), [rows](uint32_t left, uint32_t right) {
        const int order = strcmp(rows[left].name, rows[right].name);

        return order ? order < 0 : left < right;
    });

    std::sort(table.byId.begin(), table.byId.end(), [rows](uint32_t left, uint32_t right) {
        return rows[left].id != rows[right].id ? rows[left].id < rows[right].id : left < right;
    });

    return table;
}

inline const NameRow* RowOfName(const NameList& list, const char* name)
{
    const NameRow* const         rows  = list.rows;
    const std::vector<uint32_t>& order = TableOf(list).byName;
    const auto                   found = std::lower_bound(order.begin(), order.end(), name, [rows](uint32_t row, const char* text) { return strcmp(rows[row].name, text) < 0; });

    return found != order.end() && !strcmp(rows[*found].name, name) ? &rows[*found] : nullptr;
}

inline const NameRow* RowOfId(const NameList& list, uint64_t id)
{
    const NameRow* const         rows  = list.rows;
    const std::vector<uint32_t>& order = TableOf(list).byId;
    const auto                   found = std::lower_bound(order.begin(), order.end(), id, [rows](uint32_t row, uint64_t value) { return rows[row].id < value; });

    return found != order.end() && rows[*found].id == id ? &rows[*found] : nullptr;
}

inline std::string NumberedName(const char* prefix, uint64_t id, int width = 4)
{
    char text[48];

    snprintf(text, sizeof(text), "%s%0*llX", prefix, width, (unsigned long long)id);
    return text;
}

inline uint64_t NumberOfName(const std::string& name, std::string_view prefix)
{
    if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0)
        return 0;

    char*          end = nullptr;
    const uint64_t id  = strtoull(name.c_str() + prefix.size(), &end, 16);

    return *end ? 0 : id;
}

inline uint64_t IdOfName(const NameList& list, const std::string& name, std::string_view prefix)
{
    if (name.compare(0, prefix.size(), prefix) == 0)
        return NumberOfName(name, prefix);

    const NameRow* const row = RowOfName(list, name.c_str());

    return row ? row->id : 0;
}

inline std::string NameOfId(const NameList& list, uint64_t id, const char* prefix)
{
    const NameRow* const row = RowOfId(list, id);

    if (row && IdOfName(list, row->name, prefix) == id)
        return row->name;

    return NumberedName(prefix, id);
}

inline constexpr uint64_t HashText(std::string_view text, bool path)
{
    uint64_t hash = path ? g_pathSeed : g_hashSeed;

    for (char c : text) {
        if (path && c == '\\')
            c = '/';
        else if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));

        hash = (path ? g_pathPrime : g_hashPrime) * ((uint8_t)c ^ hash);
    }

    return path ? hash & g_pathMask : hash;
}

inline constexpr uint64_t HashBytes(std::string_view text, uint64_t hash, uint64_t prime)
{
    for (char c : text) {
        if (c == '\\')
            c = '/';
        else if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));

        hash = prime * ((uint8_t)c ^ hash);
    }

    return hash;
}

inline constexpr uint64_t HashDvar(std::string_view text)
{
    if (text.empty())
        return 0;

    return HashBytes(text.substr(1), HashBytes(g_dvarSalt, HashBytes(text.substr(0, 1), g_dvarSeed, g_hashPrime), g_hashPrime), g_hashPrime);
}

inline constexpr uint64_t HashStat(std::string_view text)
{
    return HashBytes(text, g_statSeed, g_pathPrime);
}

inline constexpr uint64_t HashTag(std::string_view text)
{
    return HashBytes(text, g_tagSeed, g_tagPrime) & 0xFFFFFFFF;
}

inline bool HasScriptExtension(const std::string& name)
{
    return name.size() > 4 && name[name.size() - 4] == '.' && ScriptExtension(std::string_view(name).substr(name.size() - 3));
}

inline uint64_t HashOfName(const std::string& name, std::string_view prefix, bool path = false)
{
    if (name.compare(0, prefix.size(), prefix) == 0)
        return NumberOfName(name, prefix);

    return HashText(path && !HasScriptExtension(name) ? name + std::string(g_pathExtension) : name, path);
}

inline const std::unordered_map<uint64_t, std::string>& ClientPaths(const NameList& list)
{
    static std::map<const NameRow*, std::unordered_map<uint64_t, std::string>> tables;

    const auto found = tables.find(list.rows);

    if (found != tables.end())
        return found->second;

    std::unordered_map<uint64_t, std::string>& table = tables[list.rows];

    for (size_t i = 0; i < list.count; i++) {
        std::string name = list.rows[i].name;

        if (name.size() > g_pathExtension.size() && EndsWith(name, g_pathExtension))
            name.resize(name.size() - g_pathExtension.size());

        table.emplace(HashText(name + ".csc", true), name + ".csc");
    }

    return table;
}

inline std::string NameOfHash(const NameList& list, uint64_t id, const char* prefix, bool path = false)
{
    const NameRow* const row = RowOfId(list, id);

    if (row) {
        std::string name = row->name;

        if (path && name.size() > g_pathExtension.size() && EndsWith(name, g_pathExtension))
            name.resize(name.size() - g_pathExtension.size());

        if (HashOfName(name, prefix, path) == id)
            return name;
    }

    if (path) {
        const auto& clients = ClientPaths(list);
        const auto  client  = clients.find(id);

        if (client != clients.end())
            return client->second;
    }

    return NumberedName(prefix, id, 16);
}
