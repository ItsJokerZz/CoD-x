#pragma once

bool geoip_find(const uint8_t ip[4], float* latitude, float* longitude);
uint32_t geoip_revision();
