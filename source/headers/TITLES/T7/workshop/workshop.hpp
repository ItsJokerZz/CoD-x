#pragma once

inline constexpr char T7_WORKSHOP_PICTURE[] = "codx_workshop_";
inline constexpr size_t T7_WORKSHOP_ID = 24;

struct t7_workshop_job_t
{
    char id[T7_WORKSHOP_ID];
    char title[128];
    bool mod;
};

void t7_workshop_frame();
bool t7_workshop_next(t7_workshop_job_t* job);
bool t7_workshop_listed(const t7_workshop_job_t& job, uint64_t size);
void t7_workshop_loading(const char* id, int permille, const char* text);
void t7_workshop_checking(const char* id);
void t7_workshop_waits(const char* id);
void t7_workshop_ended(const char* id, const char* problem, const char* first, const char* second);

bool t7_workshop_picture_size(const char* request, int* width, int* height);
bool t7_workshop_picture_draw(const char* request, uint8_t* pixels, int width, int height, int pitch);
