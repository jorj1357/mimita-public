#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "rpg/rpg-profile-store.h"

struct RpgShopOffer
{
    std::string id;
    std::string name;
    std::string description;
    std::string item;
    std::string kind; // weapon, upgrade, item
    int64_t cost = 0;
    bool starter = false;
};

// Owns the authored RPG shop catalog and the purchase transaction. The
// profile store owns gold/items; this class only validates the offer and
// delegates the atomic spend/grant.
class RpgShop
{
public:
    static RpgShop& instance();

    bool load(const std::string& path = "config/rpg/shop.json");
    const std::vector<RpgShopOffer>& offers() const { return offers_; }
    const RpgShopOffer* find(const std::string& id) const;

    // Returns false and sets `error` when the offer is unknown, already owned,
    // or unaffordable. On success `out` is the new profile snapshot.
    bool purchase(const std::string& offerId, RpgProfileState& out,
                  std::string& error);

private:
    RpgShop() = default;
    std::vector<RpgShopOffer> offers_;
    bool loaded_ = false;
};
