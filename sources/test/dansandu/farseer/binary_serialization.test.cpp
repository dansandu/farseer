#include "dansandu/farseer/binary_serialization.hpp"
#include "dansandu/farseer/sample_protocol.g.hpp"
#include "dansandu/radiance/radiance.hpp"

using dansandu::farseer::Expected;
using dansandu::farseer::binary_serialization::BinarySerializer;
using dansandu::farseer::sample_protocol::DynamicMessage;
using dansandu::farseer::sample_protocol::EmptyMessage;
using dansandu::farseer::sample_protocol::MyRequest;
using dansandu::farseer::sample_protocol::StaticMessage;

TEST_CLASS(BinarySerializationTest)
{
public:
    TEST_METHOD(int32_t)
    {
        const auto expectedBytes = std::vector<uint8_t>({0b11111111, 0b11111111, 0b11111111, 0b11110001});

        const int32_t expected = -15;

        const auto actual = BinarySerializer<int32_t>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 32uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<int32_t>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(int64_t)
    {
        const auto expectedBytes = std::vector<uint8_t>(
            {0b10111111, 0b11111111, 0b11111111, 0b11111111, 0b11011111, 0b11111011, 0b11111101, 0b11111110}
        );

        const int64_t expected = -4611686018964521474ll;

        const auto actual = BinarySerializer<int64_t>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 64uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<int64_t>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(uint32_t)
    {
        const auto expectedBytes = std::vector<uint8_t>({0b11111111, 0b11111111, 0b11111111, 0b11110001});

        const uint32_t expected = 4294967281u;

        const auto actual = BinarySerializer<uint32_t>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 32uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<uint32_t>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(uint64_t)
    {
        const auto expectedBytes = std::vector<uint8_t>(
            {0b10111111, 0b11111111, 0b11111111, 0b11111111, 0b11011111, 0b11111011, 0b11111101, 0b11111110}
        );

        const uint64_t expected = 13835058054745030142ull;

        const auto actual = BinarySerializer<uint64_t>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 64uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<uint64_t>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(string)
    {
        const auto expectedBytes = std::vector<uint8_t>(
            {0b00000000, 0b00000000, 0b00000000, 0b00000100, 0b01100001, 0b01010111, 0b01111010, 0b01110101}
        );

        const auto expected = std::string{"aWzu"};

        const auto actual = BinarySerializer<std::string>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 64uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<std::string>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(bool)
    {
        const auto expectedBytes = std::vector<uint8_t>({0b10000000});

        const auto expected = true;

        const auto actual = BinarySerializer<bool>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 1uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<bool>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(vector_of_int32_t)
    {
        const auto expectedBytes = std::vector<uint8_t>(
            {0b00000000, 0b00000000, 0b00000000, 0b00000010, 0b11111111, 0b10100110, 0b01001011, 0b01011100, 0b00000000,
             0b00000000, 0b10011000, 0b00110111}
        );

        const auto expected = std::vector<int32_t>({-5878948, 38967});

        const auto actual = BinarySerializer<std::vector<int32_t>>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 96uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<std::vector<int32_t>>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(vector_of_vector_of_int32_t)
    {
        const auto expectedBytes =
            std::vector<uint8_t>({0b00000000, 0b00000000, 0b00000000, 0b00000010, 0b00000000, 0b00000000, 0b00000000,
                                  0b00000011, 0b00101111, 0b00010011, 0b11111100, 0b01101110, 0b11111111, 0b11111111,
                                  0b11111111, 0b11111110, 0b11111111, 0b11111111, 0b11110100, 0b10100101, 0b00000000,
                                  0b00000000, 0b00000000, 0b00000001, 0b11111111, 0b11110000, 0b11000000, 0b11110010});

        const auto expected = std::vector<std::vector<int32_t>>({
            {789838958, -2, -2907},
            {-999182},
        });

        const auto actual =
            BinarySerializer<std::vector<std::vector<int32_t>>>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actual == expected);

        REQUIRE(bitsOffset_ == 224uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<std::vector<std::vector<int32_t>>>::serialize(expected, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(map_of_string_and_uint32)
    {
        const auto expectedBytes =
            std::vector<uint8_t>({0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x05, 0x66, 0x69, 0x72,
                                  0x73, 0x74, 0x12, 0x34, 0x56, 0x78, 0x00, 0x00, 0x00, 0x06, 0x73,
                                  0x65, 0x63, 0x6F, 0x6E, 0x64, 0x00, 0x9A, 0xBC, 0xDF});

        const auto expectedMap = std::map<std::string, uint32_t>({{"first", 0x12345678}, {"second", 0x009ABCDF}});

        const auto actualMap =
            BinarySerializer<std::map<std::string, uint32_t>>::deserialize(expectedBytes, bitsOffset_);

        REQUIRE(actualMap == expectedMap);

        REQUIRE(bitsOffset_ == 248uz);

        auto actualBytes = std::vector<uint8_t>{};

        BinarySerializer<std::map<std::string, uint32_t>>::serialize(expectedMap, actualBytes, bitsCount_);

        REQUIRE(actualBytes == expectedBytes);

        REQUIRE(bitsCount_ == bitsOffset_);
    }

    TEST_METHOD(static_message)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto message = StaticMessage{
            .integer = 191,
            .boolean = false,
        };

        REQUIRE(StaticMessage::Metadata::hasStaticSize);

        REQUIRE(StaticMessage::Metadata::staticNumberOfBits.getUnderlying() == 33u);

        BinarySerializer<StaticMessage>::serialize(message, bytes, bitsCount_);

        REQUIRE(StaticMessage::Metadata::staticNumberOfBits.getUnderlying() == bitsCount_);

        const auto copy = BinarySerializer<StaticMessage>::deserialize(bytes, bitsOffset_);

        REQUIRE(message.integer == copy.integer);

        REQUIRE(message.boolean == copy.boolean);

        REQUIRE(StaticMessage::Metadata::staticNumberOfBits.getUnderlying() == bitsOffset_);
    }

    TEST_METHOD(empty_message)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto message = EmptyMessage{};

        REQUIRE(EmptyMessage::Metadata::hasStaticSize);

        REQUIRE(EmptyMessage::Metadata::staticNumberOfBits.getUnderlying() == 0u);

        BinarySerializer<EmptyMessage>::serialize(message, bytes, bitsCount_);

        BinarySerializer<EmptyMessage>::deserialize(bytes, bitsOffset_);

        REQUIRE(EmptyMessage::Metadata::staticNumberOfBits.getUnderlying() == bitsOffset_);
    }

    TEST_METHOD(dynamic_message)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto message = DynamicMessage{
            .messages =
                {
                    StaticMessage{
                        .integer = -982856,
                        .boolean = true,
                    },
                    StaticMessage{
                        .integer = 59920249,
                        .boolean = false,
                    },
                },
            .name = "my string",
        };

        REQUIRE(!DynamicMessage::Metadata::hasStaticSize);

        BinarySerializer<DynamicMessage>::serialize(message, bytes, bitsCount_);

        const auto copy = BinarySerializer<DynamicMessage>::deserialize(bytes, bitsOffset_);

        REQUIRE(message.messages.size() == copy.messages.size());

        REQUIRE(message.messages.at(0).integer == copy.messages.at(0).integer);

        REQUIRE(message.messages.at(0).boolean == copy.messages.at(0).boolean);

        REQUIRE(message.messages.at(1).integer == copy.messages.at(1).integer);

        REQUIRE(message.messages.at(1).boolean == copy.messages.at(1).boolean);

        REQUIRE(message.name == copy.name);
    }

    TEST_METHOD(request)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto request = MyRequest{
            .user = "billy",
            .password = "12345",
        };

        REQUIRE(!MyRequest::Metadata::hasStaticSize);

        BinarySerializer<MyRequest>::serialize(request, bytes, bitsCount_);

        const auto copy = BinarySerializer<MyRequest>::deserialize(bytes, bitsOffset_);

        REQUIRE(request.user == copy.user);

        REQUIRE(request.password == copy.password);
    }

    TEST_METHOD(response_success)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto response = Expected<MyRequest::Response>::fromSuccess(
            MyRequest::Response{
                .contacts = {"sam", "jim", "jason"},
                .authenticationToken = 0x42B101C7u,
            }
        );

        BinarySerializer<Expected<MyRequest::Response>>::serialize(response, bytes, bitsCount_);

        const auto copy = BinarySerializer<Expected<MyRequest::Response>>::deserialize(bytes, bitsOffset_);

        REQUIRE(response.success() == copy.success());

        REQUIRE(response.getValue().contacts == copy.getValue().contacts);

        REQUIRE(response.getValue().authenticationToken == copy.getValue().authenticationToken);

        REQUIRE_THROW(std::bad_variant_access, copy.getErrorCode());

        REQUIRE_THROW(std::bad_variant_access, copy.getErrorMessage());
    }

    TEST_METHOD(response_failure)
    {
        auto bytes = std::vector<uint8_t>{};

        const auto response = Expected<MyRequest::Response>::fromFailure(779, "some error message");

        BinarySerializer<Expected<MyRequest::Response>>::serialize(response, bytes, bitsCount_);

        const auto copy = BinarySerializer<Expected<MyRequest::Response>>::deserialize(bytes, bitsOffset_);

        REQUIRE(response.success() == copy.success());

        REQUIRE_THROW(std::bad_variant_access, copy.getValue());

        REQUIRE(response.getErrorCode() == copy.getErrorCode());

        REQUIRE(response.getErrorMessage() == copy.getErrorMessage());
    }

private:
    size_t bitsOffset_ = 0;
    size_t bitsCount_ = 0;
};
