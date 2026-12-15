#pragma once

struct iw6_netfield_table_t
{
    int            slot;
    const uint8_t* rows;
    int            count;
    const char*    name;
};

extern const iw6_netfield_table_t IW6_PC_NETFIELDS[];
extern const int IW6_PC_NETFIELD_COUNT;
extern const size_t IW6_PC_PLAYERSTATE_SCRATCH_END;

bool iw6_protocol_install();
bool iw6_ncs_install();
void iw6_protocol_pc(bool on);
bool iw6_protocol_pc_on();
uint32_t iw6_protocol_pc_value(size_t offset);
void iw6_protocol_frame();
void iw6_protocol_retire_sync();
void iw6_protocol_note_send();
void iw6_protocol_pc_copies(uint8_t* tables_stock, uint8_t* tables_pc, size_t tables_size, uint8_t* encode_pc, size_t encode_size, uint8_t* decode_pc, size_t decode_size);
