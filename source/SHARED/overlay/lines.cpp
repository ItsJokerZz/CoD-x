#include "includes.hpp"

void lines_add(line_ring_t* ring, const char* text, uint64_t stamp)
{
    if (!ring || !text || !text[0])
        return;

    size_t length = 0;

    while (length < LINES_LEN - 1 && text[length] && text[length] != '\n')
        ++length;

    spin_lock(&ring->lock);

    const uint32_t slot = ring->head % LINES_MAX;

    memcpy(ring->text[slot], text, length);
    ring->text[slot][length] = 0;
    ring->stamp[slot] = stamp;

    ++ring->head;

    if (ring->stored < LINES_MAX)
        ++ring->stored;

    spin_unlock(&ring->lock);
}

void lines_clear(line_ring_t* ring)
{
    if (!ring)
        return;

    spin_lock(&ring->lock);

    ring->head = 0;
    ring->stored = 0;

    spin_unlock(&ring->lock);
}

int lines_count(line_ring_t* ring)
{
    if (!ring)
        return 0;

    spin_lock(&ring->lock);

    const int count = ring->stored;

    spin_unlock(&ring->lock);

    return count;
}

bool lines_get(line_ring_t* ring, int index, char* out, size_t size, uint64_t* stamp)
{
    if (!ring || !out || !size)
        return false;

    out[0] = 0;

    spin_lock(&ring->lock);

    const bool present = index >= 0 && index < ring->stored;

    if (present)
    {
        const uint32_t slot = (ring->head - (uint32_t)ring->stored + (uint32_t)index) % LINES_MAX;

        str_copy(out, size, ring->text[slot]);

        if (stamp)
            *stamp = ring->stamp[slot];
    }

    spin_unlock(&ring->lock);

    return present;
}
