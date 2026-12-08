#pragma once

#include <cstddef>
#include <cstdint>
#include <string.h>
#include <strings.h>

#include "Common/Detection.h"
#include "Opcodes/Op.h"
#include "Names/Rows.h"

struct GscIwLayout {
    bool     known       = false;
    bool     big         = false;
    bool     wideStrings = false;
    bool     wideTokens  = false;
    int      shift       = 10;
    uint32_t strings     = 0;
    bool     hashed      = false;
};

struct GscVmLayout {
    bool    known   = false;
    bool    big     = false;
    uint8_t align   = 0;
    int     pointer = 4;
    int     integer = 4;
    int     counts  = 4;
    bool    first   = false;
    int     reach   = 4;
};

struct GscTitle {
    Codename       title      = Codename::Count;
    Platform       platform   = (Platform)0;
    Mode           mode       = Mode::MP;
    const OpRow*   rows       = nullptr;
    size_t         rowCount   = 0;
    int            base       = -1;
    const OpValue* values     = nullptr;
    size_t         valueCount = 0;
    const NameSet* names      = nullptr;
    GscIwLayout    iw;
    GscVmLayout    vm;
};

inline constexpr int g_gscTitlesMax = 8;

bool GscRegisterTitle(const GscTitle& title);
const GscTitle* GscFindTitle(Codename c, Platform p, Mode m);
const GscTitle* GscActiveTitle();
