#pragma once

#include <cstddef>
#include <cstdint>

struct NameRow {
    uint64_t    id;
    const char* name;
};

struct NameList {
    const NameRow* rows  = nullptr;
    size_t         count = 0;
};

struct NameSet {
    NameList functions;
    NameList methods;
    NameList tokens;
    NameList paths;
    NameList dvars;
    NameList stats;
    NameList enums;
    NameList tags;
};
