#pragma once

bool iw6_name_install();
const char* iw6_online_name(int controller);
bool iw6_profile_ready();
char* iw6_clan_tag(int user);
void iw6_clan_tag_apply(int user, const char* tag);
