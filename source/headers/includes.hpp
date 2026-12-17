#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <string>
#include <array>
#include <random>
#include <unistd.h>
#include <sys/signal.h>

#include <kernel.h>
#include <libsysmodule.h>
#include <user_service.h>
#include <pad.h>
#include <ime_dialog.h>
#include <system_service.h>
#include <net.h>
#include <libssl.h>
#include <libhttp.h>

#define CODX_VERSION "3.00"
#define CODX_HASH "12da816"
#define CODX_BUILD 103

#define CODX_STR_RAW(value) #value
#define CODX_STR(value) CODX_STR_RAW(value)

#include "third_party/minhook/hde64.h"

#include "SHARED/console/args.hpp"
#include "SHARED/console/console.hpp"
#include "SHARED/console/config.hpp"
#include "SHARED/console/webconsole.hpp"
#include "SHARED/console/system.hpp"
#include "SHARED/console/edit.hpp"

#include "SHARED/core/sdk_defs.hpp"
#include "SHARED/core/utilities.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/core/embed.hpp"

#include "SHARED/crash/modules.hpp"
#include "SHARED/crash/report.hpp"
#include "SHARED/crash/crash.hpp"

#include "SHARED/memory/memory.hpp"
#include "SHARED/memory/patch.hpp"
#include "SHARED/memory/hook.hpp"
#include "SHARED/memory/code.hpp"
#include "SHARED/memory/scan.hpp"
#include "SHARED/memory/heap.hpp"
#include "SHARED/memory/arena.hpp"
#include "SHARED/memory/pool.hpp"

#include "SHARED/game/game.hpp"
#include "SHARED/game/title.hpp"
#include "SHARED/game/addresses.hpp"
#include "SHARED/game/lua.hpp"
#include "SHARED/game/lua_files.hpp"
#include "SHARED/game/lua_parts.hpp"
#include "SHARED/game/localize.hpp"

#include "SHARED/storage/file.hpp"
#include "SHARED/storage/data.hpp"
#include "SHARED/storage/cfg.hpp"
#include "SHARED/storage/block.hpp"
#include "SHARED/storage/sandbox.hpp"

#include "SHARED/image/png.hpp"
#include "SHARED/codec/flac.hpp"
#include "SHARED/codec/flacvoice.hpp"
#include "SHARED/image/draw.hpp"

#include "SHARED/crypto/sha1.hpp"
#include "SHARED/crypto/sha512.hpp"
#include "SHARED/crypto/der.hpp"
#include "SHARED/crypto/p521.hpp"
#include "SHARED/crypto/random.hpp"
#include "SHARED/crypto/seal.hpp"
#include "SHARED/core/clock.hpp"
#include "SHARED/crypto/identity.hpp"

#include "SHARED/overlay/lines.hpp"
#include "SHARED/overlay/overlay.hpp"
#include "SHARED/overlay/commands.hpp"

#include "SHARED/input/keyboard.hpp"
#include "SHARED/input/pad.hpp"
#include "SHARED/input/mouse.hpp"

#include "SHARED/net/packet.hpp"
#include "SHARED/net/info.hpp"
#include "SHARED/net/net.hpp"
#include "SHARED/net/addresses.hpp"
#include "SHARED/net/connect.hpp"
#include "SHARED/net/np.hpp"
#include "SHARED/net/password.hpp"
#include "SHARED/net/fragments.hpp"
#include "SHARED/net/json.hpp"
#include "SHARED/net/roots.hpp"
#include "SHARED/net/https.hpp"
#include "SHARED/net/serverlist.hpp"
#include "SHARED/net/web.hpp"
#include "SHARED/net/geoip.hpp"

#include "SHARED/gsc/compile.hpp"

#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/binds.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/input/keys.hpp"
#include "SHARED/input/kbm.hpp"
#include "SHARED/ui/draw.hpp"
#include "SHARED/ui/overlay.hpp"
#include "SHARED/ui/colors.hpp"
#include "SHARED/ui/chat.hpp"
#include "SHARED/ui/browser.hpp"
#include "SHARED/ui/localize.hpp"
#include "SHARED/gsc/mods.hpp"
#include "SHARED/gsc/loader.hpp"
#include "SHARED/console/commands/dvars.hpp"
#include "SHARED/console/commands/mods.hpp"
#include "SHARED/console/commands/server.hpp"
#include "SHARED/console/commands/commands.hpp"

#include "TITLES/titles.hpp"