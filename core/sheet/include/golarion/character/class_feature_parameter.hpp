#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace golarion
{
    struct ClassFeatureParameter
    {
        std::string id;
        std::string name;
        std::string baseExpression;
        std::optional<int> minimum{};
    };

    inline bool isFeatureParameterResource(std::string_view name)
    {
        const auto prefix = name.starts_with("featureLevel.") ? std::string_view("featureLevel.") : std::string_view("featureParam.");
        if (!name.starts_with(prefix)) return false;
        name.remove_prefix(prefix.size());
        return !name.empty() && name.front() != '.' && name.back() != '.' && name.find("..") == name.npos
            && std::ranges::count(name, '.') >= (prefix == "featureLevel." ? 1 : 2)
            && std::ranges::all_of(name, [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '.'; });
    }

    inline std::string featureParameterResource(const std::string &owner, const std::string &featureId, const std::string &parameterId)
    {
        const auto resource = parameterId == "effectiveLevel" ? "featureLevel." + owner + "." + featureId
            : "featureParam." + owner + "." + featureId + "." + parameterId;
        if (parameterId.empty() || parameterId.find('.') != std::string::npos || !isFeatureParameterResource(resource))
            throw std::invalid_argument("invalid class feature parameter identifier");
        return resource;
    }
}
