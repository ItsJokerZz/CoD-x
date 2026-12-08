#pragma once

inline constexpr int LINES_MAX = 1024;
inline constexpr size_t LINES_LEN = 192;

struct line_ring_t
{
    volatile int lock;
    uint32_t     head;
    int          stored;
    char         text[LINES_MAX][LINES_LEN];
    uint64_t     stamp[LINES_MAX];
};

void lines_add(line_ring_t* ring, const char* text, uint64_t stamp);
void lines_clear(line_ring_t* ring);
int lines_count(line_ring_t* ring);
bool lines_get(line_ring_t* ring, int index, char* out, size_t size, uint64_t* stamp);
