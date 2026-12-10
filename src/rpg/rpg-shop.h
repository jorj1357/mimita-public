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

// Owns the authored RPG shop catalog. Purchases are server transactions owned
// by RpgProfileStore::purchaseSessionProfile; this class only reads offers.
class RpgShop
{
public:
    static RpgShop& instance();

    bool load(const std::string& path = "config/rpg/shop.json");
    const std::vector<RpgShopOffer>& offers() const { return offers_; }
    const RpgShopOffer* find(const std::string& id) const;

private:
    RpgShop() = default;
    std::vector<RpgShopOffer> offers_;
    bool loaded_ = false;
};
