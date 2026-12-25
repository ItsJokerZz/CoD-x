#include "TITLES/IW6/includes.hpp"
#include "SHARED/gsc/tables.hpp"

EMBED_FILE(iw6_gsc_names, "source/data/IW6/gsc_names.bin");

static constexpr uint32_t TOKEN_STRINGS = 38305;

bool iw6_gsc_install()
{
    if (!iw_gsc_tables_register(Codename::IW6, TOKEN_STRINGS, iw6_gsc_names, iw6_gsc_names_end))
        return false;

    return iw_gsc_loader_install();
}
