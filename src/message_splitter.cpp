#include <stdexcept>

#include <string>

#include "message_splitter.h"


Bytes
add_length(const Bytes& message) {
    ByteWriter writer;

    if (message.size() == 0) {
        throw std::invalid_argument("Message is empty.");
    }

    if (message.size() > static_cast<std::size_t>(MAX_MESSAGE_LENGTH)) {
        throw std::invalid_argument("A Message of " + std::to_string(message.size()) + " bytes exceeds the maximum allowed Message Length of " + std::to_string(MAX_MESSAGE_LENGTH) + " bytes.");
    }

    writer.write_int(static_cast<int>(message.size()));

    for (const std::uint8_t& byte : message) {
        writer.write_byte(byte);
    }

    return writer.get_bytes();
}


void
MessageSplitter::add_bytes(std::span<const std::uint8_t> new_bytes) {
    for (const std::uint8_t& byte : new_bytes) {
        waiting_bytes.push_back(byte);
    }
}

std::optional<Bytes>
MessageSplitter::next_message() {
    ByteReader reader(waiting_bytes);

    const int length = reader.read_int();
    if (reader.has_failed()) return std::nullopt;

    if (length <= 0 || length > MAX_MESSAGE_LENGTH) {
        failed = true;
        return std::nullopt;
    }

    if (waiting_bytes.size() < sizeof(int) + length) {
        return std::nullopt;
    }

    const Bytes valid_message(waiting_bytes.begin() + sizeof(int), waiting_bytes.begin() + sizeof(int) + length);

    waiting_bytes.erase(waiting_bytes.begin(), waiting_bytes.begin() + sizeof(int) + length);

    return valid_message;
}

bool
MessageSplitter::has_failed() const {
    return failed;
}
