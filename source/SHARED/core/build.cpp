#include "includes.hpp"
#include "SHARED/core/build.hpp"

const char CODX_BUILD_NAME[] = CODX_STR(CODX_BUILD) " " CODX_HASH;
const char OVERLAY_WATERMARK[] = "CoD-x v" CODX_VERSION " build " CODX_STR(CODX_BUILD) " " CODX_HASH;
const char OVERLAY_BUILD_LINE[] = "v" CODX_VERSION " build " CODX_STR(CODX_BUILD) " " CODX_HASH " orbis";

extern "C" __attribute__((used, visibility("hidden"))) const char codx_release_mark[] = "CoD-x release " CODX_VERSION "." CODX_STR(CODX_BUILD);
