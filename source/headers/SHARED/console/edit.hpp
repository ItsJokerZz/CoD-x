#pragma once

void edit_history_clear();
void edit_set_prefix_only(bool prefix_only);
bool edit_cancel_selection();
void edit_history_browse(int direction);

inline constexpr size_t EDIT_CHAT_MAX = 150;
inline constexpr int EDIT_TEXT_NONE = 0;
inline constexpr int EDIT_TEXT_SUBMITTED = 1;
inline constexpr int EDIT_TEXT_CANCELLED = 2;

bool edit_key(uint16_t hid, uint32_t character, uint32_t status, bool down, bool repeat);
void edit_chat_open(const char* command, const char* prompt, int player);
void edit_chat_close();
void edit_text_open(const char* prompt, const char* initial, int limit, int player);
int edit_text_take(char* out, size_t size);
bool edit_text_active();
bool edit_text_changed(char* out, size_t size, int* cursor, bool* overwrite);
void edit_text_finish(bool submitted);
bool edit_chat_active();
int edit_chat_player();
void edit_console_text(char* out, size_t size);
void edit_console_submit(const char* text);
void edit_keyboard_lost();
void edit_frame();
