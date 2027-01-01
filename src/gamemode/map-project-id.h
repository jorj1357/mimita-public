// 2026-12-31
/* purpose
 * Identify authored project map ids without widening the map-config header
 * dependency graph. Format: project:<project_id>; the project working map.json
 * is the map document and arena1 is its base world.
 */
#pragma once

#include <string>

namespace MimitaMapProject {

inline bool isProjectMapId(const std::string& mapId)
{
    return mapId.rfind("project:", 0) == 0 && mapId.size() > 8;
}

inline std::string projectIdFromMapId(const std::string& mapId)
{
    return isProjectMapId(mapId) ? mapId.substr(8) : std::string();
}

} // namespace MimitaMapProject
