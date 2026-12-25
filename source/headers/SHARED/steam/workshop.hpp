#pragma once

inline constexpr int WORKSHOP_PAGE_MAX = 30;
inline constexpr int WORKSHOP_SHOTS_MAX = 8;
inline constexpr size_t WORKSHOP_URL_SIZE = 192;
inline constexpr size_t WORKSHOP_TITLE_SIZE = 128;

enum class workshop_sort : uint32_t
{
    TopRated = 0,
    Newest = 1,
    Trending = 3,
    Subscribed = 9,
    Match = 12,
    Updated = 21,
    Subscriptions = 100,
    Uploads = 101
};

struct workshop_query_t
{
    uint32_t      app;
    workshop_sort sort;
    uint32_t      page;
    uint32_t      count;
    const char*   text;
    const char*   tag;
    const char*   without;
};

struct workshop_item_t
{
    uint64_t    id;
    uint64_t    author;
    uint64_t    size;
    uint32_t    subscribers;
    uint32_t    updated;
    uint32_t    votes_up;
    uint32_t    votes_down;
    char        title[WORKSHOP_TITLE_SIZE];
    char        tags[160];
    char        picture[WORKSHOP_URL_SIZE];
    char        shots[WORKSHOP_SHOTS_MAX][WORKSHOP_URL_SIZE];
    int         shot_count;
    const char* description;
};

struct workshop_page_t
{
    workshop_item_t* items;
    int              count;
    uint32_t         total;
    char*            text;
};

bool workshop_search(steam_t* steam, const workshop_query_t& query, workshop_page_t* page);
bool workshop_details(steam_t* steam, const uint64_t* ids, int count, workshop_page_t* page);
void workshop_page_free(workshop_page_t* page);
bool workshop_tagged(const workshop_item_t& item, const char* tag);
void workshop_plain_text(const char* from, char* out, size_t size);
bool steam_person_name(http_t* http, uint64_t id, char* out, size_t size);
