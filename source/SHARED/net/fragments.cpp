#include "includes.hpp"

static const uint8_t NO_ADDRESS[4] = {};

void fragment_release(fragment_slot_t* slot)
{
    if (!slot)
        return;

    codx_free(slot->data);
    memset(slot, 0, sizeof(*slot));
}

void fragment_expire(fragment_table_t* table, uint64_t now)
{
    for (int i = 0; i < table->slots_used; ++i)
        if (table->slots[i].used && time_since(now, table->slots[i].started) > table->timeout_us)
            fragment_release(&table->slots[i]);
}

void fragment_clear(fragment_table_t* table)
{
    for (int i = 0; i < table->slots_used; ++i)
        if (table->slots[i].used)
            fragment_release(&table->slots[i]);
}

static fragment_slot_t* slot_for(fragment_table_t* table, const uint8_t ip[4], uint16_t port, uint64_t id, uint32_t count, uint64_t now)
{
    fragment_slot_t* free_slot = nullptr;
    fragment_slot_t* oldest = nullptr;

    for (int i = 0; i < table->slots_used; ++i)
    {
        fragment_slot_t& slot = table->slots[i];

        if (slot.used && slot.id == id && slot.port == port && !memcmp(slot.ip, ip, sizeof(slot.ip)))
            return slot.count == count ? &slot : nullptr;

        if (!slot.used && !free_slot)
            free_slot = &slot;

        if (slot.used && (!oldest || slot.started < oldest->started))
            oldest = &slot;
    }

    fragment_slot_t* const slot = free_slot ? free_slot : oldest;

    if (!slot)
        return nullptr;

    if (slot->used)
        fragment_release(slot);

    slot->data = (uint8_t*)codx_malloc((size_t)table->pieces_max * FRAGMENT_DATA);

    if (!slot->data)
        return nullptr;

    memcpy(slot->ip, ip, sizeof(slot->ip));
    slot->port = port;
    slot->id = id;
    slot->count = count;
    slot->started = now;
    slot->used = true;

    return slot;
}

uint8_t* fragment_take(fragment_table_t* table, const uint8_t ip[4], uint16_t port, const uint8_t* body, size_t size, uint64_t now, size_t* total, fragment_slot_t** slot)
{
    *total = 0;
    *slot = nullptr;

    if (size < FRAGMENT_HEADER)
        return nullptr;

    uint64_t id = 0;
    uint32_t count = 0;
    uint32_t index = 0;

    memcpy(&id, body, sizeof(id));
    memcpy(&count, body + sizeof(id), sizeof(count));
    memcpy(&index, body + sizeof(id) + sizeof(count), sizeof(index));

    const uint8_t* const data = body + FRAGMENT_HEADER;
    const size_t chunk = size - FRAGMENT_HEADER;

    if (!count || count > table->pieces_max || index >= count || chunk > FRAGMENT_DATA || (index + 1 < count && chunk != FRAGMENT_DATA))
        return nullptr;

    fragment_expire(table, now);

    fragment_slot_t* const found = slot_for(table, ip ? ip : NO_ADDRESS, ip ? port : 0, id, count, now);

    if (!found)
        return nullptr;

    if (!found->have[index])
    {
        memcpy(found->data + (size_t)index * FRAGMENT_DATA, data, chunk);
        found->have[index] = 1;
        ++found->received;

        if (index + 1 == count)
            found->last_size = chunk;
    }

    if (found->received != found->count)
        return nullptr;

    *total = (size_t)(found->count - 1) * FRAGMENT_DATA + found->last_size;
    *slot = found;

    return found->data;
}

size_t fragment_write(uint8_t* out, uint64_t id, uint32_t count, uint32_t index, const uint8_t* payload, size_t size)
{
    const size_t offset = (size_t)index * FRAGMENT_DATA;

    if (offset >= size)
        return 0;

    const size_t chunk = size - offset < FRAGMENT_DATA ? size - offset : FRAGMENT_DATA;

    memcpy(out, &id, sizeof(id));
    memcpy(out + sizeof(id), &count, sizeof(count));
    memcpy(out + sizeof(id) + sizeof(count), &index, sizeof(index));
    memcpy(out + FRAGMENT_HEADER, payload + offset, chunk);

    return FRAGMENT_HEADER + chunk;
}
