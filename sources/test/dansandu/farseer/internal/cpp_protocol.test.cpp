#include "dansandu/farseer/internal/cpp_protocol.hpp"
#include "dansandu/farseer/internal/protocol_definition_parsing.hpp"
#include "dansandu/radiance/radiance.hpp"

using dansandu::farseer::internal::cpp_protocol::generateProtocolCppHeader;
using dansandu::farseer::internal::cpp_protocol::generateProtocolCppSource;
using dansandu::farseer::internal::protocol_definition_parsing::parseProtocolDefinition;

TEST_CLASS(CppProtocolTest)
{
public:
    TEST_METHOD(message_protocol)
    {
        const auto text = R"(namespace organization.artifact.protocol;

message MyMessage
{
    i32 integer;
    bool boolean;
}
)";

        const auto expectedHeader = R"(#pragma once

#include "organization/artifact/library_export.hpp"
#include "dansandu/farseer/common.hpp"

namespace organization::artifact::protocol
{

struct ORGANIZATION_ARTIFACT_EXPORT MyMessage
{
    struct ORGANIZATION_ARTIFACT_EXPORT Metadata
    {
        static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

        static void serializeHeaderless(const MyMessage& message, std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static MyMessage deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static void serializeWithHeader(const MyMessage& message, std::vector<uint8_t>& bytes);

        static std::vector<uint8_t> serializeWithHeader(const MyMessage& message);

        static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, std::any& message);

        static constexpr auto hasStaticSize = true;

        static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{33u};
    };

    int32_t integer;
    bool boolean;
};

}
)";

        const auto expectedSource = R"(#include "organization/artifact/protocol.g.hpp"
#include "dansandu/ballotin/binary.hpp"
#include "dansandu/farseer/binary_serialization.hpp"
#include "dansandu/farseer/protocol_registry.hpp"
#include "dansandu/journey/macro.hpp"

namespace organization::artifact::protocol
{

::dansandu::farseer::ProtocolIdentifier MyMessage::Metadata::getProtocolIdentifier() noexcept
{
    return ::dansandu::farseer::ProtocolIdentifier{1986501203u};
}

void MyMessage::Metadata::serializeHeaderless(const MyMessage& message, std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    ::dansandu::farseer::binary_serialization::BinarySerializer<int32_t>::serialize(message.integer, bytes, bitsOffset);
    ::dansandu::farseer::binary_serialization::BinarySerializer<bool>::serialize(message.boolean, bytes, bitsOffset);
}

MyMessage MyMessage::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    auto message = MyMessage{};
    message.integer = ::dansandu::farseer::binary_serialization::BinarySerializer<int32_t>::deserialize(bytes, bitsOffset);
    message.boolean = ::dansandu::farseer::binary_serialization::BinarySerializer<bool>::deserialize(bytes, bitsOffset);
    return message;
}

void MyMessage::Metadata::serializeWithHeader(const MyMessage& message, std::vector<uint8_t>& bytes)
{
    using ::dansandu::ballotin::binary::bitsPerByte;

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize(MyMessage::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    if constexpr (MyMessage::Metadata::hasStaticSize)
    {
        ::dansandu::farseer::binary_serialization::BinarySerializer<MyMessage>::serialize(message, bytes, bitsOffset);
    }
    else
    {
        using ::dansandu::ballotin::binary::bitsPerByte;
        using ::dansandu::ballotin::binary::pushBitsMostSignificant;

        auto dynamicBytes = std::vector<uint8_t>{};
        auto dynamicBitsOffset = size_t{0};

        ::dansandu::farseer::binary_serialization::BinarySerializer<MyMessage>::serialize(message, dynamicBytes, dynamicBitsOffset);

        ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

        for (const auto byte : dynamicBytes)
        {
            pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
        }
    }
}

std::vector<uint8_t> MyMessage::Metadata::serializeWithHeader(const MyMessage& message)
{
    auto bytes = std::vector<uint8_t>{};

    MyMessage::Metadata::serializeWithHeader(message, bytes);

    return bytes;
}

bool MyMessage::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, std::any& message)
{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if constexpr (MyMessage::Metadata::hasStaticSize)
    {
        if (bitsPerByte * bytes.size() >= bitsOffset + MyMessage::Metadata::staticNumberOfBits.getUnderlying())
        {
            message = ::dansandu::farseer::binary_serialization::BinarySerializer<MyMessage>::deserialize(bytes, bitsOffset);
            return true;
        }
    }
    else
    {
        if (bitsPerByte * bytes.size() >= bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
        {
            const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

            if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
            {
                message = ::dansandu::farseer::binary_serialization::BinarySerializer<MyMessage>::deserialize(bytes, bitsOffset);

                return true;
            }
        }
    }
    return false;
}

}

namespace
{

const auto DANSANDU_JOURNEY_UNIQUE_NAME =
    ::dansandu::farseer::protocol_registry::ProtocolRegistry::getGlobalInstance().registerMessageProtocol<organization::artifact::protocol::MyMessage>();

}
)";

        const auto protocol = parseProtocolDefinition(text);

        const auto header = generateProtocolCppHeader(protocol, "organization", "artifact");

        REQUIRE(header == expectedHeader);

        const auto source = generateProtocolCppSource(protocol);

        REQUIRE(source == expectedSource);
    }

    TEST_METHOD(request_protocol)
    {
        const auto text = R"(namespace organization.artifact.protocol;

request MyRequest
{
    string user;
    string password;

    response
    {
        list<string> contacts;
        u64 authenticationToken;
    }
}
)";

        const auto expectedHeader = R"(#pragma once

#include "organization/artifact/library_export.hpp"
#include "dansandu/farseer/common.hpp"

namespace organization::artifact::protocol
{

struct ORGANIZATION_ARTIFACT_EXPORT MyRequest
{
    struct ORGANIZATION_ARTIFACT_EXPORT Metadata
    {
        static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

        static void serializeHeaderless(const MyRequest& request, std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static MyRequest deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

        static void serializeWithHeader(const MyRequest& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes);

        static std::vector<uint8_t> serializeWithHeader(const MyRequest& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber);

        static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& request);

        static constexpr auto hasStaticSize = false;

        static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{0u};
    };

    std::string user;
    std::string password;

    struct ORGANIZATION_ARTIFACT_EXPORT Response
    {
        struct ORGANIZATION_ARTIFACT_EXPORT Metadata
        {
            static ::dansandu::farseer::ProtocolIdentifier getProtocolIdentifier() noexcept;

            static void serializeHeaderless(const Response& response, std::vector<uint8_t>& bytes, size_t& bitsOffset);

            static Response deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset);

            static void serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes);

            static std::vector<uint8_t> serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber);

            static bool tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& response);

            static std::any invokeRequestCallback(const ::dansandu::farseer::UniqueFunction<Response(MyRequest&&)>& callback, std::any&& request);

            static std::any getFailedResponse(const uint32_t errorCode, const std::string& errorMessage) noexcept;

            static constexpr auto hasStaticSize = false;

            static constexpr auto staticNumberOfBits = ::dansandu::farseer::ProtocolSize{64u};
        };

        std::vector<std::string> contacts;
        uint64_t authenticationToken;
    };
};

}
)";

        const auto expectedSource = R"(#include "organization/artifact/protocol.g.hpp"
#include "dansandu/ballotin/binary.hpp"
#include "dansandu/farseer/binary_serialization.hpp"
#include "dansandu/farseer/protocol_registry.hpp"
#include "dansandu/journey/macro.hpp"

namespace organization::artifact::protocol
{

::dansandu::farseer::ProtocolIdentifier MyRequest::Metadata::getProtocolIdentifier() noexcept
{
    return ::dansandu::farseer::ProtocolIdentifier{1356265941u};
}

void MyRequest::Metadata::serializeHeaderless(const MyRequest& request, std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    ::dansandu::farseer::binary_serialization::BinarySerializer<std::string>::serialize(request.user, bytes, bitsOffset);
    ::dansandu::farseer::binary_serialization::BinarySerializer<std::string>::serialize(request.password, bytes, bitsOffset);
}

MyRequest MyRequest::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    auto request = MyRequest{};
    request.user = ::dansandu::farseer::binary_serialization::BinarySerializer<std::string>::deserialize(bytes, bitsOffset);
    request.password = ::dansandu::farseer::binary_serialization::BinarySerializer<std::string>::deserialize(bytes, bitsOffset);
    return request;
}

void MyRequest::Metadata::serializeWithHeader(const MyRequest& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes)
{
    using ::dansandu::ballotin::binary::bitsPerByte;

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize(MyRequest::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::serialize(sequenceNumber, bytes, bitsOffset);

    if constexpr (MyRequest::Metadata::hasStaticSize)
    {
        ::dansandu::farseer::binary_serialization::BinarySerializer<MyRequest>::serialize(request, bytes, bitsOffset);
    }
    else
    {
        using ::dansandu::ballotin::binary::bitsPerByte;
        using ::dansandu::ballotin::binary::pushBitsMostSignificant;

        auto dynamicBytes = std::vector<uint8_t>{};
        auto dynamicBitsOffset = size_t{0};

        ::dansandu::farseer::binary_serialization::BinarySerializer<MyRequest>::serialize(request, dynamicBytes, dynamicBitsOffset);

        ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

        for (const auto byte : dynamicBytes)
        {
            pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
        }
    }
}

std::vector<uint8_t> MyRequest::Metadata::serializeWithHeader(const MyRequest& request, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber)
{
    auto bytes = std::vector<uint8_t>{};

    MyRequest::Metadata::serializeWithHeader(request, sequenceNumber, bytes);

    return bytes;
}

bool MyRequest::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& request)
{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if constexpr (MyRequest::Metadata::hasStaticSize)
    {
        if (bitsPerByte * bytes.size() >= bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) +
                                              MyRequest::Metadata::staticNumberOfBits.getUnderlying())
        {
            sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);
            request = ::dansandu::farseer::binary_serialization::BinarySerializer<MyRequest>::deserialize(bytes, bitsOffset);
            return true;
        }
    }
    else
    {
        if (bitsPerByte * bytes.size() >=
            bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
        {
            sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);

            const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

            if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
            {
                request = ::dansandu::farseer::binary_serialization::BinarySerializer<MyRequest>::deserialize(bytes, bitsOffset);

                return true;
            }
        }
    }
    return false;
}

::dansandu::farseer::ProtocolIdentifier MyRequest::Response::Metadata::getProtocolIdentifier() noexcept
{
    return ::dansandu::farseer::ProtocolIdentifier{1631866348u};
}

void MyRequest::Response::Metadata::serializeHeaderless(const MyRequest::Response& response, std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    ::dansandu::farseer::binary_serialization::BinarySerializer<std::vector<std::string>>::serialize(response.contacts, bytes, bitsOffset);
    ::dansandu::farseer::binary_serialization::BinarySerializer<uint64_t>::serialize(response.authenticationToken, bytes, bitsOffset);
}

MyRequest::Response MyRequest::Response::Metadata::deserializeHeaderless(const std::vector<uint8_t>& bytes, size_t& bitsOffset)
{
    auto response = MyRequest::Response{};
    response.contacts = ::dansandu::farseer::binary_serialization::BinarySerializer<std::vector<std::string>>::deserialize(bytes, bitsOffset);
    response.authenticationToken = ::dansandu::farseer::binary_serialization::BinarySerializer<uint64_t>::deserialize(bytes, bitsOffset);
    return response;
}

void MyRequest::Response::Metadata::serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes)
{
    using ::dansandu::ballotin::binary::bitsPerByte;
    using ::dansandu::ballotin::binary::pushBitsMostSignificant;

    const auto& casted = std::any_cast<const ::dansandu::farseer::Expected<MyRequest::Response>&>(response);

    auto bitsOffset = bitsPerByte * bytes.size();

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolIdentifier>::serialize(MyRequest::Response::Metadata::getProtocolIdentifier(), bytes, bitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::serialize(sequenceNumber, bytes, bitsOffset);

    auto dynamicBytes = std::vector<uint8_t>{};
    auto dynamicBitsOffset = size_t{0};

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::Expected<MyRequest::Response>>::serialize(casted, dynamicBytes, dynamicBitsOffset);

    ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::serialize(::dansandu::farseer::ProtocolSize::fromSizeType(dynamicBitsOffset), bytes, bitsOffset);

    for (const auto byte : dynamicBytes)
    {
        pushBitsMostSignificant(bytes, bitsOffset, byte, bitsPerByte);
    }
}

std::vector<uint8_t> MyRequest::Response::Metadata::serializeWithHeader(const std::any& response, const ::dansandu::farseer::ProtocolSequenceNumber sequenceNumber)
{
    auto bytes = std::vector<uint8_t>{};

    MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber, bytes);

    return bytes;
}

bool MyRequest::Response::Metadata::tryDeserializeWithHeader(const std::vector<uint8_t>& bytes, size_t& bitsOffset, ::dansandu::farseer::ProtocolSequenceNumber& sequenceNumber, std::any& response)
{
    using ::dansandu::ballotin::binary::bitsPerByte;

    if (bitsPerByte * bytes.size() >=
        bitsOffset + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSequenceNumber) + bitsPerByte * sizeof(::dansandu::farseer::ProtocolSize))
    {
        sequenceNumber = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSequenceNumber>::deserialize(bytes, bitsOffset);

        const auto dynamicNumberOfBits = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::ProtocolSize>::deserialize(bytes, bitsOffset);

        if (bitsPerByte * bytes.size() >= bitsOffset + dynamicNumberOfBits.getUnderlying())
        {
            response = ::dansandu::farseer::binary_serialization::BinarySerializer<::dansandu::farseer::Expected<MyRequest::Response>>::deserialize(bytes, bitsOffset);

            return true;
        }
    }

    return false;
}

std::any MyRequest::Response::Metadata::invokeRequestCallback(const ::dansandu::farseer::UniqueFunction<Response(MyRequest&&)>& callback, std::any&& request)
{
    try
    {
        return ::dansandu::farseer::Expected<Response>::fromSuccess(callback(std::any_cast<MyRequest&&>(std::move(request))));
    }
    catch (const ::dansandu::farseer::RequestProtocolError& exception)
    {
        return ::dansandu::farseer::Expected<Response>::fromFailure(exception.getErrorCode(), exception.getErrorMessage());
    }
    catch (const std::exception& exception)
    {
        return ::dansandu::farseer::Expected<Response>::fromInternalServerError(exception.what());
    }
    catch (...)
    {
        return ::dansandu::farseer::Expected<Response>::fromInternalServerError();
    }
}

std::any MyRequest::Response::Metadata::getFailedResponse(const uint32_t errorCode, const std::string& errorMessage) noexcept
{
    return ::dansandu::farseer::Expected<Response>::fromFailure(errorCode, errorMessage);
}

}

namespace
{

const auto DANSANDU_JOURNEY_UNIQUE_NAME =
    ::dansandu::farseer::protocol_registry::ProtocolRegistry::getGlobalInstance().registerRequestProtocol<organization::artifact::protocol::MyRequest>();

}
)";
        const auto protocol = parseProtocolDefinition(text);

        const auto header = generateProtocolCppHeader(protocol, "organization", "artifact");

        REQUIRE(header == expectedHeader);

        const auto source = generateProtocolCppSource(protocol);

        REQUIRE(source == expectedSource);
    }

    TEST_METHOD(export_macro_with_non_letter_characters)
    {
        const auto text = R"(namespace my_organization.artifact_2.protocol;

message MyMessage
{
    i32 integer;
}
)";

        const auto protocol = parseProtocolDefinition(text);

        const auto header = generateProtocolCppHeader(protocol, "my_organization", "artifact_2");

        REQUIRE(header.find("#include \"my_organization/artifact_2/library_export.hpp\"\n") != std::string::npos);

        REQUIRE(header.find("struct MY_ORGANIZATION_ARTIFACT_2_EXPORT MyMessage\n") != std::string::npos);

        REQUIRE(header.find("    struct MY_ORGANIZATION_ARTIFACT_2_EXPORT Metadata\n") != std::string::npos);
    }
};
