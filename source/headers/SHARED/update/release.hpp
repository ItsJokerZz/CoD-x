#pragma once

inline constexpr char UPDATE_FILE[] = "latest.elf";

struct release_t
{
    int major;
    int minor;
    int build;
};

bool release_parse(const char* text, release_t* out);
bool release_in_file(const char* path, release_t* out);
int release_compare(const release_t& a, const release_t& b);
release_t release_running();
