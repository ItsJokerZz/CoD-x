#pragma once

bool s1_netfields_install();
void s1_netfields_pc(bool on);
void s1_netfields_pc_tables(uint8_t* tables, size_t size);
uint32_t s1_netfields_snapshots();
bool s1_netfields_pc_active();
uint32_t s1_netfields_pc_value(size_t offset);
