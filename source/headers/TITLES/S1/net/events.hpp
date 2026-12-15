#pragma once

bool s1_events_install();
void s1_events_pc(bool on);
uint32_t s1_events_from_pc(uint32_t event);
uint8_t s1_events_type_from_pc(uint8_t type);
uint8_t s1_events_type_to_pc(uint8_t type);
uint32_t s1_events_to_pc(uint32_t event);
