#pragma once

#include <string>
#include <string_view>

namespace nxnow::input
{
inline std::string NormalizeGameInputName(std::string_view value)
{
    std::string normalized;
    for (unsigned char c : value)
    {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            normalized += static_cast<char>(c);
    }
    return normalized;
}

inline bool IsBattleNetStore(std::string_view store)
{
    const auto name = NormalizeGameInputName(store);
    return name == "bnet" || name == "battlenet" || name == "blizzard" ||
        name == "blizzardbattlenet";
}

inline bool IsWorldOfWarcraft(std::string_view title)
{
    const auto name = NormalizeGameInputName(title);
    return name.starts_with("worldofwarcraft") || name == "wow" ||
        name == "wowclassic" || name == "wowretail";
}

inline std::string ControllerLayoutForGame(std::string_view title, std::string_view selected)
{
    // The player's choice (Button mapping, or Swap A/B and X/Y) applies to
    // every game, WoW included: it depends on the controller in hand.
    (void)title;
    return std::string(selected);
}
} // namespace nxnow::input
