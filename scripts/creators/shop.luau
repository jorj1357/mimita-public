-- @bind world
-- @context server
-- @capabilities interaction.add, interaction.on_activate, shop.offers, shop.purchase, log.warn
-- Physical shop stands. Copy into a world project's ServerScriptService.
-- Disable the counter's existing shop.open interaction if replacing its UI.
-- Positions below are based on the saved rpg2012 counter. Adjust in the editor.
local shops = {
    {
        id = "rpg2012_counter",
        stands = {
            {
                offer = "mace",
                position = { x = 6, y = -15.096258, z = 53.912472 },
                radius = 4.5,
            },
        },
    },
}

local offers = {}
for _, offer in ipairs(mimita.shop.offers()) do
    offers[offer.id] = offer
end

local targets = {}
local occupied = {}
local function overlaps(stand)
    local p = stand.position
    for _, other in ipairs(occupied) do
        local q = other.position
        local dx, dy, dz = p.x - q.x, p.y - q.y, p.z - q.z
        local reach = stand.radius + other.radius
        if dx * dx + dy * dy + dz * dz <= reach * reach then
            return true
        end
    end
    return false
end

for _, shop in ipairs(shops) do
    for _, stand in ipairs(shop.stands) do
        local offer = offers[stand.offer]
        if not offer or not stand.position or not stand.radius or stand.radius <= 0 then
            mimita.log.warn("Shop " .. shop.id .. ": invalid stand or unknown offer")
        elseif overlaps(stand) then
            mimita.log.warn("Shop " .. shop.id .. ": overlapping stand skipped")
        else
            local prompt = string.format("Buy %s (%d gold)", offer.name, offer.cost)
            local target = mimita.interaction.add({
                position = stand.position,
                radius = stand.radius,
                tag = prompt,
            })
            targets[target] = offer.id
            table.insert(occupied, stand)
        end
    end
end

mimita.interaction.on_activate(function(event)
    local offerId = targets[event.target]
    if offerId then
        -- The server shop owner validates balance, ownership and the transaction.
        -- The return value indicates submission, not purchase success.
        mimita.shop.purchase(event.player, offerId)
    end
end)
