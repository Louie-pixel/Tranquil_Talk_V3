#pragma once
#include "RuntimeConfig.h"
#include <drogon/utils/Utilities.h>
#include <json/json.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <ctime>
#include <regex>
#include <stdexcept>

namespace rtc {
inline Json::Value configuration(std::time_t expiresAt) {
    const auto host = config::value("TURN_URL");
    const auto secret = config::value("TURN_SECRET");
    const bool relay = !host.empty() && !secret.empty();
    Json::Value result;
    result["relayAvailable"] = relay;
    result["iceTransportPolicy"] = relay ? "relay" : "all";
    auto& server = result["iceServers"][0];
    if (!relay) {
        server["urls"] = "stun:stun.l.google.com:19302";
        return result;
    }

    static const std::regex turnixHost(R"(^turns?:[a-z0-9-]+\.turnix\.io(?::[0-9]+)?(?:\?transport=(?:udp|tcp))?$)",
                                        std::regex_constants::icase);
    auto username = std::to_string(expiresAt);
    if (!std::regex_match(host, turnixHost)) username += ":" + drogon::utils::getUuid();
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (!HMAC(EVP_sha1(), secret.data(), static_cast<int>(secret.size()),
              reinterpret_cast<const unsigned char*>(username.data()), username.size(), digest, &length))
        throw std::runtime_error("Call relay credentials are unavailable");
    std::string credential(4 * ((length + 2) / 3) + 1, '\0');
    const auto encoded = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&credential[0]), digest, static_cast<int>(length));
    credential.resize(encoded);
    server["urls"] = host;
    server["username"] = username;
    server["credential"] = credential;
    return result;
}
}
