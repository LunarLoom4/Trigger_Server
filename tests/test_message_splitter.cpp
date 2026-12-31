#include <algorithm>
#include <limits>
#include <random>
#include <stdexcept>

#include <gtest/gtest.h>

#include "message_splitter.h"
#include "requests.h"


// Two messages: Cancel Instruction 258, and cancel Instruction 5.
const Bytes CANCEL_258 = {3,  2, 1, 0, 0};
const Bytes CANCEL_5 = {3,  5, 0, 0, 0};


TEST(AddLength, PutsTheLengthInFrontOfTheMessage)
{
    EXPECT_EQ(add_length(CANCEL_258), (Bytes{5, 0, 0, 0,  3,  2, 1, 0, 0}));

    // 300 = 44 + 1 * 256, so the length is 44, 1, 0, 0.
    Bytes long_message(300, 9);
    Bytes with_length = add_length(long_message);
    ASSERT_EQ(with_length.size(), 304);
    EXPECT_EQ(with_length[0], 44);
    EXPECT_EQ(with_length[1], 1);
    EXPECT_EQ(with_length[2], 0);
    EXPECT_EQ(with_length[3], 0);
    EXPECT_EQ(with_length[4], 9);
    EXPECT_EQ(with_length[303], 9);
}

TEST(AddLength, RefusesEmptyAndTooLongMessages)
{
    EXPECT_THROW(add_length(Bytes{}), std::invalid_argument);
    EXPECT_THROW(add_length(Bytes(MAX_MESSAGE_LENGTH + 1)), std::invalid_argument);
    EXPECT_NO_THROW(add_length(Bytes(MAX_MESSAGE_LENGTH)));
}

TEST(MessageSplitter, HandsOutACompleteMessageOnce)
{
    MessageSplitter splitter;
    EXPECT_EQ(splitter.next_message(), std::nullopt);

    splitter.add_bytes(add_length(CANCEL_258));

    EXPECT_EQ(splitter.next_message(), CANCEL_258);
    EXPECT_EQ(splitter.next_message(), std::nullopt);
    EXPECT_FALSE(splitter.has_failed());
}

TEST(MessageSplitter, SeparatesMessagesThatArriveTogether)
{
    MessageSplitter splitter;
    splitter.add_bytes(Bytes{5, 0, 0, 0,  3,  2, 1, 0, 0,  5, 0, 0, 0,  3,  5, 0, 0, 0});

    EXPECT_EQ(splitter.next_message(), CANCEL_258);
    EXPECT_EQ(splitter.next_message(), CANCEL_5);
    EXPECT_EQ(splitter.next_message(), std::nullopt);
}

TEST(MessageSplitter, WaitsForTheRestOfAMessage)
{
    MessageSplitter splitter;

    // The first length is complete, but only 3 of the 5 bytes have arrived.
    splitter.add_bytes(Bytes{5, 0, 0, 0,  3, 2, 1});
    EXPECT_EQ(splitter.next_message(), std::nullopt);

    // The first message is complete, but only half of the next length has arrived.
    splitter.add_bytes(Bytes{0, 0,  5, 0});
    EXPECT_EQ(splitter.next_message(), CANCEL_258);
    EXPECT_EQ(splitter.next_message(), std::nullopt);

    splitter.add_bytes(Bytes{0, 0,  3, 5, 0, 0, 0});
    EXPECT_EQ(splitter.next_message(), CANCEL_5);
    EXPECT_EQ(splitter.next_message(), std::nullopt);
    EXPECT_FALSE(splitter.has_failed());
}

TEST(MessageSplitter, WorksWhenTheBytesArriveOneByOne)
{
    MessageSplitter splitter;
    const Bytes bytes = {5, 0, 0, 0,  3,  2, 1, 0, 0};

    for (size_t i = 0; i < bytes.size() - 1; ++i) {
        splitter.add_bytes(Bytes{bytes[i]});
        EXPECT_EQ(splitter.next_message(), std::nullopt);
        EXPECT_FALSE(splitter.has_failed());
    }

    splitter.add_bytes(Bytes{bytes.back()});
    EXPECT_EQ(splitter.next_message(), CANCEL_258);
}

TEST(MessageSplitter, FailsWhenTheLengthIsImpossible)
{
    const std::vector<int> impossible_lengths = {
        0, -1, MAX_MESSAGE_LENGTH + 1,
        std::numeric_limits<int>::max(), std::numeric_limits<int>::min()
    };

    for (int length : impossible_lengths) {
        ByteWriter writer;
        writer.write_int(length);

        MessageSplitter splitter;
        splitter.add_bytes(writer.get_bytes());
        EXPECT_EQ(splitter.next_message(), std::nullopt);
        EXPECT_TRUE(splitter.has_failed());

        // It stays failed, even if a correct message follows.
        splitter.add_bytes(add_length(CANCEL_258));
        EXPECT_TRUE(splitter.has_failed());
        EXPECT_EQ(splitter.next_message(), std::nullopt);
        EXPECT_TRUE(splitter.has_failed());
    }
}

TEST(MessageSplitter, AcceptsTheLongestRequest)
{
    Request_AddInstruction request;
    request.conditions.resize(MAX_CONDITIONS, Condition{0, 150000, true});
    const Bytes message = encode_request(request);
    ASSERT_EQ(message.size(), MAX_MESSAGE_LENGTH);

    MessageSplitter splitter;
    splitter.add_bytes(add_length(message));

    EXPECT_EQ(splitter.next_message(), message);
    EXPECT_FALSE(splitter.has_failed());
}

// Writes 10,000 random messages one after another, and lets them arrive in random pieces.
TEST(MessageSplitter, SurvivesRandomPieces)
{
    std::mt19937 generator(42);
    std::uniform_int_distribution<int> random_message_length(1, 30);
    std::uniform_int_distribution<int> random_piece_length(1, 50);
    std::uniform_int_distribution<int> random_byte(0, 255);

    std::vector<Bytes> sent_messages;
    Bytes all_bytes;
    for (int i = 0; i < 10'000; ++i) {
        Bytes message(random_message_length(generator));
        for (std::uint8_t& byte : message) {
            byte = random_byte(generator);
        }

        sent_messages.push_back(message);
        for (std::uint8_t byte : add_length(message)) {
            all_bytes.push_back(byte);
        }
    }

    MessageSplitter splitter;
    std::vector<Bytes> received_messages;
    size_t position = 0;
    while (position < all_bytes.size()) {
        size_t bytes_left = all_bytes.size() - position;
        size_t piece_length = std::min<size_t>(random_piece_length(generator), bytes_left);
        splitter.add_bytes(std::span(all_bytes).subspan(position, piece_length));
        position += piece_length;

        std::optional<Bytes> message = splitter.next_message();
        while (message.has_value()) {
            // Stops the test if the same message is handed out again and again.
            ASSERT_LT(received_messages.size(), sent_messages.size());

            received_messages.push_back(*message);
            message = splitter.next_message();
        }
    }

    EXPECT_FALSE(splitter.has_failed());
    EXPECT_EQ(received_messages, sent_messages);
}
