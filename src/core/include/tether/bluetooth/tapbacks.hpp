#pragma once

#include <string>
#include <vector>

namespace tether::bluetooth {

    struct Tapback {
        std::string emoji;
        std::string quoted;
        bool attachment = false;
    };

    bool parse_tapback(const std::string& body, Tapback& out);

    std::vector<int> tapback_targets(const std::vector<std::string>& bodies);

} // namespace tether::bluetooth
