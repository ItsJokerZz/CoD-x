#pragma once

void t7_pad_binds_frame();
bool t7_pad_binds_apply(const console_args_t& args, int player);
void t7_pad_binds_key(int32_t lc, int32_t key, bool down, bool repeat);
void t7_pad_binds_quiet(int32_t lc, int32_t key, bool quiet);
