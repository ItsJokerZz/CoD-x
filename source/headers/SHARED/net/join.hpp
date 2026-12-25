#pragma once

enum iw_join_phase_t : int
{
    IW_JOIN_IDLE,
    IW_JOIN_QUERYING,
    IW_JOIN_PREPARE,
    IW_JOIN_SETTLE,
    IW_JOIN_CONNECT,
    IW_JOIN_START,
    IW_JOIN_ACTIVE,
};

struct iw_join_t
{
    volatile int phase;
    net_adr_t    target;
    char         address[32];
    char         map[64];
    char         gametype[32];
    char         motd[192];
    char         password[64];
};

inline iw_join_t g_join = {};

struct iw_join_keys_t
{
    const char* challenge;
    const char* xuid;
    const char* snaps;
    const char* rate;
    const char* protocol;
    const char* protocol_value;
    const char* checksum;
    const char* checksum_value;
    const char* password;
};

void iw_join_connect(const char* address, const char* password);
void iw_join_reconnect();
const char* iw_join_last_address();
bool iw_join_target(net_adr_t* out);
void iw_join_open_identity();
void iw_join_frame();
void iw_join_raise_packets();
void iw_join_raise_snapshots();
void iw_join_ended(bool was_connected);
const char* iw_join_load_tip(const char* dvar, iw_join_phase_t from);
bool iw_join_sign(const uint8_t* body, size_t size, const iw_join_keys_t& keys, const uint8_t** out, size_t* out_size);
void iw_join_note_reply(const uint8_t* data, size_t size);
