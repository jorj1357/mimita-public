#include "rpg/rpg-shop.h"

#include <exception>
#include <fstream>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"

namespace {
using json = nlohmann::json;
}

RpgShop& RpgShop::instance()
{
    static RpgShop shop;
    return shop;
}

bool RpgShop::load(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    try {
        json root;
        input >> root;
        if (!root.is_object() || !root.contains("offers") ||
            !root["offers"].is_array())
            return false;
        std::vector<RpgShopOffer> next;
        for (const auto& item : root["offers"]) {
            if (!item.is_object()) continue;
            RpgShopOffer offer;
            offer.id = item.value("id", std::string{});
            offer.name = item.value("name", std::string{});
            offer.description = item.value("description", std::string{});
            offer.item = item.value("item", std::string{});
            offer.kind = item.value("kind", std::string{"item"});
            offer.cost = item.value("cost", int64_t{0});
            offer.starter = item.value("starter", false);
            if (offer.id.empty() || offer.item.empty() || offer.cost < 0)
                continue;
            next.push_back(std::move(offer));
        }
        offers_ = std::move(next);
        loaded_ = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "rpg.shop.catalog.loaded", "config/rpg/shop.json",
            "authored RPG shop catalog loaded", 0,
            {{"offers", offers_.size()}, {"path", path}},
            __FILE__, __LINE__, __func__);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

const RpgShopOffer* RpgShop::find(const std::string& id) const
{
    for (const auto& offer : offers_)
        if (offer.id == id) return &offer;
    return nullptr;
}

bool RpgShop::purchase(const std::string& offerId, RpgProfileState& out,
                       std::string& error)
{
    if (!loaded_ && !load()) {
        error = "shop catalog unavailable";
        return false;
    }
    const RpgShopOffer* offer = find(offerId);
    if (!offer) {
        error = "unknown offer";
        return false;
    }
    auto& store = RpgProfileStore::instance();
    const RpgProfileState before = store.snapshot();
    if (before.items.find(offer->item) != before.items.end()) {
        error = "already owned";
        return false;
    }
    if (before.gold < offer->cost) {
        error = "insufficient gold";
        return false;
    }
    if (!store.purchase(offer->cost, offer->item)) {
        error = "purchase rejected";
        return false;
    }
    out = store.snapshot();
    error.clear();
    return true;
}
