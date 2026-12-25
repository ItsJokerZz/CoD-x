#pragma once

void t7_autorun_key(int32_t lc, int32_t key, bool down, bool repeat);
void t7_autorun_frame();
int32_t t7_slide_time(uintptr_t ps);
void t7_slide_cancel_reload(uintptr_t ps, int32_t slide_before);
void t7_third_person_apply(uintptr_t ps);
void t7_jump_height_apply(uintptr_t pm);
