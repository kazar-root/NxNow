#include "controller_layout.hpp"
#include "game_input_policy.hpp"

#include <cassert>

int main()
{
    using namespace nxnow;
    using namespace nxnow::input;
    for (const auto* store : {"BNET", "Battle.net", "battle net", "BLIZZARD", "Blizzard Battle.net"})
        assert(IsBattleNetStore(store));
    for (const auto* store : {"", "Steam", "Xbox", "Ubisoft Connect", "not-bnet"})
        assert(!IsBattleNetStore(store));
    for (const auto* title : {"World of Warcraft", "World of Warcraft Classic",
             "World of Warcraft®: The War Within", "WoW", "WOW Classic", "wow-retail"})
    {
        assert(IsWorldOfWarcraft(title));
        // The setting decides, as in every game, on every device.
        for (const auto* selected : {"Switch", "Xbox"})
            assert(ControllerLayoutForGame(title, selected) == selected);
    }
    for (const auto* title : {"Warcraft III", "Diablo IV", "Overwatch 2", "Wowhead", ""})
    {
        assert(!IsWorldOfWarcraft(title));
        for (const auto* selected : {"Switch", "Xbox"})
            assert(ControllerLayoutForGame(title, selected) == selected);
    }
}
