#include "TITLES/IW6/includes.hpp"

static constexpr uint8_t ADR_TO_SOCKADDR_HEAD[] = { 0x8B, 0x47, 0x04, 0x85, 0xC0, 0xEB, 0x02 };
static constexpr uint8_t ADR_TO_SOCKADDR_TAIL[] = { 0x75, 0x03, 0x83, 0xC8, 0xFF, 0x89, 0x46, 0x04, 0xC3 };

static void sequence_sent()
{
    iw6_protocol_note_send();
    iw6_protocol_retire_sync();
}

static const iw_wire_t WIRE = { iw6_addr::net::imp_sceNetRecvfrom, iw6_addr::net::imp_sendto, { iw6_addr::net::ip_socket, iw6_addr::net::ip_socket2 }, 0x02, { "challenge", "xuid", "snaps", "rate", "protocol", "-112546", "checksum", "-962773176", "password" }, sequence_sent };

bool iw6_wire_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool sockaddr = patch_code(base + iw6_addr::net::NET_AdrToSockaddr_spare, ADR_TO_SOCKADDR_TAIL, sizeof(ADR_TO_SOCKADDR_TAIL)) &&
                          patch_code(base + iw6_addr::net::NET_AdrToSockaddr_broadcast, ADR_TO_SOCKADDR_HEAD, sizeof(ADR_TO_SOCKADDR_HEAD));

    return iw_wire_install(&WIRE) && sockaddr;
}
