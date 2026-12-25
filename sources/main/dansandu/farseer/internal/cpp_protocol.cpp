#include "dansandu/farseer/internal/cpp_protocol.hpp"
#include "dansandu/ballotin/string.hpp"

#include <cctype>
#include <format>
#include <sstream>

using dansandu::ballotin::string::join;
using dansandu::ballotin::string::split;
using dansandu::farseer::internal::protocol_definition::FieldDefinition;
using dansandu::farseer::internal::protocol_definition::MessageProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::ProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::RequestProtocolDefinition;

namespace dansandu::farseer::internal::cpp_protocol
{

namespace
{

// clang-format off
constexpr auto messageClassTemplate = 
R"(struct {3} {0}
{{
    struct {3} Metadata
    {{
        static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

        static void serializeHeaderless(const {0}& message, std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static {0} deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static void serializeWithHeader(const {0}& message, std::vector<uint8_t>& bytes);

        static std::vector<uint8_t> serializeWithHeader(const {0}& message);

        static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, std::any& message);

        static constexpr auto hasStaticSize = {1};

        static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{{{2}u}};
    }};

)";

constexpr auto requestClassTemplate =
R"(struct {3} {0}
{{
    struct {3} Metadata
    {{
        static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

        static void serializeHeaderless(const {0}& request, std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static {0} deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static void serializeWithHeader(const {0}& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes);

        static std::vector<uint8_t> serializeWithHeader(const {0}& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber);

        static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& request);

        static constexpr auto hasStaticSize = {1};

        static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{{{2}u}};
    }};

)";

constexpr auto responseClassTemplate =
R"(    struct {3} Response
    {{
        struct {3} Metadata
        {{
            static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

            static void serializeHeaderless(const Response& response, std::vector<uint8_t>& bytes, size_t& bitsOffset);

            static Response deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

            static void serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes);

            static std::vector<uint8_t> serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber);

            static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& response);

            static std::any invokeRequestCallback(const ::dansandu::farseer::UniqueFunction<Response({0}&&)>& callback, std::any&& request);

            static std::any getFailedResponse(const uint32_t errorCode, const std::string& errorMessage) noexcept;

            static constexpr auto hasStaticSize = {1};

            static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{{{2}u}};
        }};

)";

constexpr auto protocolIdentifierTemplate =
R"(::dansandu::farseer::ProtocolIdentifier {0}::Metadata::getProtocolIdentifier() noexcept
{{
    return ::dansandu::farseer::ProtocolIdentifier{{{1}u}};
}}

)";

constexpr auto messageSerializationWithHeaderTemplate =
R"(void {0}::Metadata::serializeWithHeader(const {0}& message, std::vector<uint8_t>& bytes)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize({0}::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    if constexpr ({0}::Metadata::hasStaticSize)
    {{
        ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::serialize(message, bytes, bitsOffset);
    }}
    else
    {{
        using ::dansandu::ballotin::binary::bitsPerByte;
        using ::dansandu::ballotin::binary::pushBitsMostSignificant;

        auto dynamicBytes = std::vector<uint8_t>{{}};
        auto dynamicBitsOffset = size_t{{0}};

        ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::serialize(message, dynamicBytes, dynamicBitsOffset);

        ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

        for (const auto byte : dynamicBytes)
        {{
            pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
        }}
    }}
}}

std::vector<uint8_t> {0}::Metadata::serializeWithHeader(const {0}& message)
{{
    auto bytes = std::vector<uint8_t>{{}};

    {0}::Metadata::serializeWithHeader(message, bytes);

    return bytes;
}}

)";

constexpr auto messageDeserializationWithHeaderTemplate =
R"(bool {0}::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, std::any& message)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if constexpr ({0}::Metadata::hasStaticSize)
    {{
        if (bitsPerByte * bytes.size() >= bitsOffset + {0}::Metadata::staticNumberOfBits.getUnderlying())
        {{
            message = ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::deserialize(bytes, bitsOffset);
            return true;
        }}
    }}
    else
    {{
        if (bitsPerByte * bytes.size() >= bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
        {{
            const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

            if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
            {{
                message = ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::deserialize(bytes, bitsOffset);

                return true;
            }}
        }}
    }}
    return false;
}}

)";

constexpr auto requestSerializationWithHeaderTemplate =
R"(void {0}::Metadata::serializeWithHeader(const {0}& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize({0}::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::serialize(sequenceNumber, bytes, bitsOffset);

    if constexpr ({0}::Metadata::hasStaticSize)
    {{
        ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::serialize(request, bytes, bitsOffset);
    }}
    else
    {{
        using ::dansandu::ballotin::binary::bitsPerByte;
        using ::dansandu::ballotin::binary::pushBitsMostSignificant;

        auto dynamicBytes = std::vector<uint8_t>{{}};
        auto dynamicBitsOffset = size_t{{0}};

        ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::serialize(request, dynamicBytes, dynamicBitsOffset);

        ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

        for (const auto byte : dynamicBytes)
        {{
            pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
        }}
    }}
}}

std::vector<uint8_t> {0}::Metadata::serializeWithHeader(const {0}& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber)
{{
    auto bytes = std::vector<uint8_t>{{}};

    {0}::Metadata::serializeWithHeader(request, sequenceNumber, bytes);

    return bytes;
}}

)";

constexpr auto requestDeserializationWithHeaderTemplate =
R"(bool {0}::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& request)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if constexpr ({0}::Metadata::hasStaticSize)
    {{
        if (bitsPerByte * bytes.size() >= bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) +
                                              {0}::Metadata::staticNumberOfBits.getUnderlying())
        {{
            sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);
            request = ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::deserialize(bytes, bitsOffset);
            return true;
        }}
    }}
    else
    {{
        if (bitsPerByte * bytes.size() >=
            bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
        {{
            sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);

            const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

            if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
            {{
                request = ::dansandu::farseer::binary_serialization::BinarySerializer<{0}>::deserialize(bytes, bitsOffset);

                return true;
            }}
        }}
    }}
    return false;
}}

)";

constexpr auto responseSerializationWithHeaderTemplate =
R"(void {0}::Response::Metadata::serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;
    using ::dansandu::ballotin::binary::pushBitsMostSignificant;

    const auto& casted = std::any_cast<const ::dansandu::farseer::Expected<{0}::Response>&>(response);

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize({0}::Response::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::serialize(sequenceNumber, bytes, bitsOffset);

    auto dynamicBytes = std::vector<uint8_t>{{}};
    auto dynamicBitsOffset = size_t{{0}};

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::Expected<{0}::Response>>::serialize(casted, dynamicBytes, dynamicBitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

    for (const auto byte : dynamicBytes)
    {{
        pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
    }}
}}

std::vector<uint8_t> {0}::Response::Metadata::serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber)
{{
    auto bytes = std::vector<uint8_t>{{}};

    {0}::Response::Metadata::serializeWithHeader(response, sequenceNumber, bytes);

    return bytes;
}}

)";

constexpr auto responseDeserializationWithHeaderTemplate =
R"(bool {0}::Response::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& response)
{{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if (bitsPerByte * bytes.size() >=
        bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
    {{
        sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);

        const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

        if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
        {{
            response = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::Expected<{0}::Response>>::deserialize(bytes, bitsOffset);

            return true;
        }}
    }}

    return false;
}}

)";

constexpr auto invokeRequestCallbackTemplate =
R"(std::any {0}::Response::Metadata::invokeRequestCallback(const ::dansandu::farseer::UniqueFunction<Response({0}&&)>& callback, std::any&& request)
{{
    try
    {{
        return ::dansandu::farseer::Expected<Response>::fromSuccess(callback(std::any_cast<{0}&&>(std::move(request))));
    }}
    catch (const ::dansandu::farseer::RequestProtocolError& exception)
    {{
        return ::dansandu::farseer::Expected<Response>::fromFailure(exception.getErrorCode(), exception.getErrorMessage());
    }}
    catch (const std::exception& exception)
    {{
        return ::dansandu::farseer::Expected<Response>::fromInternalServerError(exception.what());
    }}
    catch (...)
    {{
        return ::dansandu::farseer::Expected<Response>::fromInternalServerError();
    }}
}}

)";

constexpr auto getFailedResponseTemplate =
R"(std::any {0}::Response::Metadata::getFailedResponse(const uint32_t errorCode, const std::string& errorMessage) noexcept
{{
    return ::dansandu::farseer::Expected<Response>::fromFailure(errorCode, errorMessage);
}}

)";
// clang-format on

void generateMessages(
    const std::vector<MessageProtocolDefinition>& messages, std::ostream& stream, const std::string_view exportMacro
)
{
    for (const auto& message : messages)
    {
        stream << std::format(
            messageClassTemplate, message.name, message.hasStaticSize(),
            message.getStaticNumberOfBits().getUnderlying(), exportMacro
        );

        for (const auto& field : message.fields)
        {
            stream << "    " << field.typeDefinition.getCppType() << " " << field.name << ";\n";
        }

        stream << "};\n\n";
    }
}

void generateRequests(
    const std::vector<RequestProtocolDefinition>& requests, std::ostream& stream, const std::string_view exportMacro
)
{
    for (const auto& request : requests)
    {
        stream << std::format(
            requestClassTemplate, request.name, request.requestHasStaticSize(),
            request.getRequestStaticNumberOfBits().getUnderlying(), exportMacro
        );

        for (const auto& field : request.requestFields)
        {
            stream << "    " << field.typeDefinition.getCppType() << " " << field.name << ";\n";
        }

        stream << "\n";

        stream << std::format(
            responseClassTemplate, request.name, request.responseHasStaticSize(),
            request.getResponseStaticNumberOfBits().getUnderlying(), exportMacro
        );

        for (const auto& field : request.responseFields)
        {
            stream << "        " << field.typeDefinition.getCppType() << " " << field.name << ";\n";
        }

        stream << "    };\n"
               << "};\n\n";
    }
}

void generateMessageMetadataDefinition(const MessageProtocolDefinition& message, std::ostream& stream)
{
    stream << std::format(protocolIdentifierTemplate, message.name, message.getHashCode());

    if (message.fields.empty())
    {
        stream << "void " << message.name << "::Metadata::serializeHeaderless(const " << message.name
               << "&, std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream << "void " << message.name << "::Metadata::serializeHeaderless(const " << message.name
               << "& message, std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n";

    for (const auto& field : message.fields)
    {
        stream << "    ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::serialize(message." << field.name
               << ", bytes, bitsOffset);\n";
    }

    stream << "}\n\n";

    if (message.fields.empty())
    {
        stream << message.name << " " << message.name
               << "::Metadata::deserializeHeaderless(const std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream << message.name << " " << message.name
               << "::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n"
           << "    auto message = " << message.name << "{};\n";

    for (const auto& field : message.fields)
    {
        stream << "    message." << field.name << " = ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::deserialize(bytes, bitsOffset);\n";
    }

    stream << "    return message;\n"
           << "}\n\n";

    stream << std::format(messageSerializationWithHeaderTemplate, message.name)
           << std::format(messageDeserializationWithHeaderTemplate, message.name);
}

void generateRequestMetadataDefinition(const RequestProtocolDefinition& request, std::ostream& stream)
{
    stream << std::format(protocolIdentifierTemplate, request.name, request.getRequestHashCode());

    if (request.requestFields.empty())
    {
        stream << "void " << request.name << "::Metadata::serializeHeaderless(const " << request.name
               << "&, std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream << "void " << request.name << "::Metadata::serializeHeaderless(const " << request.name
               << "& request, std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n";

    for (const auto& field : request.requestFields)
    {
        stream << "    ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::serialize(request." << field.name
               << ", bytes, bitsOffset);\n";
    }

    stream << "}\n\n";

    if (request.requestFields.empty())
    {
        stream << request.name << " " << request.name
               << "::Metadata::deserializeHeaderless(const std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream << request.name << " " << request.name
               << "::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n"
           << "    auto request = " << request.name << "{};\n";

    for (const auto& field : request.requestFields)
    {
        stream << "    request." << field.name << " = ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::deserialize(bytes, bitsOffset);\n";
    }

    stream << "    return request;\n"
           << "}\n\n";

    stream << std::format(requestSerializationWithHeaderTemplate, request.name)
           << std::format(requestDeserializationWithHeaderTemplate, request.name);
}

void generateResponseMetadataDefinition(const RequestProtocolDefinition& request, std::ostream& stream)
{
    stream << std::format(protocolIdentifierTemplate, request.name + "::Response", request.getResponseHashCode());

    if (request.responseFields.empty())
    {
        stream << "void " << request.name << "::Response::Metadata::serializeHeaderless(const " << request.name
               << "::Response&, std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream << "void " << request.name << "::Response::Metadata::serializeHeaderless(const " << request.name
               << "::Response& response, std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n";

    for (const auto& field : request.responseFields)
    {
        stream << "    ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::serialize(response." << field.name
               << ", bytes, bitsOffset);\n";
    }

    stream << "}\n\n";

    if (request.responseFields.empty())
    {
        stream << request.name << "::Response " << request.name
               << "::Response::Metadata::deserializeHeaderless(const std::vector<uint8_t>&, size_t&)\n";
    }
    else
    {
        stream
            << request.name << "::Response " << request.name
            << "::Response::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)\n";
    }

    stream << "{\n"
           << "    auto response = " << request.name << "::Response{};\n";

    for (const auto& field : request.responseFields)
    {
        stream << "    response." << field.name << " = ::dansandu::farseer::binary_serialization::BinarySerializer<"
               << field.typeDefinition.getCppType() << ">::deserialize(bytes, bitsOffset);\n";
    }

    stream << "    return response;\n"
           << "}\n\n";

    stream << std::format(responseSerializationWithHeaderTemplate, request.name)
           << std::format(responseDeserializationWithHeaderTemplate, request.name)
           << std::format(invokeRequestCallbackTemplate, request.name)
           << std::format(getFailedResponseTemplate, request.name);
}

}

std::string generateProtocolCppHeader(
    const ProtocolDefinition& protocol, const std::string_view organization, const std::string_view artifact
)
{
    auto stream = std::ostringstream{};

    stream << std::boolalpha;

    const auto cppNamespace = join(split(protocol.fileNamespace, "."), "::");

    stream << "#pragma once\n\n"
           << "#include \"" << organization << "/" << artifact << "/" << "library_export.hpp\"\n"
           << "#include \"dansandu/farseer/common.hpp\"\n\n"
           << "namespace " << cppNamespace << "\n{\n\n";

    const auto toUppercase = [](const auto& string)
    {
        auto copy = static_cast<std::string>(string);

        for (auto& character : copy)
        {
            character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
        }

        return copy;
    };

    const auto exportMacro = toUppercase(organization) + "_" + toUppercase(artifact) + "_EXPORT";

    generateMessages(protocol.messages, stream, exportMacro);

    generateRequests(protocol.requests, stream, exportMacro);

    stream << "}\n";

    return stream.str();
}

std::string generateProtocolCppSource(const ProtocolDefinition& protocol)
{
    const auto cppInclude = join(split(protocol.fileNamespace, "."), "/");

    const auto cppNamespace = join(split(protocol.fileNamespace, "."), "::");

    auto stream = std::ostringstream{};

    stream << std::boolalpha;

    stream << "#include \"" << cppInclude << ".g.hpp\"\n"
           << "#include \"dansandu/ballotin/binary.hpp\"\n"
           << "#include \"dansandu/farseer/binary_serialization.hpp\"\n"
           << "#include \"dansandu/farseer/protocol_registry.hpp\"\n"
           << "#include \"dansandu/journey/macro.hpp\"\n\n"
           << "namespace " << cppNamespace << "\n{\n\n";

    for (const auto& message : protocol.messages)
    {
        generateMessageMetadataDefinition(message, stream);
    }

    for (const auto& request : protocol.requests)
    {
        generateRequestMetadataDefinition(request, stream);

        generateResponseMetadataDefinition(request, stream);
    }

    stream << "}\n\n";

    stream << "namespace\n{\n\n";

    for (const auto& message : protocol.messages)
    {
        stream
            << "const auto DANSANDU_JOURNEY_UNIQUE_NAME =\n"
            << "    "
               "::dansandu::farseer::protocol_registry::ProtocolRegistry::getGlobalInstance().registerMessageProtocol<"
            << cppNamespace << "::" << message.name << ">();\n\n";
    }

    for (const auto& request : protocol.requests)
    {
        stream
            << "const auto DANSANDU_JOURNEY_UNIQUE_NAME =\n"
            << "    "
               "::dansandu::farseer::protocol_registry::ProtocolRegistry::getGlobalInstance().registerRequestProtocol<"
            << cppNamespace << "::" << request.name << ">();\n\n";
    }

    stream << "}\n";

    return stream.str();
}

}
