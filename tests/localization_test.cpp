#include "localization.hpp"

#include <cassert>
#include <set>

int main()
{
    const auto& languages = nxnow::InterfaceLanguageOptions();
    assert(languages.size() == 8);

    std::set<std::string> codes;
    for (const auto& language : languages)
    {
        assert(!language.code.empty());
        assert(!language.label.empty());
        assert(codes.insert(language.code).second);

        nxnow::SetInterfaceLanguage(language.code);
        assert(nxnow::GetInterfaceLanguage() == language.code);
        assert(!nxnow::Tr("Settings").empty());
        assert(!nxnow::Tr("Store").empty());
        assert(!nxnow::Tr("Library").empty());
        assert(!nxnow::Tr("Language").empty());
        if (language.code != "en")
        {
            assert(nxnow::Tr("Loading...") != "Loading...");
            assert(nxnow::Tr("Next") != "Next");
            assert(nxnow::Tr("Previous") != "Previous");
        }
    }

    nxnow::SetInterfaceLanguage("unsupported");
    assert(nxnow::GetInterfaceLanguage() == "en");
    assert(nxnow::Tr("Untranslated technical message") ==
           "Untranslated technical message");
    nxnow::SetInterfaceLanguage("fr");
    assert(nxnow::Tr("Next stream") == "Prochain flux");
    assert(nxnow::Tr("Same as NxNow") == "Comme NxNow");
    for (const char* key : {"Guest", "No account", "Play", "Last played", "Last Played", "Last Added",
        "All", "Auto", "Change", "Create Switch shortcut", "New QR code", "Choose a login provider",
        "Display FPS", "Packet loss", "Cancel launch", "Loading game description...", "Enter"})
        assert(nxnow::Tr(key) != key);
    assert(nxnow::TrFormat("Account connected: {0}", {"Player"}) == "Compte connecté : Player");
    assert(nxnow::Tr("Swap A/B and X/Y, in Settings, applies to every game, World of Warcraft included.") ==
           "Inverser A/B et X/Y, dans les réglages, s’applique à tous les jeux, World of Warcraft compris.");
    return 0;
}
