#include "TITLES/H1/includes.hpp"

bool h1_browser_file(const char* file, char* out, size_t size)
{
    char folder[192];
    const uint32_t user = h1_user_id();

    if (!user || !data_user_folder(user, folder, sizeof(folder)))
        return false;

    return snprintf(out, size, "%s/%s", folder, file) < (int)size;
}
