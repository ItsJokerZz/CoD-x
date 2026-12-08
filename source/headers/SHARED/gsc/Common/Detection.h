#pragma once

enum class Codename : uint8_t {
    COD1,
    CODUO,
    COD2,
    IW3,
    T4,
    QOS,
    IW4,
    T5,
    IW5,
    T6,
    NX1,
    IW6,
    S1,
    T7,
    H1,
    IW7,
    S2,
    T8,
    H2,
    IW8,
    T9,
    S4,
    IW9,
    JUP,
    T10,
    SAT,
    REX,
    Count
};

enum Platform : uint8_t {
    PS3  = 1 << 0,
    X360 = 1 << 1,
    WIIU = 1 << 2,
    PS4  = 1 << 3,
    XB1  = 1 << 4,
    UNI  = 1 << 5,
    PC   = 1 << 6,
};

inline constexpr uint8_t g_legacy = PS3 | X360 | WIIU;

inline constexpr bool IsLegacy(Platform p)
{
    return (p & g_legacy) != 0;
}

enum class Mode : uint8_t {
    MP,
    SP,
};

inline Mode g_mode = Mode::MP;

enum class Opcodes : uint8_t {
    Invalid,
    Console,
    PC,
    Unified,
};

struct Title {
    const char* tag;
    const char* name;
    uint8_t     platforms;
};

inline constexpr Title g_titles[] = {
    { "COD1",  "Call of Duty",                         PS3 | X360 | PC },
    { "CODUO", "Call of Duty: United Offensive",       PC },
    { "COD2",  "Call of Duty 2",                       X360 | PC },
    { "IW3",   "Modern Warfare",                       PS3 | X360 | PC },
    { "T4",    "World at War",                         PS3 | X360 | PC },
    { "QOS",   "007: Quantum of Solace",               PS3 | X360 | PC },
    { "IW4",   "Modern Warfare 2",                     PS3 | X360 | PC },
    { "T5",    "Black Ops",                            PS3 | X360 | PS4 | PC },
    { "IW5",   "Modern Warfare 3",                     PS3 | X360 | PC },
    { "T6",    "Black Ops 2",                          PS3 | X360 | WIIU | PS4 | PC },
    { "NX1",   "Future Warfare",                       X360 },
    { "IW6",   "Ghosts",                               PS3 | X360 | WIIU | PS4 | XB1 | PC },
    { "S1",    "Advanced Warfare",                     PS3 | X360 | PS4 | XB1 | PC },
    { "T7",    "Black Ops 3",                          PS3 | X360 | PS4 | XB1 | PC },
    { "H1",    "Modern Warfare Remastered",            PS4 | XB1 | PC },
    { "IW7",   "Infinite Warfare",                     PS4 | XB1 | PC },
    { "S2",    "World War II",                         PS4 | XB1 | PC },
    { "T8",    "Black Ops 4",                          PS4 | XB1 | PC },
    { "H2",    "Modern Warfare 2 Campaign Remastered", PS4 | XB1 | PC },
    { "IW8",   "Modern Warfare (2019)",                UNI },
    { "T9",    "Black Ops Cold War",                   PS4 | XB1 | PC },
    { "S4",    "Vanguard",                             UNI },
    { "IW9",   "Modern Warfare II",                    UNI },
    { "JUP",   "Modern Warfare III",                   UNI },
    { "T10",   "Black Ops 6",                          UNI },
    { "SAT",   "Black Ops 7",                          UNI },
    { "REX",   "Modern Warfare 4",                     UNI },
};

static_assert(sizeof(g_titles) / sizeof(g_titles[0]) == (size_t)Codename::Count);

struct PlatformAlias {
    const char* name;
    Platform    platform;
};

inline constexpr PlatformAlias g_platforms[] = {
    { "PS3",  PS3 },
    { "360",  X360 },
    { "WIIU", WIIU },
    { "PS4",  PS4 },
    { "XB1",  XB1 },
    { "UNI",  UNI },
    { "PC",   PC },
};

inline Codename GetCodename(const char* tag)
{
    for (int c = 0; c < (int)Codename::Count; c++)
        if (strcasecmp(tag, g_titles[c].tag) == 0)
            return (Codename)c;

    return Codename::Count;
}

inline Platform GetPlatform(const char* name)
{
    for (const PlatformAlias& alias : g_platforms)
        if (strcasecmp(name, alias.name) == 0)
            return alias.platform;

    return (Platform)0;
}

inline constexpr bool IsSupported(Codename c, Platform p)
{
    return c < Codename::Count && (g_titles[(size_t)c].platforms & p) != 0;
}

inline constexpr Opcodes GetOpcodes(Codename c, Platform p)
{
    if (!IsSupported(c, p))
        return Opcodes::Invalid;
    if (p == UNI)
        return Opcodes::Unified;
    if (c == Codename::T6)
        return p == PS4 ? Opcodes::Console : Opcodes::PC;
    if (p == PC)
        return Opcodes::PC;
    return Opcodes::Console;
}
