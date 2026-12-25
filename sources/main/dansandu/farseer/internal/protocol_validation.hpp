#pragma once

#include "dansandu/farseer/internal/protocol_definition.hpp"

#include <string_view>

namespace dansandu::farseer::internal::protocol_validation
{

void validateProtocolDefinition(
    const dansandu::farseer::internal::protocol_definition::ProtocolDefinition& protocolDefinition
);

// The protocol namespace must be nested inside the organization and artifact namespace because Praline requires all
// project sources to be placed inside the corresponding directory.
void validateProtocolNamespace(
    const dansandu::farseer::internal::protocol_definition::ProtocolDefinition& protocolDefinition,
    const std::string_view organization, const std::string_view artifact
);

}
