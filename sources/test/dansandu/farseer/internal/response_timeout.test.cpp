#include "dansandu/farseer/common.hpp"
#include "dansandu/farseer/expected.hpp"
#include "dansandu/farseer/internal/protocol_reader.hpp"
#include "dansandu/farseer/internal/response_consumer_container.hpp"
#include "dansandu/farseer/sample_protocol.g.hpp"
#include "dansandu/journey/common.hpp"
#include "dansandu/radiance/radiance.hpp"

#include <any>
#include <chrono>
#include <optional>
#include <utility>
#include <vector>

using dansandu::farseer::Expected;
using dansandu::farseer::getDeadlineFromTimeout;
using dansandu::farseer::OneShotResponseConsumer;
using dansandu::farseer::ProtocolSequenceNumber;
using dansandu::farseer::expected::responseAbortedErrorCode;
using dansandu::farseer::expected::responseTimeoutErrorCode;
using dansandu::farseer::internal::protocol_reader::ProtocolReader;
using dansandu::farseer::internal::response_consumer_container::ResponseConsumerContainer;
using dansandu::farseer::sample_protocol::MyRequest;
using dansandu::journey::Level;
using dansandu::radiance::Log;

namespace
{

using Clock = std::chrono::steady_clock;
using Response = Expected<MyRequest::Response>;

OneShotResponseConsumer makeConsumer(std::vector<Response>& responses, const std::optional<Clock::time_point> deadline)
{
    return OneShotResponseConsumer{
        MyRequest::Response::Metadata::getProtocolIdentifier(), MyRequest::Response::Metadata::getFailedResponse,
        deadline, [&responses](std::any&& response) { responses.push_back(std::any_cast<Response>(response)); }
    };
}

std::vector<uint8_t> makeResponseBytes(const ProtocolSequenceNumber sequenceNumber)
{
    return MyRequest::Response::Metadata::serializeWithHeader(
        Response::fromSuccess(MyRequest::Response{.contacts = {"Ava"}, .authenticationToken = 42}), sequenceNumber
    );
}

}

TEST_CLASS(ResponseTimeoutTest)
{
public:
    TEST_METHOD(no_pending_responses)
    {
        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());
    }

    TEST_METHOD(responses_without_a_deadline_never_time_out)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, noDeadline_));

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());

        REQUIRE(responses_.empty());
    }

    TEST_METHOD(single_expired_response_is_erased_and_receives_a_timeout_failure)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, past_));

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).failure());

        REQUIRE(responses_.at(0).getErrorCode() == responseTimeoutErrorCode);

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());

        REQUIRE(responses_.size() == 1uz);
    }

    TEST_METHOD(late_response_is_skipped_after_the_consumer_timed_out)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, past_));

        responseConsumerContainer_.eraseTimedOutResponses();

        inboundBytes_ = makeResponseBytes(firstSequenceNumber_);

        const auto skippedResponseLogs = std::vector<Log>{
            Log{Level::debug, "Successfully read the response protocol 1498178261"},
            Log{Level::warning, "The response protocol with identifier 1498178261 and sequence number 1 will be "
                                "skipped because no consumer was found possibly due to a timeout"},
        };

        REQUIRE_LOGGING(
            skippedResponseLogs,
            protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_)
        );

        REQUIRE(inboundBytes_.empty());

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).getErrorCode() == responseTimeoutErrorCode);
    }

    TEST_METHOD(only_expired_responses_are_erased_and_the_earliest_remaining_deadline_is_returned)
    {
        const auto later = future_ + std::chrono::hours{1};

        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, past_));

        responseConsumerContainer_.insert(secondSequenceNumber_, makeConsumer(otherResponses_, future_));

        responseConsumerContainer_.insert(ProtocolSequenceNumber{3}, makeConsumer(otherResponses_, later));

        const auto earliestDeadline = responseConsumerContainer_.eraseTimedOutResponses();

        REQUIRE(earliestDeadline.has_value());

        REQUIRE(earliestDeadline.value() == future_);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(otherResponses_.empty());
    }

    TEST_METHOD(response_arriving_past_its_deadline_but_before_erasure_receives_a_timeout_failure)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, past_));

        inboundBytes_ = makeResponseBytes(firstSequenceNumber_);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).failure());

        REQUIRE(responses_.at(0).getErrorCode() == responseTimeoutErrorCode);

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());

        REQUIRE(responses_.size() == 1uz);
    }

    TEST_METHOD(response_arriving_before_its_deadline_succeeds_and_clears_the_deadline)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, future_));

        REQUIRE(responseConsumerContainer_.eraseTimedOutResponses().value() == future_);

        inboundBytes_ = makeResponseBytes(firstSequenceNumber_);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).success());

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());
    }

    TEST_METHOD(response_only_clears_its_own_deadline_when_several_responses_share_it)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, future_));

        responseConsumerContainer_.insert(secondSequenceNumber_, makeConsumer(otherResponses_, future_));

        inboundBytes_ = makeResponseBytes(firstSequenceNumber_);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(otherResponses_.empty());

        REQUIRE(responseConsumerContainer_.eraseTimedOutResponses().value() == future_);

        inboundBytes_ = makeResponseBytes(secondSequenceNumber_);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, responseConsumerContainer_);

        REQUIRE(otherResponses_.size() == 1uz);

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());
    }

    TEST_METHOD(erased_response_is_aborted_and_its_deadline_is_removed)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, future_));

        responseConsumerContainer_.insert(secondSequenceNumber_, makeConsumer(otherResponses_, future_));

        responseConsumerContainer_.erase(firstSequenceNumber_);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).failure());

        REQUIRE(responses_.at(0).getErrorCode() == responseAbortedErrorCode);

        REQUIRE(otherResponses_.empty());

        REQUIRE(responseConsumerContainer_.eraseTimedOutResponses().value() == future_);

        responseConsumerContainer_.erase(secondSequenceNumber_);

        REQUIRE(otherResponses_.size() == 1uz);

        REQUIRE(!responseConsumerContainer_.eraseTimedOutResponses().has_value());
    }

    TEST_METHOD(erasing_an_unknown_sequence_number_has_no_effect)
    {
        responseConsumerContainer_.insert(firstSequenceNumber_, makeConsumer(responses_, future_));

        responseConsumerContainer_.erase(secondSequenceNumber_);

        REQUIRE(responses_.empty());

        REQUIRE(responseConsumerContainer_.eraseTimedOutResponses().value() == future_);
    }

    TEST_METHOD(responses_are_routed_to_the_given_container)
    {
        auto acceptedSocketResponseConsumerContainer = ResponseConsumerContainer{};

        acceptedSocketResponseConsumerContainer.insert(firstSequenceNumber_, makeConsumer(responses_, noDeadline_));

        inboundBytes_ = makeResponseBytes(firstSequenceNumber_);

        protocolReader_.readInboundBytes(inboundBytes_, outboundBytes_, acceptedSocketResponseConsumerContainer);

        REQUIRE(inboundBytes_.empty());

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).success());
    }

    TEST_METHOD(pending_responses_are_aborted_when_the_container_is_destroyed)
    {
        {
            auto localResponseConsumerContainer = ResponseConsumerContainer{};

            localResponseConsumerContainer.insert(firstSequenceNumber_, makeConsumer(responses_, future_));

            REQUIRE(responses_.empty());
        }

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).failure());

        REQUIRE(responses_.at(0).getErrorCode() == responseAbortedErrorCode);
    }

    TEST_METHOD(one_shot_response_consumer_invoke_delivers_the_response_once)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        auto consumer = makeConsumer(responses_, future_);

        REQUIRE(consumer.invoke(std::any{successfulResponse}));

        REQUIRE(!consumer.invoke(std::any{successfulResponse}));

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).success());
    }

    TEST_METHOD(one_shot_response_consumer_invoke_past_the_deadline_delivers_a_timeout_failure)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        auto consumer = makeConsumer(responses_, past_);

        REQUIRE(consumer.hasTimedOut());

        REQUIRE(consumer.invoke(std::any{successfulResponse}));

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).getErrorCode() == responseTimeoutErrorCode);
    }

    TEST_METHOD(one_shot_response_consumer_destruction_delivers_an_aborted_failure)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        {
            const auto consumer = makeConsumer(responses_, noDeadline_);

            REQUIRE(!consumer.hasTimedOut());
        }

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).getErrorCode() == responseAbortedErrorCode);
    }

    TEST_METHOD(one_shot_response_consumer_destruction_past_the_deadline_delivers_a_timeout_failure)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        {
            const auto consumer = makeConsumer(responses_, past_);
        }

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).getErrorCode() == responseTimeoutErrorCode);
    }

    TEST_METHOD(one_shot_response_consumer_move_construction_transfers_the_single_invocation)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        {
            auto source = makeConsumer(responses_, noDeadline_);

            auto destination = OneShotResponseConsumer{std::move(source)};

            REQUIRE(responses_.empty());

            REQUIRE(destination.invoke(std::any{successfulResponse}));
        }

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).success());
    }

    TEST_METHOD(one_shot_response_consumer_move_assignment_aborts_the_replaced_consumer)
    {
        const auto successfulResponse = Response::fromSuccess(MyRequest::Response{});

        {
            auto replaced = makeConsumer(otherResponses_, noDeadline_);

            auto source = makeConsumer(responses_, noDeadline_);

            replaced = std::move(source);

            REQUIRE(otherResponses_.size() == 1uz);

            REQUIRE(otherResponses_.at(0).getErrorCode() == responseAbortedErrorCode);

            REQUIRE(responses_.empty());

            REQUIRE(replaced.invoke(std::any{successfulResponse}));
        }

        REQUIRE(otherResponses_.size() == 1uz);

        REQUIRE(responses_.size() == 1uz);

        REQUIRE(responses_.at(0).success());
    }

    TEST_METHOD(deadline_from_timeout_regular_timeout)
    {
        using std::chrono::milliseconds;

        const auto before = Clock::now();

        const auto deadline = getDeadlineFromTimeout(milliseconds{1000});

        REQUIRE(deadline >= before + milliseconds{1000});

        REQUIRE(deadline <= Clock::now() + milliseconds{1000});
    }

    TEST_METHOD(deadline_from_timeout_maximum_timeout_does_not_overflow)
    {
        using std::chrono::milliseconds;

        const auto now = Clock::now();

        const auto deadline = getDeadlineFromTimeout(milliseconds::max());

        REQUIRE(deadline > now + std::chrono::hours{24});
    }

    TEST_METHOD(deadline_from_timeout_negative_timeouts_expire_immediately)
    {
        using std::chrono::milliseconds;

        const auto negativeDeadline = getDeadlineFromTimeout(milliseconds{-1000});

        const auto minimumDeadline = getDeadlineFromTimeout(milliseconds::min());

        const auto now = Clock::now();

        REQUIRE(negativeDeadline <= now);

        REQUIRE(minimumDeadline <= now);
    }

private:
    const Clock::time_point past_ = Clock::now() - std::chrono::seconds{1};
    const Clock::time_point future_ = Clock::now() + std::chrono::hours{1};
    const std::optional<Clock::time_point> noDeadline_;

    const ProtocolSequenceNumber firstSequenceNumber_{1};
    const ProtocolSequenceNumber secondSequenceNumber_{2};

    // Declared before the containers because pending consumers are invoked when the containers are destroyed.
    std::vector<Response> responses_;
    std::vector<Response> otherResponses_;

    std::vector<uint8_t> inboundBytes_;
    std::vector<uint8_t> outboundBytes_;

    ResponseConsumerContainer responseConsumerContainer_;

    ProtocolReader protocolReader_;
};
