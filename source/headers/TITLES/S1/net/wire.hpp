#pragma once

bool s1_wire_install();
bool s1_wire_huffman(bool pc);
const uint8_t* s1_wire_pc_huffman_encode();
const uint8_t* s1_wire_pc_huffman_decode();
