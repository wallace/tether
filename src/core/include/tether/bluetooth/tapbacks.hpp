#pragma once

#include <string>
#include <vector>

#include "tether/bluetooth/messages.hpp"

namespace tether::bluetooth {

    struct Tapback {
        std::string emoji;
        std::string quoted;
        bool attachment = false;
    };

    bool parse_tapback(const std::string& body, Tapback& out);

    bool tapback_quotes(const std::string& quoted, const std::string& body);

    std::string thread_of_quote(const MessageStore& store, const std::string& quoted);

    std::vector<int> tapback_targets(const std::vector<std::string>& bodies);

} // namespace tether::bluetooth
