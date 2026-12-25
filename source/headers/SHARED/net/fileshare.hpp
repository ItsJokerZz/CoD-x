#pragma once

inline constexpr size_t FILESHARE_PATH_SIZE = 640;

struct fileshare_answer_t
{
    char   path[FILESHARE_PATH_SIZE];
    char*  text;
    size_t text_size;
    bool   wait;
};

using fileshare_find_t = bool (*)(const char* url, fileshare_answer_t* out);

bool fileshare_start(uint16_t port, fileshare_find_t find);
