#pragma once

void t7_chat_receive(bool team, const char* raw);
void t7_chat_receive_extended(const char* raw);
bool t7_chat_channel(const char* word, int32_t* channel);
bool t7_chat_send(int32_t channel, const char* text);
void t7_chat_frame();
