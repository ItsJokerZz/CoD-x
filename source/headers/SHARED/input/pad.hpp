#pragma once

inline constexpr char PAD_MODULE[] = "libScePad.sprx";

using input_player_t = int (*)(int32_t user);

enum input_request_t : int
{
    INPUT_REQUEST_NONE,
    INPUT_REQUEST_CONSOLE,
    INPUT_REQUEST_LOG,
    INPUT_REQUEST_TYPE,
    INPUT_REQUEST_CHAT,
    INPUT_REQUEST_CHAT_TEAM,
    INPUT_REQUEST_CHAT_PARTY
};

bool input_block_install();
void input_set_player_resolver(input_player_t resolver);
bool input_start();
void input_stop();
void input_request(input_request_t request, int player);
bool input_dialog_open();
uint32_t input_cross_presses();
uint32_t input_pad_activity();
uint32_t input_pad_presses();
uint8_t input_left_stick_y(int player);
