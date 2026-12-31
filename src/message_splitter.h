#pragma once

#include <optional>

#include "bytes.h"


// The longest message is an Instruction with 255 Conditions: 2 bytes + 255 * 9 bytes.
const int MAX_MESSAGE_LENGTH = 2297;

// Puts the length of a message in front of it, as 4 bytes. The length does not count these 4 bytes.
// Throws std::invalid_argument if the message is empty or longer than MAX_MESSAGE_LENGTH.
Bytes add_length(const Bytes& message);


// Cuts the bytes that arrive on one connection into separate messages.
class MessageSplitter {
private:
    // Bytes that have arrived, but were not handed out as a message yet.
    Bytes waiting_bytes;

    // True if a length was impossible. Because, the meaning of the later bytes is not known with certainity.
    bool failed = false;

public:
    // Stores bytes that have just arrived. They can be a part of a message, or several messages.
    void add_bytes(std::span<const std::uint8_t> new_bytes);

    // Hands out the next message without its length.
    // Returns no value if it has not arrived completely, or if a length was impossible.
    std::optional<Bytes> next_message();

    // Returns true if a length was impossible: Smaller than 1 or bigger than MAX_MESSAGE_LENGTH.
    bool has_failed() const;
};
