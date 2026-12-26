// 08 24 2026, 10 50
/* purpose
* Compatibility umbrella for MiMITA packet IDs and domain schema headers.
* Packet encodings and field layouts live in the domain schema headers.
* Does NOT own transport sockets, validation policy, gameplay simulation, or rendering.
*/
#pragma once

#include <cstdint>

#include "network/schema/packet-ids.h"
#include "network/schema/packet-header.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-session.h"
#include "network/schema/packet-snapshot.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-player.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-physical.h"
#include "network/schema/packet-vehicle.h"
#include "network/schema/packet-input.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-avatar.h"
#include "network/schema/packet-luau.h"
