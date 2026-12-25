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

#define CODX_VERSION "4.00"

#define CODX_STR_RAW(value) #value
#define CODX_STR(value) CODX_STR_RAW(value)

#include "third_party/minhook/src/hde/hde64.h"

#include "SHARED/console/args.hpp"
#include "SHARED/console/console.hpp"
#include "SHARED/console/config.hpp"
#include "SHARED/console/webconsole.hpp"
#include "SHARED/console/commands/system.hpp"
#include "SHARED/console/output.hpp"
#include "SHARED/console/edit.hpp"

#include "SHARED/core/sdk_defs.hpp"
#include "SHARED/core/utilities.hpp"
#include "SHARED/core/log.hpp"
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
#include "SHARED/storage/sandbox.hpp"
#include "SHARED/storage/space.hpp"

#include "SHARED/image/png.hpp"
#include "SHARED/codec/flac.hpp"
#include "SHARED/codec/flacvoice.hpp"
#include "SHARED/codec/inflate.hpp"
#include "SHARED/codec/lzma.hpp"
#include "SHARED/image/draw.hpp"

#include "SHARED/crypto/sha1.hpp"
#include "SHARED/crypto/sha256.hpp"
#include "SHARED/crypto/sha512.hpp"
#include "SHARED/crypto/ecdsa.hpp"
#include "SHARED/crypto/x25519.hpp"
#include "SHARED/crypto/aes.hpp"
#include "SHARED/crypto/der.hpp"
#include "SHARED/crypto/rsa.hpp"
#include "SHARED/crypto/p521.hpp"
#include "SHARED/crypto/random.hpp"
#include "SHARED/crypto/seal.hpp"
#include "SHARED/core/clock.hpp"
#include "SHARED/crypto/identity.hpp"

#include "SHARED/overlay/lines.hpp"
#include "SHARED/overlay/overlay.hpp"
#include "SHARED/console/commands/overlay.hpp"

#include "SHARED/input/keyboard.hpp"
#include "SHARED/input/pad.hpp"
#include "SHARED/input/mouse.hpp"

#include "SHARED/net/packet.hpp"
#include "SHARED/net/info.hpp"
#include "SHARED/net/net.hpp"
#include "SHARED/net/host.hpp"
#include "SHARED/net/join.hpp"
#include "SHARED/net/wire.hpp"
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
#include "SHARED/net/authorities.hpp"
#include "SHARED/net/certificate.hpp"
#include "SHARED/net/tls.hpp"
#include "SHARED/net/http.hpp"
#include "SHARED/net/websocket.hpp"
#include "SHARED/net/fileshare.hpp"

#include "SHARED/steam/protobuf.hpp"
#include "SHARED/steam/session.hpp"
#include "SHARED/steam/auth.hpp"
#include "SHARED/steam/account.hpp"
#include "SHARED/steam/depot.hpp"

#include "SHARED/download/download.hpp"

#include "SHARED/update/release.hpp"
#include "SHARED/update/update.hpp"

#include "SHARED/gsc/compile.hpp"

#include "SHARED/game/engine.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/errors.hpp"
#include "SHARED/game/fastfiles.hpp"
#include "SHARED/game/name.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/game/unlock.hpp"
#include "SHARED/game/requests.hpp"
#include "SHARED/game/sealed.hpp"
#include "SHARED/game/earned.hpp"
#include "SHARED/game/stats.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/binds.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/input/keys.hpp"
#include "SHARED/input/kbm.hpp"
#include "SHARED/input/cursor.hpp"
#include "SHARED/ui/draw.hpp"
#include "SHARED/ui/overlay.hpp"
#include "SHARED/ui/colors.hpp"
#include "SHARED/ui/chat.hpp"
#include "SHARED/ui/fps.hpp"
#include "SHARED/ui/graphics.hpp"
#include "SHARED/ui/render_scale.hpp"
#include "SHARED/ui/browser.hpp"
#include "SHARED/ui/localize.hpp"
#include "SHARED/ui/motd.hpp"
#include "SHARED/ui/pictures.hpp"
#include "SHARED/gsc/mods.hpp"
#include "SHARED/gsc/loader.hpp"
#include "SHARED/console/commands/dvars.hpp"
#include "SHARED/console/commands/mods.hpp"
#include "SHARED/console/commands/server.hpp"
#include "SHARED/console/commands/network.hpp"
#include "SHARED/console/commands/profile.hpp"
#include "SHARED/console/commands/stats.hpp"
#include "SHARED/console/commands/ui.hpp"
#include "SHARED/console/commands/commands.hpp"

#include "TITLES/titles.hpp"