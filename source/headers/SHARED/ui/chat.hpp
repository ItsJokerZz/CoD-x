#pragma once

bool iw_chat_install();
void iw_chat_draw();
void iw_chat_receive(const char* text);
bool iw_chat_wanted(const char* command);
