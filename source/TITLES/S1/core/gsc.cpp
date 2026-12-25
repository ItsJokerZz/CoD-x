#include "TITLES/S1/includes.hpp"
#include "SHARED/gsc/tables.hpp"

EMBED_FILE(s1_gsc_names, "source/data/S1/gsc_names.bin");

static constexpr uint32_t TOKEN_STRINGS = 0xA7DC;
static constexpr size_t VLOBBY_RUNNING = 1;
static constexpr size_t VLOBBY_LOADING = 2;

bool s1_scripts_blocked()
{
    const uint8_t* const vlobby = (const uint8_t*)((uintptr_t)get_base_address() + s1_addr::vlobby::vlobbyFlags);

    return vlobby[VLOBBY_LOADING] || vlobby[VLOBBY_RUNNING];
}

bool s1_gsc_install()
{
    if (!iw_gsc_tables_register(Codename::S1, TOKEN_STRINGS, s1_gsc_names, s1_gsc_names_end))
        return false;

    return iw_gsc_loader_install();
}
