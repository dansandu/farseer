#pragma once

#include "dansandu/ballotin/function.hpp"
#include "dansandu/ballotin/type_prototype.hpp"
#include "dansandu/farseer/exception.hpp"
#include "dansandu/farseer/expected.hpp"
#include "dansandu/farseer/library_export.hpp"

#include <any>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dansandu::farseer
{

using dansandu::farseer::expected::Expected;

using dansandu::farseer::exception::RequestProtocolError;

using dansandu::ballotin::function::UniqueFunction;

class ProtocolIdentifierTag
{
};

using ProtocolIdentifier = dansandu::ballotin::type_prototype::TypePrototype<
    ProtocolIdentifierTag, uint32_t,
    dansandu::ballotin::type_prototype::TypeFeature::underlyingConversion |
        dansandu::ballotin::type_prototype::TypeFeature::stringConversion |
        dansandu::ballotin::type_prototype::TypeFeature::equality |
        dansandu::ballotin::type_prototype::TypeFeature::inequality>;

static_assert(
    sizeof(ProtocolIdentifier) == sizeof(typename ProtocolIdentifier::UnderlyingType),
    "Serialization requires that the ProtocolIdentifier size must match its underlying type size"
);

class ProtocolSizeTag
{
};

using ProtocolSize = dansandu::ballotin::type_prototype::TypePrototype<
    ProtocolSizeTag, uint32_t,
    dansandu::ballotin::type_prototype::TypeFeature::underlyingConversion |
        dansandu::ballotin::type_prototype::TypeFeature::stringConversion |
        dansandu::ballotin::type_prototype::TypeFeature::equality |
        dansandu::ballotin::type_prototype::TypeFeature::inequality |
        dansandu::ballotin::type_prototype::TypeFeature::addition |
        dansandu::ballotin::type_prototype::TypeFeature::safeSizeTypeConversion>;

static_assert(
    sizeof(ProtocolSize) == sizeof(typename ProtocolSize::UnderlyingType),
    "Serialization requires that the ProtocolSize size must match its underlying type size"
);

class ProtocolSequenceNumberTag
{
};

using ProtocolSequenceNumber = dansandu::ballotin::type_prototype::TypePrototype<
    ProtocolSequenceNumberTag, uint64_t,
    dansandu::ballotin::type_prototype::TypeFeature::underlyingConversion |
        dansandu::ballotin::type_prototype::TypeFeature::stringConversion |
        dansandu::ballotin::type_prototype::TypeFeature::equality |
        dansandu::ballotin::type_prototype::TypeFeature::inequality>;

static_assert(
    sizeof(ProtocolSequenceNumber) == sizeof(typename ProtocolSequenceNumber::UnderlyingType),
    "Serialization requires that the ProtocolSequenceNumber size must match its underlying type size"
);

class SocketIdentifierTag
{
};

using SocketIdentifier = dansandu::ballotin::type_prototype::TypePrototype<
    SocketIdentifierTag, unsigned long,
    dansandu::ballotin::type_prototype::TypeFeature::underlyingConversion |
        dansandu::ballotin::type_prototype::TypeFeature::stringConversion |
        dansandu::ballotin::type_prototype::TypeFeature::equality |
        dansandu::ballotin::type_prototype::TypeFeature::inequality>;

static constexpr SocketIdentifier invalidSocketIdentifier = SocketIdentifier{};

enum class SocketEvent
{
    serverOpen,
    serverClosed,
    serverAborted,
    clientOpen,
    clientBytesReceived,
    clientBytesSent,
    clientClosed,
    clientAborted,
};

DANSANDU_FARSEER_EXPORT const char* toString(const SocketEvent event);

// If the function returns false or throws an exception, bitsOffset is unspecified. Callers must pass a copy and update
// the original only on success. The protocol parameter is left unchanged if the function fails.
using MessageWithHeaderDeserializer =
    bool (*)(const std::vector<uint8_t>& bytes, size_t& bitsOffset, std::any& protocol);

// If the function returns false or throws an exception, bitsOffset and sequenceNumber are unspecified. Callers must
// pass a copy and update the original only on success. The protocol parameter is left unchanged if the function fails.
using SequencedProtocolWithHeaderDeserializer = bool (*)(
    const std::vector<uint8_t>& bytes, size_t& bitsOffset, ProtocolSequenceNumber& sequenceNumber, std::any& protocol
);

// If the function throws an exception, bytes may contain additional unspecified bytes. Callers must either erase the
// appended bytes or discard the buffer.
using ResponseWithHeaderSerializer =
    void (*)(const std::any& response, const ProtocolSequenceNumber sequenceNumber, std::vector<uint8_t>& bytes);

// Constructs a std::any from an object of type Expected<Response> with a given error code and error message.
using FailedResponseProducer = std::any (*)(const uint32_t errorCode, const std::string& errorMessage) noexcept;

class DANSANDU_FARSEER_EXPORT OneShotResponseConsumer
{
public:
    OneShotResponseConsumer(
        const ProtocolIdentifier responseIdentifier, const FailedResponseProducer failedResponseProducer,
        const std::optional<std::chrono::steady_clock::time_point> deadline,
        UniqueFunction<void(std::any&&)>&& responseConsumer
    );

    OneShotResponseConsumer(const OneShotResponseConsumer&) = delete;

    OneShotResponseConsumer(OneShotResponseConsumer&&) noexcept;

    OneShotResponseConsumer& operator=(const OneShotResponseConsumer&) = delete;

    OneShotResponseConsumer& operator=(OneShotResponseConsumer&&) noexcept;

    ~OneShotResponseConsumer() noexcept;

    std::optional<std::chrono::steady_clock::time_point> getDeadline() const noexcept;

    bool hasTimedOut() const noexcept;

    // If the response consumer was previously invoked then the response consumer is not invoked and the function
    // returns false. If the deadline has passed then the response consumer is invoked with a failed timeout response
    // and the function returns true. Otherwise, the response consumer is invoked with the passed response parameter and
    // the function returns true.
    bool invoke(std::any&& response) noexcept;

private:
    void invokeFailedResponse() noexcept;

    ProtocolIdentifier responseIdentifier_;
    FailedResponseProducer failedResponseProducer_;
    std::optional<std::chrono::steady_clock::time_point> deadline_;
    UniqueFunction<void(std::any&&)> responseConsumer_;
};

// Returns the time point that lies the given timeout away from now. A negative timeout is treated as zero and a timeout
// which would overflow the time point is clamped to the latest representable deadline.
DANSANDU_FARSEER_EXPORT std::chrono::steady_clock::time_point
getDeadlineFromTimeout(const std::chrono::milliseconds timeout) noexcept;

void wrapInTryCatchAndInvokeProtocolConsumer(
    const ProtocolIdentifier protocolIdentifier, const UniqueFunction<void(std::any&&)>& protocolConsumer,
    std::any&& protocol
);

}
