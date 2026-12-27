// 2026-12-26
/* purpose
* Compatibility umbrella for physics/collision vocabulary headers.
* Split by concept so consumers include only the primitive/body/mesh/owner subset
* they actually name; no duplicate definitions live here.
*/
#pragma once
#include "physics/physics-body-types.h"
#include "physics/collision-primitives.h"
#include "physics/collision-sweep-hit.h"
#include "physics/collision-contact.h"

#include "physics/collision-constants.h"
#include "physics/collision-owner-kind.h"
#include "physics/collision-mesh-types.h"
