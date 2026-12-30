#pragma once

#include "bytes.h"
#include "types.h"


// The first Request on every connection. It tells the Server which User this is.
struct Request_LogIn {
    int user_id;

    bool operator == (const Request_LogIn&) const = default;
};

struct Request_AddInstruction {
    std::vector<Condition> conditions;

    bool operator == (const Request_AddInstruction&) const = default;
};

struct Request_CancelInstruction {
    int instruction_id;

    bool operator == (const Request_CancelInstruction&) const = default;
};

struct Request_ChangePrice {
    int stock_id;
    int new_price;          // In 'Paise'.

    bool operator == (const Request_ChangePrice&) const = default;
};

using Request = std::variant<Request_LogIn, Request_AddInstruction, Request_CancelInstruction, Request_ChangePrice>;


// The first byte of every Request. It tells the reader which Request follows.
enum class RequestType : std::uint8_t {
    LogIn = 1,
    AddInstruction = 2,
    CancelInstruction = 3,
    ChangePrice = 4
};

// The number of Conditions is sent as one byte.
const size_t MAX_CONDITIONS = 255;

// Turns a Request into bytes. Throws std::invalid_argument if it has more than 'MAX_CONDITIONS' conditions.
Bytes encode_request(const Request& request);

// Turns bytes back into a Request. Returns no value if the bytes are not exactly one correct Request.
std::optional<Request> decode_request(std::span<const std::uint8_t> bytes);
