#pragma once

inline constexpr size_t IDENTITY_SEED_BYTES = 64;
inline constexpr size_t IDENTITY_XUID_TEXT = 24;
inline constexpr int IDENTITY_SLOTS = LOCAL_PLAYERS;
inline constexpr char IDENTITY_FILE[] = "key.bin";
inline constexpr char IDENTITY_USER_FOLDER[] = "XUIDs";

bool identity_init();
bool identity_open(int slot, const char* path, const char* legacy_path);
void identity_close(int slot);
void identity_shutdown();

bool identity_user_path(uint32_t user, char* out, size_t size);
int identity_slot_of(uint64_t xuid);

bool identity_ready(int slot = 0);
uint64_t identity_xuid(int slot = 0);
const char* identity_xuid_text(int slot = 0);
const uint8_t* identity_public_key(int slot = 0);
bool identity_public_der(uint8_t* out, size_t capacity, size_t* size, int slot = 0);

bool identity_sign(const uint8_t* message, size_t size, uint8_t* signature, size_t capacity, size_t* signature_size, int slot = 0);
