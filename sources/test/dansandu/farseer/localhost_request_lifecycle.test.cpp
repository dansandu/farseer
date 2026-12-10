#include "dansandu/ballotin/scope.hpp"
#include "dansandu/farseer/expected.hpp"
#include "dansandu/farseer/sample_protocol.g.hpp"
#include "dansandu/farseer/socket_provider.hpp"
#include "dansandu/journey/common.hpp"
#include "dansandu/journey/exception.hpp"
#include "dansandu/journey/logging.hpp"
#include "dansandu/radiance/radiance.hpp"

#include <chrono>
#include <future>
#include <optional>
#include <stdexcept>
#include <string>

using dansandu::farseer::Expected;
using dansandu::farseer::SocketEvent;
using dansandu::farseer::SocketIdentifier;
using dansandu::farseer::expected::responseAbortedErrorCode;
using dansandu::farseer::expected::responseTimeoutErrorCode;
using dansandu::farseer::sample_protocol::StressRequest;
using dansandu::farseer::socket_provider::SocketProvider;
using dansandu::journey::Level;

namespace
{

using StressResponse = StressRequest::Response;

constexpr auto localhost = "127.0.0.1";
constexpr auto waitTimeout = std::chrono::seconds{10};

template<typename T>
void waitOrThrow(const std::future<T>& future)
{
    if (future.wait_for(waitTimeout) != std::future_status::ready)
    {
        THROW(std::runtime_error, "Timed out while waiting for the connection to be established");
    }
}

struct Connection
{
    SocketIdentifier listenerIdentifier;
    SocketIdentifier clientIdentifier;
    SocketIdentifier acceptedIdentifier;
};

Connection connect(const SocketProvider& socketProvider, const int port)
{
    auto serverOpenPromise = std::promise<void>{};
    auto serverOpenFuture = serverOpenPromise.get_future();

    auto acceptedPromise = std::promise<SocketIdentifier>{};
    auto acceptedFuture = acceptedPromise.get_future();

    const auto listenerIdentifier = socketProvider.listen(
        localhost, port,
        [serverOpenPromise = std::move(serverOpenPromise),
         acceptedPromise =
             std::move(acceptedPromise)](const SocketEvent event, const SocketIdentifier identifier) mutable
        {
            if (event == SocketEvent::serverOpen)
            {
                serverOpenPromise.set_value();
            }
            else if (event == SocketEvent::clientOpen)
            {
                acceptedPromise.set_value(identifier);
            }
        }
    );

    waitOrThrow(serverOpenFuture);

    auto clientOpenPromise = std::promise<void>{};
    auto clientOpenFuture = clientOpenPromise.get_future();

    const auto clientIdentifier = socketProvider.connect(
        localhost, port,
        [clientOpenPromise = std::move(clientOpenPromise)](const SocketEvent event, const SocketIdentifier) mutable
        {
            if (event == SocketEvent::clientOpen)
            {
                clientOpenPromise.set_value();
            }
        }
    );

    waitOrThrow(clientOpenFuture);

    waitOrThrow(acceptedFuture);

    return Connection{
        .listenerIdentifier = listenerIdentifier,
        .clientIdentifier = clientIdentifier,
        .acceptedIdentifier = acceptedFuture.get(),
    };
}

std::future<Expected<StressResponse>> sendRequest(
    const SocketProvider& socketProvider, const SocketIdentifier socketIdentifier,
    const std::optional<std::chrono::milliseconds> timeout
)
{
    auto responsePromise = std::promise<Expected<StressResponse>>{};
    auto responseFuture = responsePromise.get_future();

    socketProvider.sendRequest(
        socketIdentifier, StressRequest{.sent = "ping"}, timeout,
        [responsePromise = std::move(responsePromise)](Expected<StressResponse>&& response) mutable
        { responsePromise.set_value(std::move(response)); }
    );

    return responseFuture;
}

}

// Requests without a registered callback are skipped with a warning, which must not fail the test.
TEST_CLASS(LocalhostRequestLifecycleTest, .numberOfRuns = 5, .loggingLevelFailure = Level::error)
{
public:
    LocalhostRequestLifecycleTest() : socketProvider_{initializeWsa}
    {
    }

    TEST_METHOD(request_without_a_response_times_out)
    {
        const auto connection = connect(socketProvider_, 34781);

        SCOPE_EXIT(
            [&]()
            {
                socketProvider_.close(connection.clientIdentifier);
                socketProvider_.close(connection.listenerIdentifier);
            }
        );

        // The server has no request callback registered, so the request is skipped and no response is ever sent.
        auto response = sendRequest(socketProvider_, connection.clientIdentifier, std::chrono::milliseconds{50});

        REQUIRE(response.wait_for(waitTimeout) == std::future_status::ready);

        const auto result = response.get();

        REQUIRE(result.failure());

        REQUIRE(result.getErrorCode() == responseTimeoutErrorCode);
    }

    TEST_METHOD(pending_request_is_aborted_when_its_socket_is_closed)
    {
        const auto connection = connect(socketProvider_, 34782);

        SCOPE_EXIT([&]() { socketProvider_.close(connection.listenerIdentifier); });

        auto response = sendRequest(socketProvider_, connection.clientIdentifier, std::nullopt);

        socketProvider_.close(connection.clientIdentifier);

        REQUIRE(response.wait_for(waitTimeout) == std::future_status::ready);

        const auto result = response.get();

        REQUIRE(result.failure());

        REQUIRE(result.getErrorCode() == responseAbortedErrorCode);
    }

    TEST_METHOD(server_receives_the_response_to_a_request_sent_over_an_accepted_socket)
    {
        const auto connection = connect(socketProvider_, 34783);

        SCOPE_EXIT(
            [&]()
            {
                socketProvider_.close(connection.clientIdentifier);
                socketProvider_.close(connection.listenerIdentifier);
            }
        );

        socketProvider_.registerRequestCallback<StressRequest>(
            connection.clientIdentifier,
            [](StressRequest&& request) { return StressResponse{.received = request.sent + " pong"}; }
        );

        auto response = sendRequest(socketProvider_, connection.acceptedIdentifier, std::chrono::seconds{5});

        REQUIRE(response.wait_for(waitTimeout) == std::future_status::ready);

        const auto result = response.get();

        REQUIRE(result.success());

        REQUIRE(result.getValue().received == std::string{"ping pong"});
    }

private:
    static constexpr auto initializeWsa = true;

    SocketProvider socketProvider_;
};
