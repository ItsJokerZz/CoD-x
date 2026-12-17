#pragma once

struct h1_msg_t
{
    int32_t  overflowed;
    int32_t  read_only;
    uint8_t* data;
    uint8_t* split_data;
    int32_t  max_size;
    int32_t  cur_size;
    int32_t  split_size;
    int32_t  read_count;
    int32_t  bit;
    int32_t  last_entity_ref;
    int32_t  target_local_net_id;
};

static_assert(offsetof(h1_msg_t, cur_size) == 28, "msg cursize");
static_assert(offsetof(h1_msg_t, target_local_net_id) == 48, "msg routing");

bool h1_netfields_install();
bool h1_netfields_pc(bool pc);
