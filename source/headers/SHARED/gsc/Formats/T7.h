#pragma once

inline constexpr uint8_t  g_t7Magic[]        = { 0x80, 0x47, 0x53, 0x43, 0x0D, 0x0A, 0x00, 0x1C };
inline constexpr uint8_t  g_t7LegacyVersion  = 0x03;
inline constexpr uint32_t g_t7HeaderSize     = 0x48;
inline constexpr uint32_t g_t7HashSeed       = 0x4B9ACE2F;
inline constexpr uint32_t g_t7LegacyHashSeed = 0xE5770569;
inline constexpr uint32_t g_t7HashPrime      = 0x01000193;
inline constexpr uint32_t g_t7NextKeyState   = 0xDCC164D9;
inline constexpr uint32_t g_t7KeyedNextState = 0xCB9FB4E2;
inline constexpr int      g_t7ForeachLines   = 200000;
inline constexpr size_t   g_t7MaxStringRefs  = 255;
inline constexpr uint32_t g_t7LegacyNear     = 0x10000;

namespace T7ExportFlag {
    inline constexpr int Linked   = 0x01;
    inline constexpr int Autoexec = 0x02;
    inline constexpr int Private  = 0x04;
    inline constexpr int Variadic = 0x20;
}

namespace T7ImportFlag {
    inline constexpr int Kind     = 0x0F;
    inline constexpr int Develop  = 0x10;
    inline constexpr int Resolved = 0x20;
}

inline constexpr std::string_view g_t7HashForms[] = { "var_", "function_", "namespace_", "hash_", "event_", "script_", "file_", "class_" };

inline uint32_t Crc32(const uint8_t* data, size_t size)
{
    uint32_t crc = 0xFFFFFFFF;

    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];

        for (int bit = 0; bit < 8; bit++)
            crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
    }

    return ~crc;
}

inline constexpr uint32_t HashT7Text(std::string_view text, bool legacy = false)
{
    uint32_t hash = legacy ? g_t7LegacyHashSeed : g_t7HashSeed;

    for (char c : text) {
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));
        else if (c == '\\' && !legacy)
            c = '/';

        hash = (hash ^ (uint32_t)(int32_t)(signed char)c) * g_t7HashPrime;
    }

    return hash * g_t7HashPrime;
}

inline bool T7HashForm(const std::string& name, uint32_t& hash)
{
    for (const std::string_view form : g_t7HashForms) {
        if (name.size() <= form.size() || name.compare(0, form.size(), form) != 0)
            continue;

        char*               end   = nullptr;
        const unsigned long value = strtoul(name.c_str() + form.size(), &end, 16);

        if (*end == 0 && name.size() - form.size() == 8) {
            hash = (uint32_t)value;
            return true;
        }
    }

    return false;
}

inline uint32_t HashT7(const std::string& name, bool legacy = false)
{
    uint32_t hash = 0;

    if (name.empty())
        return 0;

    return T7HashForm(name, hash) ? hash : HashT7Text(name, legacy);
}

inline std::string T7HashText(const std::string& name, bool legacy = false)
{
    char text[16];

    snprintf(text, sizeof(text), "%08x", HashT7(name, legacy));
    return text;
}

inline std::string T7HashName(const char* form, uint32_t hash)
{
    char text[32];

    snprintf(text, sizeof(text), "%s%08x", form, hash);
    return text;
}

inline std::string T7ForeachLocal(char role, int line, bool legacy)
{
    return std::string("__") + role + std::to_string(line);
}

inline std::string T7ForeachNext(int line, const std::string& key, bool legacy)
{
    const std::string tail = key.empty() ? std::to_string(line) : key;

    if (legacy)
        return "__n" + tail;

    uint32_t hash = key.empty() ? g_t7NextKeyState : g_t7KeyedNextState;

    for (char c : tail) {
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));

        hash = (hash ^ (uint8_t)c) * g_t7HashPrime;
    }

    return T7HashName("var_", hash * g_t7HashPrime);
}

inline std::string T7NameOf(const NameList& list, uint32_t hash, const char* form, bool legacy = false)
{
    const NameTable& table = TableOf(list);
    const auto       found = table.names.find(hash);

    if (found != table.names.end() && HashT7Text(found->second, legacy) == hash)
        return found->second;

    return T7HashName(form, hash);
}

inline int T7ExportFlags(int flags)
{
    return (flags & ExportFlag::Autoexec ? T7ExportFlag::Autoexec : 0) | (flags & ExportFlag::Private ? T7ExportFlag::Private : 0) | (flags & ExportFlag::Variadic ? T7ExportFlag::Variadic : 0);
}

inline int CommonExportFlags(int flags)
{
    return (flags & T7ExportFlag::Autoexec ? ExportFlag::Autoexec : 0) | (flags & T7ExportFlag::Private ? ExportFlag::Private : 0) | (flags & T7ExportFlag::Variadic ? ExportFlag::Variadic : 0);
}

inline constexpr Operands T7OperandsOf(Op op)
{
    switch (op) {
    case Op::SafeSetVariableFieldCached:
    case Op::GetUIntPointer:
    case Op::ProfBegin:
        return Operands::Value;

    case Op::WaitTillMatch:
        return Operands::Count;

    case Op::EvalLevelFieldVariable:
    case Op::EvalLevelFieldVariableRef:
    case Op::EvalSelfFieldVariable:
    case Op::EvalSelfFieldVariableRef:
    case Op::GetObjectType:
        return Operands::Text;

    case Op::GetApiFunction:
    case Op::CallBuiltin:
    case Op::CallBuiltinMethod:
    case Op::ClassFunctionCall:
    case Op::ClassFunctionThreadCall:
        return Operands::Import;

    default:
        return OperandsOf(op);
    }
}
