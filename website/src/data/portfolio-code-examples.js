// Excerpts copied from the pinned Git revision; keep source links in sync.
export const codeExamples = [
  {
    "title": "Vehicle controller ownership",
    "topic": "C++ · state management",
    "path": "src/vehicles/vehicle-control-arbiter.cpp",
    "problem": "A stale vehicle ticket could release only part of a group.",
    "decision": "Validate every ticket before opening any gate. The two passes keep an invalid ticket from partially releasing the group.",
    "limit": "This excerpt shows the barrier logic. It does not establish thread safety or runtime behavior.",
    "line": 107,
    "lastLine": 125,
    "revision": "6cf2756ca031fc8001464703d0a2de12dcecc983",
    "code": "uint32_t VehicleControlArbiter::releaseAll(const VehicleControlTicket* tickets,\n                                           uint32_t count)\n{\n    if (!tickets)\n        return 0;\n    uint32_t released = 0;\n    // Validate the whole barrier before mutating: a stale handle must not let\n    // some participants move while others stay frozen.\n    for (uint32_t i = 0; i < count; ++i)\n        if (!find(tickets[i]))\n            return 0;\n    for (uint32_t i = 0; i < count; ++i) {\n        Entry* entry = find(tickets[i]);\n        if (entry->frozen)\n            ++released;\n        entry->frozen = false;\n    }\n    return released;\n}"
  },
  {
    "title": "Boolean mesh subtraction",
    "topic": "C++ · geometry",
    "path": "src/impact/boolean-mesh.cpp",
    "problem": "Repeated cuts need to preserve a valid mesh and report failures.",
    "decision": "Replay cutters against the canonical base using Manifold objects, validate each result, and return a structured error on failure.",
    "limit": "Manifold supplies the Boolean operations. The surrounding MiMITA code handles mesh conversion and result ownership.",
    "line": 580,
    "lastLine": 655,
    "revision": "6cf2756ca031fc8001464703d0a2de12dcecc983",
    "code": "BooleanCutResult booleanSubtractAll(const BooleanMesh& base,\n                                    const std::vector<BooleanCutter>& cutters)\n{\n    BooleanCutResult result;\n\n    if (base.indices.size() < 3u || base.vertices.empty())\n    {\n        result.error = BooleanError::InvalidTarget;\n        result.message = \"base mesh is empty\";\n        return result;\n    }\n\n    manifold::MeshGL baseGL = toMeshGL(base);\n    const uint32_t baseRunId = manifold::Manifold::ReserveIDs(1);\n    baseGL.runOriginalID = {baseRunId};\n    baseGL.runIndex = {0u};\n\n    manifold::Manifold difference(baseGL);\n    if (difference.Status() != manifold::Manifold::Error::NoError)\n    {\n        result.error = mapError(difference.Status());\n        result.message = std::string(\"target import failed: \") + errorText(difference.Status());\n        return result;\n    }\n    if (difference.IsEmpty())\n    {\n        result.error = BooleanError::InvalidTarget;\n        result.message = \"target mesh is empty\";\n        return result;\n    }\n\n    // Replay the authoritative cut history against the canonical base. Chaining\n    // in-memory Manifold objects avoids re-importing a seamed output mesh, which\n    // would require merge vectors and could drift.\n    for (const BooleanCutter& cutter : cutters)\n    {\n        if (!(cutter.radius > 0.0f))\n        {\n            result.error = BooleanError::InvalidCutter;\n            result.message = \"cutter radius must be positive\";\n            return result;\n        }\n\n        manifold::Manifold cutterManifold = (cutter.type == BooleanCutterType::Capsule)\n            ? buildCapsule(cutter)\n            : manifold::Manifold::Sphere((double)cutter.radius,\n                                         circularSegmentsForRadius(cutter.radius))\n                  .Translate(toVec3(cutter.localCenter));\n\n        if (cutterManifold.Status() != manifold::Manifold::Error::NoError ||\n            cutterManifold.IsEmpty())\n        {\n            result.error = BooleanError::InvalidCutter;\n            result.message = std::string(\"cutter construction failed: \") +\n                             errorText(cutterManifold.Status());\n            return result;\n        }\n\n        difference = difference - cutterManifold;\n        if (difference.Status() != manifold::Manifold::Error::NoError)\n        {\n            result.error = mapError(difference.Status());\n            result.message = std::string(\"boolean failed: \") + errorText(difference.Status());\n            return result;\n        }\n        if (difference.IsEmpty())\n        {\n            result.error = BooleanError::EmptyResult;\n            result.message = \"boolean produced an empty solid\";\n            return result;\n        }\n    }\n\n    fillResult(difference, baseRunId, base, result);\n    return result;\n}"
  },
  {
    "title": "Network packet layout",
    "topic": "C++ · protocol",
    "path": "src/network/schema/packet-header.h",
    "problem": "A change to a shared wire header can accidentally change its size.",
    "decision": "Define the packed header and enforce its 20-byte size at compile time with static_assert.",
    "limit": "The size check alone does not prove byte order, protocol compatibility, or packet validation.",
    "line": 34,
    "lastLine": 45,
    "revision": "6cf2756ca031fc8001464703d0a2de12dcecc983",
    "code": "struct PacketHeader\n{\n    uint32_t magic = PROTOCOL_MAGIC;\n    uint16_t version = PROTOCOL_VERSION;\n    uint8_t type = 0;\n    uint8_t reserved = 0;\n    uint32_t tick = 0;\n    uint32_t playerId = 0;\n    uint32_t transformEpoch = 0;\n};\n\nstatic_assert(sizeof(PacketHeader) == 20, \"PacketHeader wire size changed\");"
  }
]
