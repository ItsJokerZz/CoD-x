#pragma once

bool certificate_chain_check(const uint8_t* body, size_t size, const char* host, uint64_t now, ec_key_t* key);
bool certificate_answer_check(const ec_key_t& key, const uint8_t* body, size_t size, const uint8_t transcript[SHA256_SIZE]);
