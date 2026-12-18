#pragma once

#include <string>
#include <vector>

namespace MimitaProjectCatalog {

struct Project {
    // Stable catalog identity: "<kind>:<sourceId>" (for example video:video-video).
    std::string id;
    std::string kind;       // video, map, game, audio, image, animation, other
    std::string editor;     // video, map
    std::string sourceId;   // store-local id
    std::string title;
    std::string owner;
    std::string createdAtUtc;
    std::string updatedAtUtc;
    std::string location;   // authoritative directory
    std::string scope = "local";   // my, shared, other (honest current capability)
    bool remote = false;
    std::string syncStatus = "local"; // local, missing, corrupt
    bool missingAssets = false;
    std::string missingDetail;
    bool automated = false;
    std::string source;     // creative, world, legacy-video
};

struct ListResult {
    bool ok = true;
    bool rootMissing = false;
    std::string error;
    std::vector<std::string> warnings;
    std::vector<Project> projects;
};

// Aggregates existing authoritative stores without moving/deleting data.
ListResult list(bool includeAutomated = false);

// Returns true when an id/name matches an automated proof/test project pattern.
bool isAutomatedName(const std::string& id, const std::string& title);

std::string findProjectOwner(const std::string& catalogId);

void registerCatalogCommands();

}  // namespace MimitaProjectCatalog
