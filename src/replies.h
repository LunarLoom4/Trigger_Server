#pragma once

#include "bytes.h"
#include "types.h"


// The first byte of every Reply. It tells the reader which Reply follows.
enum class ReplyType : std::uint8_t {
    InstructionAccepted = 1,
    InstructionTriggered = 2,
    InstructionRejected = 3,
    CancellationSuccessful = 4,
    CancellationRefused = 5
};

// Turns a Reply into bytes.
Bytes encode_reply(const Reply& reply);

// Turns bytes back into a Reply. Returns no value if the bytes are not exactly one correct Reply.
std::optional<Reply> decode_reply(std::span<const std::uint8_t> bytes);
