#include "dansandu/farseer/internal/protocol_validation.hpp"
#include "dansandu/farseer/exception.hpp"
#include "dansandu/farseer/internal/protocol_definition.hpp"

#include <format>
#include <set>
#include <string>
#include <string_view>

using dansandu::farseer::exception::DuplicateFieldNameError;
using dansandu::farseer::exception::DuplicateProtocolNameError;
using dansandu::farseer::exception::InvalidProtocolNamespaceError;
using dansandu::farseer::exception::MessageNameNotDefinedError;
using dansandu::farseer::exception::ProtocolFieldSelfReferenceError;
using dansandu::farseer::internal::protocol_definition::FieldDefinition;
using dansandu::farseer::internal::protocol_definition::MessageProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::ProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::RequestProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::Type;
using dansandu::farseer::internal::protocol_definition::TypeDefinition;

namespace dansandu::farseer::internal::protocol_validation
{

namespace
{

void validateFieldDefinitions(
    const std::vector<FieldDefinition>& fields, const std::set<std::string>& messageNames,
    const std::string_view protocolName
)
{
    auto fieldNames = std::set<std::string>{};

    for (const auto& field : fields)
    {
        auto queue = std::vector<const TypeDefinition*>{{&field.typeDefinition}};

        for (auto index = size_t{}; index < queue.size(); ++index)
        {
            const auto typeDefinition = queue[index];

            if (typeDefinition->getType() == Type::message)
            {
                if (protocolName == typeDefinition->getName())
                {
                    THROW(ProtocolFieldSelfReferenceError, "protocol ", protocolName, " field cannot reference itself");
                }

                if (!messageNames.contains(typeDefinition->getName()))
                {
                    THROW(MessageNameNotDefinedError, "the name ", typeDefinition->getName(), " was not defined");
                }
            }

            for (const auto& subType : typeDefinition->getSubtypes())
            {
                queue.push_back(&subType);
            }
        }

        if (fieldNames.contains(field.name))
        {
            THROW(DuplicateFieldNameError, "the field name ", field.name, " is already used by another field");
        }

        fieldNames.insert(field.name);
    }
}

void validateMessageDefinitions(
    const std::vector<MessageProtocolDefinition>& messages, std::set<std::string>& messageNames
)
{
    for (const auto& message : messages)
    {
        if (messageNames.contains(message.name))
        {
            THROW(
                DuplicateProtocolNameError, "the protocol name ", message.name, " is already used by another protocol"
            );
        }

        messageNames.insert(message.name);

        validateFieldDefinitions(message.fields, messageNames, message.name);
    }
}

void validateRequestDefinitions(
    const std::vector<RequestProtocolDefinition>& requests, const std::set<std::string>& messageNames
)
{
    auto requestNames = std::set<std::string>{};

    for (const auto& request : requests)
    {
        if (messageNames.contains(request.name) || requestNames.contains(request.name))
        {
            THROW(
                DuplicateProtocolNameError, "the protocol name ", request.name, " is already used by another protocol"
            );
        }

        requestNames.insert(request.name);

        validateFieldDefinitions(request.requestFields, messageNames, request.name);

        validateFieldDefinitions(request.responseFields, messageNames, request.name);
    }
}

}

void validateProtocolDefinition(const ProtocolDefinition& protocol)
{
    auto messageNames = std::set<std::string>{};

    validateMessageDefinitions(protocol.messages, messageNames);

    validateRequestDefinitions(protocol.requests, messageNames);
}

void validateProtocolNamespace(
    const ProtocolDefinition& protocol, const std::string_view organization, const std::string_view artifact
)
{
    const auto requiredPrefix = std::format("{}.{}.", organization, artifact);

    if (!protocol.fileNamespace.starts_with(requiredPrefix))
    {
        THROW(
            InvalidProtocolNamespaceError, "the protocol namespace ", protocol.fileNamespace, " must start with ",
            requiredPrefix
        );
    }
}

}
