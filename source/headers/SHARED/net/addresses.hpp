#pragma once

inline constexpr size_t ADDRESS_TEXT_MAX = 24;
inline constexpr size_t ADDRESS_TAG_MAX = 8;
inline constexpr int ADDRESS_LIST_MAX = 64;

struct address_list_t
{
    const char* file;
    int         max;
    uint16_t    default_port;
    int         count;
    char        items[ADDRESS_LIST_MAX][ADDRESS_TEXT_MAX];
    char        tags[ADDRESS_LIST_MAX][ADDRESS_TAG_MAX];
};

int address_list_load(address_list_t* list);
bool address_list_save(const address_list_t* list);
int address_list_find(const address_list_t* list, const char* address);
bool address_list_add(address_list_t* list, const char* address, const char* tag = nullptr);
bool address_list_remove(address_list_t* list, const char* address);
void address_list_promote(address_list_t* list, const char* address, const char* tag = nullptr);
const char* address_list_tag(const address_list_t* list, const char* address);
bool address_list_set_tag(address_list_t* list, const char* address, const char* tag);
