#include "TITLES/S1/includes.hpp"

bool s1_browser_file(const char* file, char* out, size_t size)
{
    char folder[192];
    const uint32_t user = s1_user_id();

    if (!user || !data_user_folder(user, folder, sizeof(folder)))
        return false;

    return snprintf(out, size, "%s/%s", folder, file) < (int)size;
}

void s1_browser_connect(const char* address, const char* password)
{
    s1_join_password_set(password);
    s1_join_start(address);
}
