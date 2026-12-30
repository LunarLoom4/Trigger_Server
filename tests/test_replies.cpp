#include <random>

#include <gtest/gtest.h>

#include "replies.h"


const int MEERA = 7;

// Every kind of Reply, with every possible reason.
const std::vector<Reply> EXAMPLE_REPLIES = {
    Instruction_Accepted{MEERA, 258},
    Instruction_Triggered{MEERA, 258},
    Instruction_Rejected{MEERA, RejectionReason::NoConditions},
    Instruction_Rejected{MEERA, RejectionReason::UnknownStock},
    Instruction_Rejected{MEERA, RejectionReason::InvalidPriceLevel},
    Instruction_Rejected{MEERA, RejectionReason::ConflictingConditions},
    Cancellation_Successful{MEERA, 258},
    Cancellation_Refused{MEERA, 258, CancelRefusalReason::NonExistingInstruction},
    Cancellation_Refused{MEERA, 258, CancelRefusalReason::AlreadyTriggered},
    Cancellation_Refused{MEERA, 258, CancelRefusalReason::AlreadyCancelled}
};


TEST(Replies, HaveTheAgreedBytes)
{
    // Instruction 258 = 2 + 1 * 256, so its bytes are 2, 1, 0, 0.
    EXPECT_EQ(encode_reply(Instruction_Accepted{MEERA, 258}), (Bytes{1,  7, 0, 0, 0,  2, 1, 0, 0}));
    EXPECT_EQ(encode_reply(Instruction_Triggered{MEERA, 258}), (Bytes{2,  7, 0, 0, 0,  2, 1, 0, 0}));
    EXPECT_EQ(encode_reply(Cancellation_Successful{MEERA, 258}), (Bytes{4,  7, 0, 0, 0,  2, 1, 0, 0}));
}

TEST(Replies, HaveTheAgreedReasons)
{
    EXPECT_EQ(encode_reply(Instruction_Rejected{MEERA, RejectionReason::NoConditions}), (Bytes{3,  7, 0, 0, 0,  0}));
    EXPECT_EQ(encode_reply(Instruction_Rejected{MEERA, RejectionReason::UnknownStock}), (Bytes{3,  7, 0, 0, 0,  1}));
    EXPECT_EQ(encode_reply(Instruction_Rejected{MEERA, RejectionReason::InvalidPriceLevel}), (Bytes{3,  7, 0, 0, 0,  2}));
    EXPECT_EQ(encode_reply(Instruction_Rejected{MEERA, RejectionReason::ConflictingConditions}), (Bytes{3,  7, 0, 0, 0,  3}));

    EXPECT_EQ(encode_reply(Cancellation_Refused{MEERA, 258, CancelRefusalReason::NonExistingInstruction}), (Bytes{5,  7, 0, 0, 0,  2, 1, 0, 0,  0}));
    EXPECT_EQ(encode_reply(Cancellation_Refused{MEERA, 258, CancelRefusalReason::AlreadyTriggered}), (Bytes{5,  7, 0, 0, 0,  2, 1, 0, 0,  1}));
    EXPECT_EQ(encode_reply(Cancellation_Refused{MEERA, 258, CancelRefusalReason::AlreadyCancelled}), (Bytes{5,  7, 0, 0, 0,  2, 1, 0, 0,  2}));
}

TEST(Replies, AreTheSameAfterEncodingAndDecoding)
{
    for (const Reply& reply : EXAMPLE_REPLIES) {
        EXPECT_EQ(decode_reply(encode_reply(reply)), reply);
    }
}

// The first Instruction in the Engine has the ID 0, so 0 is a correct number. The messages don't judge the IDs.
TEST(Replies, CanCarryZeroAndNegativeNumbers)
{
    for (int id : {0, -1}) {
        const std::vector<Reply> replies = {
            Instruction_Accepted{id, id},
            Instruction_Triggered{id, id},
            Instruction_Rejected{id, RejectionReason::NoConditions},
            Cancellation_Successful{id, id},
            Cancellation_Refused{id, id, CancelRefusalReason::NonExistingInstruction}
        };

        for (const Reply& reply : replies) {
            EXPECT_EQ(decode_reply(encode_reply(reply)), reply);
        }
    }
}

TEST(Replies, AreRefusedWhenBytesAreMissing)
{
    for (const Reply& reply : EXAMPLE_REPLIES) {
        const Bytes bytes = encode_reply(reply);

        // Keep only the first 0, 1, 2, ... bytes, but never all of them.
        for (size_t num_bytes = 0; num_bytes < bytes.size(); ++num_bytes) {
            EXPECT_EQ(decode_reply(std::span(bytes).first(num_bytes)), std::nullopt);
        }
    }
}

TEST(Replies, AreRefusedWhenThereIsAnExtraByte)
{
    for (const Reply& reply : EXAMPLE_REPLIES) {
        Bytes bytes = encode_reply(reply);
        bytes.push_back(0);

        EXPECT_EQ(decode_reply(bytes), std::nullopt);
    }
}

TEST(Replies, AreRefusedWhenTheTypeIsUnknown)
{
    EXPECT_EQ(decode_reply(Bytes{0,  7, 0, 0, 0,  2, 1, 0, 0}), std::nullopt);
    EXPECT_EQ(decode_reply(Bytes{6,  7, 0, 0, 0,  2, 1, 0, 0}), std::nullopt);
    EXPECT_EQ(decode_reply(Bytes{255,  7, 0, 0, 0,  2, 1, 0, 0}), std::nullopt);
}

TEST(Replies, AreRefusedWhenTheReasonIsUnknown)
{
    // The last RejectionReason is 3, and the last CancelRefusalReason is 2.
    EXPECT_EQ(decode_reply(Bytes{3,  7, 0, 0, 0,  4}), std::nullopt);
    EXPECT_EQ(decode_reply(Bytes{3,  7, 0, 0, 0,  255}), std::nullopt);
    EXPECT_EQ(decode_reply(Bytes{5,  7, 0, 0, 0,  2, 1, 0, 0,  3}), std::nullopt);
    EXPECT_EQ(decode_reply(Bytes{5,  7, 0, 0, 0,  2, 1, 0, 0,  255}), std::nullopt);
}

// The program of a User must never crash, whatever bytes arrive.
TEST(Replies, SurviveRandomBytes)
{
    std::mt19937 generator(42);
    std::uniform_int_distribution<int> random_length(0, 12);
    std::uniform_int_distribution<int> random_type(0, 6);
    std::uniform_int_distribution<int> random_byte(0, 255);

    int num_decoded = 0;
    for (int round = 0; round < 200'000; ++round) {
        Bytes bytes(random_length(generator));
        for (std::uint8_t& byte : bytes) {
            byte = random_byte(generator);
        }

        // A small first byte makes correct Replies more likely.
        if (!bytes.empty()) {
            bytes[0] = random_type(generator);
        }

        std::optional<Reply> reply = decode_reply(bytes);
        if (reply.has_value()) {
            ++num_decoded;
            ASSERT_EQ(encode_reply(*reply), bytes);
        }
    }

    // Make sure that the test really saw many correct Replies.
    EXPECT_GT(num_decoded, 1000);
}
