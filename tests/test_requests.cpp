#include <random>
#include <stdexcept>

#include <gtest/gtest.h>

#include "requests.h"


const int RELIANCE = 0;
const int NIFTY = 1;

const bool AT_OR_BELOW = true;
const bool AT_OR_ABOVE = false;

// At least one example of every kind of Request.
const std::vector<Request> EXAMPLE_REQUESTS = {
    Request_LogIn{7},
    Request_AddInstruction{{}},
    Request_AddInstruction{{{RELIANCE, 150000, AT_OR_BELOW}}},
    Request_AddInstruction{{{RELIANCE, 150000, AT_OR_BELOW}, {NIFTY, 2420000, AT_OR_ABOVE}}},
    Request_CancelInstruction{12345},
    Request_ChangePrice{NIFTY, 2430050}
};


TEST(Requests, HaveTheAgreedBytes)
{
    EXPECT_EQ(encode_request(Request_LogIn{7}), (Bytes{1,  7, 0, 0, 0}));
    EXPECT_EQ(encode_request(Request_CancelInstruction{258}), (Bytes{3,  2, 1, 0, 0}));
    EXPECT_EQ(encode_request(Request_ChangePrice{NIFTY, 150000}), (Bytes{4,  1, 0, 0, 0,  240, 73, 2, 0}));

    Request two_conditions = Request_AddInstruction{{{RELIANCE, 150000, AT_OR_BELOW}, {NIFTY, 256, AT_OR_ABOVE}}};
    EXPECT_EQ(encode_request(two_conditions), (Bytes{2,  2,  0, 0, 0, 0,  240, 73, 2, 0,  1,  1, 0, 0, 0,  0, 1, 0, 0,  0}));
}

TEST(Requests, AreTheSameAfterEncodingAndDecoding)
{
    for (const Request& request : EXAMPLE_REQUESTS) {
        EXPECT_EQ(decode_request(encode_request(request)), request);
    }
}

// The Engine rejects bad values. The messages only carry them.
TEST(Requests, CanCarryNegativeNumbers)
{
    Request price = Request_ChangePrice{-1, -150000};
    EXPECT_EQ(decode_request(encode_request(price)), price);

    Request instruction = Request_AddInstruction{{{-1, -150000, AT_OR_BELOW}}};
    EXPECT_EQ(decode_request(encode_request(instruction)), instruction);
}

TEST(Requests, AreRefusedWhenBytesAreMissing)
{
    for (const Request& request : EXAMPLE_REQUESTS) {
        const Bytes bytes = encode_request(request);

        // Keep only the first 0, 1, 2, ... bytes, but never all of them.
        for (size_t num_bytes = 0; num_bytes < bytes.size(); ++num_bytes) {
            EXPECT_EQ(decode_request(std::span(bytes).first(num_bytes)), std::nullopt);
        }
    }
}

TEST(Requests, AreRefusedWhenThereIsAnExtraByte)
{
    for (const Request& request : EXAMPLE_REQUESTS) {
        Bytes bytes = encode_request(request);
        bytes.push_back(0);

        EXPECT_EQ(decode_request(bytes), std::nullopt);
    }
}

TEST(Requests, AreRefusedWhenTheTypeIsUnknown)
{
    EXPECT_EQ(decode_request(Bytes{5}), std::nullopt);
    EXPECT_EQ(decode_request(Bytes{0,  0, 0, 0, 7}), std::nullopt);
    EXPECT_EQ(decode_request(Bytes{5,  0, 0, 0, 7}), std::nullopt);
    EXPECT_EQ(decode_request(Bytes{255,  0, 0, 0, 7}), std::nullopt);
}

TEST(Requests, AreRefusedWhenTheDirectionIsNotZeroOrOne)
{
    EXPECT_NE(decode_request(Bytes{2,  1,  0, 0, 0, 0,  0, 0, 1, 0,  1}), std::nullopt);
    EXPECT_EQ(decode_request(Bytes{2,  1,  0, 0, 0, 0,  0, 0, 1, 0,  2}), std::nullopt);
}

TEST(Requests, CanHaveAtMost255Conditions)
{
    Request_AddInstruction request;
    request.conditions.resize(255, Condition{RELIANCE, 150000, AT_OR_BELOW});
    EXPECT_EQ(decode_request(encode_request(request)), Request(request));

    request.conditions.push_back(Condition{RELIANCE, 150000, AT_OR_BELOW});
    EXPECT_THROW(encode_request(request), std::invalid_argument);
}

// A broken or hostile program can send anything. The Server must never crash because of it.
TEST(Requests, SurviveRandomBytes)
{
    std::mt19937 generator(42);
    std::uniform_int_distribution<int> random_length(0, 25);
    std::uniform_int_distribution<int> random_small_byte(0, 5);
    std::uniform_int_distribution<int> random_byte(0, 255);

    int num_decoded = 0;
    for (int round = 0; round < 200'000; ++round) {
        Bytes bytes(random_length(generator));
        for (std::uint8_t& byte : bytes) {
            byte = random_byte(generator);
        }

        // Small numbers at the start make correct Requests more likely.
        for (size_t i = 0; i < 2 && i < bytes.size(); ++i) {
            bytes[i] = random_small_byte(generator);
        }

        std::optional<Request> request = decode_request(bytes);
        if (request.has_value()) {
            ++num_decoded;
            ASSERT_EQ(encode_request(*request), bytes);
        }
    }

    // Make sure that the test really saw many correct Requests.
    EXPECT_GT(num_decoded, 1000);
}
