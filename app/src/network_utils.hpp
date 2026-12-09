#pragma once

#include "network_quality_policy.hpp"

#include <string>

namespace nxnow {

enum class NetworkConnectionType {
    Unknown,
    Wifi,
    Ethernet,
    Cellular,
};

struct NetworkConnectionInfo {
    bool connected = true;
    NetworkConnectionType type = NetworkConnectionType::Unknown;
    network::WifiBand wifi_band = network::WifiBand::Unknown;
    // Bars of the Wi-Fi or mobile signal, 0 to 3; -1 when the system does not
    // tell (iPhone and iPad: Apple gives apps no signal strength).
    int signal_strength = -1;
    // The mobile network's generation, e.g. "5G" or "4G"; empty when unknown.
    std::string radio;
};

class NetworkUtils {
public:
    static std::string GetLocalIPAddress();
    static NetworkConnectionInfo GetConnectionInfo();
    static bool HasInternetConnection();
};

} // namespace nxnow
