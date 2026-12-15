#pragma once

enum iw6_unlock_t : int
{
    IW6_UNLOCK_PURCHASES,
    IW6_UNLOCK_WEAPONS_MP,
    IW6_UNLOCK_ATTACHMENTS_MP,
    IW6_UNLOCK_CAMOS_MP,
    IW6_UNLOCK_RETICLES_MP,
    IW6_UNLOCK_KILLSTREAKS_MP,
    IW6_UNLOCK_PERKS_MP,
    IW6_UNLOCK_CLASS_SLOTS_MP,
    IW6_UNLOCK_ITEMS_MP,
    IW6_UNLOCK_CHALLENGES_MP,
    IW6_UNLOCK_UPGRADES_ALIEN,
    IW6_UNLOCK_ABILITIES_ALIEN,
    IW6_UNLOCK_COUNT
};

void iw6_unlock_frame();
bool iw6_unlock_ready();
bool iw6_unlock_on(iw6_unlock_t toggle);
void iw6_unlockall(const char* value);
void iw6_unlock(const char* name, const char* value);
