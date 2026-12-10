#include "dansandu/farseer/internal/protocol_reader.hpp"
#include "dansandu/farseer/exception.hpp"
#include "dansandu/farseer/internal/response_consumer_container.hpp"
#include "dansandu/farseer/sample_protocol.g.hpp"
#include "dansandu/journey/common.hpp"
#include "dansandu/radiance/radiance.hpp"

#include <chrono>
#include <optional>

using dansandu::farseer::Expected;
using dansandu::farseer::OneShotResponseConsumer;
using dansandu::farseer::ProtocolIdentifier;
using dansandu::farseer::ProtocolSequenceNumber;
using dansandu::farseer::SocketIdentifier;
using dansandu::farseer::UniqueFunction;
using dansandu::farseer::exception::ProtocolConsumerAlreadyRegisteredError;
using dansandu::farseer::expected::responseAbortedErrorCode;
using dansandu::farseer::internal::protocol_reader::ProtocolReader;
using dansandu::farseer::internal::response_consumer_container::ResponseConsumerContainer;
using dansandu::farseer::sample_protocol::DynamicMessage;
using dansandu::farseer::sample_protocol::EmptyMessage;
using dansandu::farseer::sample_protocol::MyRequest;
using dansandu::farseer::sample_protocol::StaticMessage;
using dansandu::journey::Level;
using dansandu::radiance::Log;

namespace
{

template<typename Request>
void insertResponseConsumer(
    ResponseConsumerContainer& responseConsumerContainer, const ProtocolSequenceNumber sequenceNumber,
    const std::optional<std::chrono::steady_clock::time_point> deadline,
    UniqueFunction<void(std::any&&)>&& responseConsumer
)
{
    responseConsumerContainer.insert(
        sequenceNumber, OneShotResponseConsumer{
                            Request::Response::Metadata::getProtocolIdentifier(),
                            Request::Response::Metadata::getFailedResponse, deadline, std::move(responseConsumer)
                        }
    );
}

}

TEST_CLASS(ProtocolReaderTest)
{
public:
    TEST_METHOD(empty_message)
    {
        EmptyMessage::Metadata::serializeWithHeader(EmptyMessage{}, inboundBytes_);

        auto protocol = std::any{};

        protocolReader_.registerInboundMessageConsumer(
            EmptyMessage::Metadata::getProtocolIdentifier(),
            [&protocol](std::any&& inboundMessage) { protocol = std::move(inboundMessage); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualMessage = std::any_cast<const EmptyMessage&>(protocol);

        static_cast<void>(actualMessage);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(static_message)
    {
        const auto message = StaticMessage{
            .integer = -129,
            .boolean = true,
        };

        StaticMessage::Metadata::serializeWithHeader(message, inboundBytes_);

        auto protocol = std::any{};

        protocolReader_.registerInboundMessageConsumer(
            StaticMessage::Metadata::getProtocolIdentifier(),
            [&protocol](std::any&& inboundMessage) { protocol = std::move(inboundMessage); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualMessage = std::any_cast<const StaticMessage&>(protocol);

        REQUIRE(actualMessage.integer == message.integer);

        REQUIRE(actualMessage.boolean == message.boolean);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(partial_static_message)
    {
        const auto message = StaticMessage{
            .integer = 493042,
            .boolean = false,
        };

        const auto messageBytes = StaticMessage::Metadata::serializeWithHeader(message);

        auto protocol = std::any{};

        protocolReader_.registerInboundMessageConsumer(
            StaticMessage::Metadata::getProtocolIdentifier(),
            [&protocol](std::any&& inboundMessage) { protocol = std::move(inboundMessage); }
        );

        const auto halfBytesCount = messageBytes.size() / 2uz;

        inboundBytes_.insert(inboundBytes_.end(), messageBytes.cbegin(), messageBytes.cbegin() + halfBytesCount);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(!protocol.has_value());

        REQUIRE(inboundBytes_.size() == halfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), messageBytes.cbegin() + halfBytesCount, messageBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualMessage = std::any_cast<const StaticMessage&>(protocol);

        REQUIRE(actualMessage.integer == message.integer);

        REQUIRE(actualMessage.boolean == message.boolean);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(dynamic_message)
    {
        const auto message = DynamicMessage{
            .messages =
                {
                    StaticMessage{
                        .integer = 12345,
                        .boolean = false,
                    },
                    StaticMessage{
                        .integer = 67890,
                        .boolean = true,
                    },
                },
            .name = "dynamic message",
        };

        DynamicMessage::Metadata::serializeWithHeader(message, inboundBytes_);

        auto protocol = std::any{};

        protocolReader_.registerInboundMessageConsumer(
            DynamicMessage::Metadata::getProtocolIdentifier(),
            [&protocol](std::any&& inboundMessage) { protocol = std::move(inboundMessage); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualMessage = std::any_cast<const DynamicMessage&>(protocol);

        REQUIRE(actualMessage.messages.size() == message.messages.size());

        REQUIRE(actualMessage.messages.at(0).integer == message.messages.at(0).integer);

        REQUIRE(actualMessage.messages.at(0).boolean == message.messages.at(0).boolean);

        REQUIRE(actualMessage.messages.at(1).integer == message.messages.at(1).integer);

        REQUIRE(actualMessage.messages.at(1).boolean == message.messages.at(1).boolean);

        REQUIRE(actualMessage.name == message.name);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(partial_dynamic_message)
    {
        const auto message = DynamicMessage{
            .messages =
                {
                    StaticMessage{
                        .integer = 98765,
                        .boolean = false,
                    },
                    StaticMessage{
                        .integer = 43210,
                        .boolean = true,
                    },
                },
            .name = "another dynamic message",
        };

        const auto messageBytes = DynamicMessage::Metadata::serializeWithHeader(message);

        auto protocol = std::any{};

        protocolReader_.registerInboundMessageConsumer(
            DynamicMessage::Metadata::getProtocolIdentifier(),
            [&protocol](std::any&& inboundMessage) { protocol = std::move(inboundMessage); }
        );

        const auto halfBytesCount = messageBytes.size() / 2uz;

        inboundBytes_.insert(inboundBytes_.end(), messageBytes.cbegin(), messageBytes.cbegin() + halfBytesCount);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(!protocol.has_value());

        REQUIRE(inboundBytes_.size() == halfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), messageBytes.cbegin() + halfBytesCount, messageBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualMessage = std::any_cast<const DynamicMessage&>(protocol);

        REQUIRE(actualMessage.messages.size() == message.messages.size());

        REQUIRE(actualMessage.messages.at(0).integer == message.messages.at(0).integer);

        REQUIRE(actualMessage.messages.at(0).boolean == message.messages.at(0).boolean);

        REQUIRE(actualMessage.messages.at(1).integer == message.messages.at(1).integer);

        REQUIRE(actualMessage.messages.at(1).boolean == message.messages.at(1).boolean);

        REQUIRE(actualMessage.name == message.name);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(successful_request)
    {
        const auto request = MyRequest{
            .user = "Sophie",
            .password = "thecatis2feetlong",
        };

        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"Sam", "Jim", "Marie"},
                .authenticationToken = 0xA5F14C71,
            }
        );

        const auto sequenceNumber = ProtocolSequenceNumber{17};

        MyRequest::Metadata::serializeWithHeader(request, sequenceNumber, inboundBytes_);

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        auto protocol = std::any{};

        protocolReader_.registerInboundRequestConsumer(
            MyRequest::Metadata::getProtocolIdentifier(),
            [&protocol, &response](std::any&& inboundRequest)
            {
                protocol = std::move(inboundRequest);
                return std::make_any<Expected<MyRequest::Response>>(response);
            }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualRequest = std::any_cast<const MyRequest&>(protocol);

        REQUIRE(actualRequest.user == request.user);

        REQUIRE(actualRequest.password == request.password);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_ == responseBytes);
    }

    TEST_METHOD(failed_request)
    {
        const auto request = MyRequest{
            .user = "Jason",
            .password = "123456",
        };

        const auto response = Expected<MyRequest::Response>::fromFailure(13, "Invalid password");

        const auto sequenceNumber = ProtocolSequenceNumber{49388};

        MyRequest::Metadata::serializeWithHeader(request, sequenceNumber, inboundBytes_);

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        auto protocol = std::any{};

        protocolReader_.registerInboundRequestConsumer(
            MyRequest::Metadata::getProtocolIdentifier(),
            [&protocol, &response](std::any&& inboundRequest)
            {
                protocol = std::move(inboundRequest);
                return std::make_any<Expected<MyRequest::Response>>(response);
            }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualRequest = std::any_cast<const MyRequest&>(protocol);

        REQUIRE(actualRequest.user == request.user);

        REQUIRE(actualRequest.password == request.password);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_ == responseBytes);
    }

    TEST_METHOD(successful_response)
    {
        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"Sam", "Jim", "Marie"},
                .authenticationToken = 0xA5F14C71,
            }
        );

        const auto sequenceNumber = ProtocolSequenceNumber{1111};

        MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber, inboundBytes_);

        auto protocol = std::any{};

        insertResponseConsumer<MyRequest>(
            responseConsumerContainer_, sequenceNumber, noDeadline_,
            [&protocol](std::any&& inboundResponse) { protocol = std::move(inboundResponse); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualResponse = std::any_cast<const Expected<MyRequest::Response>&>(protocol);

        REQUIRE(actualResponse.success());

        REQUIRE(actualResponse.getValue().contacts == response.getValue().contacts);

        REQUIRE(actualResponse.getValue().authenticationToken == response.getValue().authenticationToken);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(failed_response)
    {
        const auto response = Expected<MyRequest::Response>::fromFailure(13, "Invalid password");

        const auto sequenceNumber = ProtocolSequenceNumber{68958};

        MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber, inboundBytes_);

        auto protocol = std::any{};

        insertResponseConsumer<MyRequest>(
            responseConsumerContainer_, sequenceNumber, noDeadline_,
            [&protocol](std::any&& inboundResponse) { protocol = std::move(inboundResponse); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualResponse = std::any_cast<const Expected<MyRequest::Response>&>(protocol);

        REQUIRE(actualResponse.failure());

        REQUIRE(actualResponse.getErrorCode() == response.getErrorCode());

        REQUIRE(actualResponse.getErrorMessage() == response.getErrorMessage());

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(partial_successful_response)
    {
        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"James", "Susan", "Smith"},
                .authenticationToken = 0xCD8D7D46,
            }
        );

        const auto sequenceNumber = ProtocolSequenceNumber{2323};

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        auto protocol = std::any{};

        insertResponseConsumer<MyRequest>(
            responseConsumerContainer_, sequenceNumber, noDeadline_,
            [&protocol](std::any&& inboundResponse) { protocol = std::move(inboundResponse); }
        );

        const auto halfBytesCount = responseBytes.size() / 2uz;

        inboundBytes_.insert(inboundBytes_.end(), responseBytes.cbegin(), responseBytes.cbegin() + halfBytesCount);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(!protocol.has_value());

        REQUIRE(inboundBytes_.size() == halfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), responseBytes.cbegin() + halfBytesCount, responseBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualResponse = std::any_cast<const Expected<MyRequest::Response>&>(protocol);

        REQUIRE(actualResponse.success());

        REQUIRE(actualResponse.getValue().contacts == response.getValue().contacts);

        REQUIRE(actualResponse.getValue().authenticationToken == response.getValue().authenticationToken);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(partial_failed_response)
    {
        const auto response = Expected<MyRequest::Response>::fromFailure(825828, "some error message");

        const auto sequenceNumber = ProtocolSequenceNumber{2928184};

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        auto protocol = std::any{};

        insertResponseConsumer<MyRequest>(
            responseConsumerContainer_, sequenceNumber, noDeadline_,
            [&protocol](std::any&& inboundResponse) { protocol = std::move(inboundResponse); }
        );

        const auto halfBytesCount = responseBytes.size() / 2uz;

        inboundBytes_.insert(inboundBytes_.end(), responseBytes.cbegin(), responseBytes.cbegin() + halfBytesCount);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(!protocol.has_value());

        REQUIRE(inboundBytes_.size() == halfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), responseBytes.cbegin() + halfBytesCount, responseBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualResponse = std::any_cast<const Expected<MyRequest::Response>&>(protocol);

        REQUIRE(actualResponse.failure());

        REQUIRE(actualResponse.getErrorCode() == response.getErrorCode());

        REQUIRE(actualResponse.getErrorMessage() == response.getErrorMessage());

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(partial_request)
    {
        const auto request = MyRequest{
            .user = "Emma",
            .password = "correcthorsebatterystaple",
        };

        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"Liam"},
                .authenticationToken = 0x1F2E3D4C,
            }
        );

        const auto sequenceNumber = ProtocolSequenceNumber{902};

        const auto requestBytes = MyRequest::Metadata::serializeWithHeader(request, sequenceNumber);

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        auto protocol = std::any{};

        protocolReader_.registerInboundRequestConsumer(
            MyRequest::Metadata::getProtocolIdentifier(),
            [&protocol, &response](std::any&& inboundRequest)
            {
                protocol = std::move(inboundRequest);
                return std::make_any<Expected<MyRequest::Response>>(response);
            }
        );

        const auto halfBytesCount = requestBytes.size() / 2uz;

        inboundBytes_.insert(inboundBytes_.end(), requestBytes.cbegin(), requestBytes.cbegin() + halfBytesCount);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(!protocol.has_value());

        REQUIRE(inboundBytes_.size() == halfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), requestBytes.cbegin() + halfBytesCount, requestBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(protocol.has_value());

        const auto& actualRequest = std::any_cast<const MyRequest&>(protocol);

        REQUIRE(actualRequest.user == request.user);

        REQUIRE(actualRequest.password == request.password);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_ == responseBytes);
    }

    TEST_METHOD(one_shot_response_consumer_is_removed_after_use)
    {
        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"Ava"},
                .authenticationToken = 42,
            }
        );

        const auto sequenceNumber = ProtocolSequenceNumber{3030};

        const auto responseBytes = MyRequest::Response::Metadata::serializeWithHeader(response, sequenceNumber);

        const auto noConsumerLogs = std::vector<Log>{
            Log{Level::debug, "Successfully read the response protocol 1498178261"},
            Log{Level::warning, "The response protocol with identifier 1498178261 and sequence number 3030 will be "
                                "skipped because no consumer was found possibly due to a timeout"},
        };

        inboundBytes_ = responseBytes;

        REQUIRE_LOGGING(
            noConsumerLogs, protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_)
        );

        auto responses = std::vector<Expected<MyRequest::Response>>{};

        const auto consumer = [&responses](std::any&& response)
        { responses.push_back(std::any_cast<Expected<MyRequest::Response>>(response)); };

        insertResponseConsumer<MyRequest>(responseConsumerContainer_, sequenceNumber, noDeadline_, consumer);

        REQUIRE_THROW(
            ProtocolConsumerAlreadyRegisteredError,
            insertResponseConsumer<MyRequest>(responseConsumerContainer_, sequenceNumber, noDeadline_, consumer)
        );

        REQUIRE(responses.size() == 1uz);

        REQUIRE(responses.at(0).failure());

        REQUIRE(responses.at(0).getErrorCode() == responseAbortedErrorCode);

        inboundBytes_ = responseBytes;

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(responses.size() == 2uz);

        REQUIRE(responses.at(1).success());

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());

        inboundBytes_ = responseBytes;

        REQUIRE_LOGGING(
            noConsumerLogs, protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_)
        );
    }

    TEST_METHOD(interleaved_partial_messages_from_sockets_sharing_a_reader)
    {
        auto firstInboundBytes = std::vector<uint8_t>{};

        auto secondInboundBytes = std::vector<uint8_t>{};

        auto firstOutboundBytes = std::vector<uint8_t>{};

        auto secondOutboundBytes = std::vector<uint8_t>{};

        const auto firstMessage = StaticMessage{
            .integer = 1111,
            .boolean = true,
        };

        const auto secondMessage = StaticMessage{
            .integer = -2222,
            .boolean = false,
        };

        const auto firstBytes = StaticMessage::Metadata::serializeWithHeader(firstMessage);

        const auto secondBytes = StaticMessage::Metadata::serializeWithHeader(secondMessage);

        auto messages = std::vector<StaticMessage>{};

        protocolReader_.registerInboundMessageConsumer(
            StaticMessage::Metadata::getProtocolIdentifier(), [&messages](std::any&& inboundMessage)
            { messages.push_back(std::any_cast<const StaticMessage&>(inboundMessage)); }
        );

        const auto firstHalfBytesCount = firstBytes.size() / 2uz;

        const auto secondHalfBytesCount = secondBytes.size() / 2uz;

        firstInboundBytes.insert(
            firstInboundBytes.end(), firstBytes.cbegin(), firstBytes.cbegin() + firstHalfBytesCount
        );

        secondInboundBytes.insert(
            secondInboundBytes.end(), secondBytes.cbegin(), secondBytes.cbegin() + secondHalfBytesCount
        );

        protocolReader_.readInboundBytes(firstInboundBytes, firstOutboundBytes, responseConsumerContainer_);

        protocolReader_.readInboundBytes(secondInboundBytes, secondOutboundBytes, responseConsumerContainer_);

        REQUIRE(firstInboundBytes.size() == firstHalfBytesCount);

        REQUIRE(secondInboundBytes.size() == secondHalfBytesCount);

        firstInboundBytes.insert(firstInboundBytes.end(), firstBytes.cbegin() + firstHalfBytesCount, firstBytes.cend());

        secondInboundBytes.insert(
            secondInboundBytes.end(), secondBytes.cbegin() + secondHalfBytesCount, secondBytes.cend()
        );

        protocolReader_.readInboundBytes(firstInboundBytes, firstOutboundBytes, responseConsumerContainer_);

        protocolReader_.readInboundBytes(secondInboundBytes, secondOutboundBytes, responseConsumerContainer_);

        REQUIRE(messages.size() == 2uz);

        REQUIRE(messages.at(0).integer == firstMessage.integer);

        REQUIRE(messages.at(0).boolean == firstMessage.boolean);

        REQUIRE(messages.at(1).integer == secondMessage.integer);

        REQUIRE(messages.at(1).boolean == secondMessage.boolean);

        REQUIRE(firstInboundBytes.empty());

        REQUIRE(secondInboundBytes.empty());

        REQUIRE(firstOutboundBytes.empty());

        REQUIRE(secondOutboundBytes.empty());
    }

    TEST_METHOD(reads_all_available_protocols_in_inbound_bytes)
    {
        const auto firstMessage = StaticMessage{
            .integer = -3894,
            .boolean = false,
        };

        const auto secondMessage = StaticMessage{
            .integer = 7198,
            .boolean = true,
        };

        const auto thirdMessage = StaticMessage{
            .integer = -99952,
            .boolean = true,
        };

        const auto firstBytes = StaticMessage::Metadata::serializeWithHeader(firstMessage);

        const auto secondBytes = StaticMessage::Metadata::serializeWithHeader(secondMessage);

        const auto thirdBytes = StaticMessage::Metadata::serializeWithHeader(thirdMessage);

        const auto thirdHalfBytesCount = thirdBytes.size() / 2uz;

        inboundBytes_ = firstBytes;

        inboundBytes_.insert(inboundBytes_.end(), secondBytes.cbegin(), secondBytes.cend());

        inboundBytes_.insert(inboundBytes_.end(), thirdBytes.cbegin(), thirdBytes.cbegin() + thirdHalfBytesCount);

        auto messages = std::vector<StaticMessage>{};

        protocolReader_.registerInboundMessageConsumer(
            StaticMessage::Metadata::getProtocolIdentifier(), [&messages](std::any&& inboundMessage)
            { messages.push_back(std::any_cast<const StaticMessage&>(inboundMessage)); }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(messages.size() == 2uz);

        REQUIRE(messages.at(0).integer == firstMessage.integer);

        REQUIRE(messages.at(0).boolean == firstMessage.boolean);

        REQUIRE(messages.at(1).integer == secondMessage.integer);

        REQUIRE(messages.at(1).boolean == secondMessage.boolean);

        REQUIRE(inboundBytes_.size() == thirdHalfBytesCount);

        REQUIRE(outboundBytes_.empty());

        inboundBytes_.insert(inboundBytes_.end(), thirdBytes.cbegin() + thirdHalfBytesCount, thirdBytes.cend());

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(messages.size() == 3uz);

        REQUIRE(messages.at(2).integer == thirdMessage.integer);

        REQUIRE(messages.at(2).boolean == thirdMessage.boolean);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(second_message_is_consumed_even_if_the_first_message_consumer_throws)
    {
        const auto expectedMessages = std::vector<StaticMessage>{
            StaticMessage{
                .integer = 20261002,
                .boolean = false,
            },
            StaticMessage{
                .integer = 2139,
                .boolean = false,
            }
        };

        auto actualMessages = std::vector<StaticMessage>{};

        protocolReader_.registerInboundMessageConsumer(
            StaticMessage::Metadata::getProtocolIdentifier(),
            [&, calls = 0](std::any&& inboundMessage) mutable
            {
                const auto& actualMessage = std::any_cast<const StaticMessage&>(inboundMessage);

                actualMessages.push_back(actualMessage);

                ++calls;

                if (calls == 1)
                {
                    throw std::runtime_error{"oopsie"};
                }
            }
        );

        const auto firstBytes = StaticMessage::Metadata::serializeWithHeader(expectedMessages.at(0));

        const auto secondBytes = StaticMessage::Metadata::serializeWithHeader(expectedMessages.at(1));

        inboundBytes_ = firstBytes;

        inboundBytes_.insert(inboundBytes_.end(), secondBytes.cbegin(), secondBytes.cend());

        const auto expectedLogs = std::vector<Log>{
            Log{Level::debug, "Successfully read the message protocol 3028821238"},
            Log{Level::error, "While invoking the consumer for the protocol with identifier 3028821238 an exception "
                              "was caught with the message: oopsie"},
            Log{Level::debug, "Successfully read the message protocol 3028821238"},
        };

        REQUIRE_LOGGING(
            expectedLogs, protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_)
        );

        REQUIRE(expectedMessages.at(0).integer == actualMessages.at(0).integer);

        REQUIRE(expectedMessages.at(0).boolean == actualMessages.at(0).boolean);

        REQUIRE(expectedMessages.at(1).integer == actualMessages.at(1).integer);

        REQUIRE(expectedMessages.at(1).boolean == actualMessages.at(1).boolean);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_.empty());
    }

    TEST_METHOD(multiple_requests)
    {
        const auto requests = std::vector<MyRequest>{
            MyRequest{
                .user = "Mike",
                .password = "teamminutebook",
            },
            MyRequest{
                .user = "Luke",
                .password = "televisionduplicatesafe",
            },
            MyRequest{
                .user = "Nova",
                .password = "mangorustfinish",
            },
        };

        const auto sequenceNumbers = std::vector<ProtocolSequenceNumber>{
            ProtocolSequenceNumber{102},
            ProtocolSequenceNumber{10852},
            ProtocolSequenceNumber{59939058},
        };

        const auto responses = std::vector<Expected<MyRequest::Response>>{
            Expected<MyRequest::Response>::fromSuccess(
                MyRequest::Response{
                    .contacts = {"Billy", "Diana"},
                    .authenticationToken = 0xC08F11BF0,
                }
            ),
            Expected<MyRequest::Response>::fromFailure(12345, "invalid username"),
            Expected<MyRequest::Response>::fromSuccess(
                MyRequest::Response{
                    .contacts = {"Fiona"},
                    .authenticationToken = 0x91F838A4F,
                }
            ),
        };

        auto expectedOutboundBytes = std::vector<uint8_t>{};

        for (auto index = 0uz; index < requests.size(); ++index)
        {
            MyRequest::Metadata::serializeWithHeader(requests.at(index), sequenceNumbers.at(index), inboundBytes_);

            MyRequest::Response::Metadata::serializeWithHeader(
                responses.at(index), sequenceNumbers.at(index), expectedOutboundBytes
            );
        }

        auto actualRequests = std::vector<MyRequest>{};

        protocolReader_.registerInboundRequestConsumer(
            MyRequest::Metadata::getProtocolIdentifier(),
            [&actualRequests, &responses, index = 0](std::any&& inboundRequest) mutable
            {
                actualRequests.push_back(std::any_cast<const MyRequest&>(inboundRequest));

                return std::make_any<Expected<MyRequest::Response>>(responses.at(index++));
            }
        );

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(actualRequests.size() == 3uz);

        REQUIRE(actualRequests.at(0).user == requests.at(0).user);

        REQUIRE(actualRequests.at(0).password == requests.at(0).password);

        REQUIRE(actualRequests.at(1).user == requests.at(1).user);

        REQUIRE(actualRequests.at(1).password == requests.at(1).password);

        REQUIRE(actualRequests.at(2).user == requests.at(2).user);

        REQUIRE(actualRequests.at(2).password == requests.at(2).password);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(outboundBytes_ == expectedOutboundBytes);
    }

private:
    std::vector<uint8_t> inboundBytes_;
    std::vector<uint8_t> outboundBytes_;
    ResponseConsumerContainer responseConsumerContainer_;
    ProtocolReader protocolReader_;
    const std::optional<std::chrono::steady_clock::time_point> noDeadline_;
};
