#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace jades {
struct TargetInfo;
}

namespace jades::api {

void applyProviders(TargetInfo& target);

struct ProviderSummary {
    std::uint64_t id      = 0;
    std::string   uid;
    std::string   displayName;
    std::string   configIcon;
    bool          enabled = true;
};

std::vector<ProviderSummary> listProviders();
bool                         toggleProvider(std::uint64_t id);

} // namespace jades::api
