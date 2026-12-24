// R-COLLECTION-SORT-01
#pragma once

#include <algorithm>
#include <functional>

namespace mimita::util {

enum class SortDirection { Ascending, Descending };

// Sort whole records by a projected key. Equal keys keep their input order.
// A caller may provide a comparator to define ordering for custom keys.
template <typename Iterator, typename Projection, typename Compare = std::less<>>
void sortBy(Iterator first, Iterator last, Projection key,
            SortDirection direction = SortDirection::Ascending, Compare compare = {})
{
    std::stable_sort(first, last, [&](const auto& a, const auto& b) {
        if (direction == SortDirection::Descending)
            return std::invoke(compare, std::invoke(key, b), std::invoke(key, a));
        return std::invoke(compare, std::invoke(key, a), std::invoke(key, b));
    });
}

} // namespace mimita::util
