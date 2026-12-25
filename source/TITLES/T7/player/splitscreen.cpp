#include "TITLES/T7/includes.hpp"

static constexpr uint8_t ALWAYS_JUMP[] = { 0xEB };
static constexpr size_t LAYOUT_BYTES = 512;
static constexpr size_t WIDE_LAYOUT_FLOATS = 64;
static constexpr size_t TWO_PLAYER_TOP = 16;
static constexpr size_t TWO_PLAYER_BOTTOM = 20;
static constexpr size_t THREE_PLAYER_BOTTOM = 40;

static int fill_row(float* row, float y, float height)
{
    if (row[1] != y || row[3] != height || row[2] <= 0.0f)
        return 0;

    row[0] = 0.0f;
    row[2] = 1.0f;

    return 1;
}

bool t7_splitscreen_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t layouts = base + t7_addr::drawing::splitScreenLayouts;

    const bool branch = patch_code(base + t7_addr::drawing::SplitScreen_NarrowBranch, ALWAYS_JUMP, sizeof(ALWAYS_JUMP));

    int rows = 0;

    if (writable(layouts, LAYOUT_BYTES))
    {
        float* const wide = (float*)layouts + WIDE_LAYOUT_FLOATS;

        rows += fill_row(wide + TWO_PLAYER_TOP, 0.0f, 0.5f);
        rows += fill_row(wide + TWO_PLAYER_BOTTOM, 0.5f, 0.5f);
        rows += fill_row(wide + THREE_PLAYER_BOTTOM, 0.5f, 0.5f);
    }

    if (!branch || rows != 3)
        log_warning("splitscreen", "Split-screen views may not fill the screen, a patch failed.");

    return branch;
}
