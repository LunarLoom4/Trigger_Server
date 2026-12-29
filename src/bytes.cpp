#include <cstring>

#include "bytes.h"


void
ByteWriter::write_byte(std::uint8_t byte) {
    bytes.push_back(byte);
}

void
ByteWriter::write_int(int number) {
    const std::size_t size = sizeof(int);  // size = 4 for 'int'.

    std::uint8_t number_bytes[size];
    std::memcpy(number_bytes, &number, size);

    for (size_t i = 0; i < size; ++i) {
        bytes.push_back(number_bytes[i]);
    }
}

const Bytes&
ByteWriter::get_bytes() const {
    return bytes;
}


ByteReader::ByteReader(std::span<const std::uint8_t> bytes) : bytes(bytes) {}

std::uint8_t
ByteReader::read_byte() {
    if (failed || position >= bytes.size()) {
        failed = true;
        return 0;
    }

    std::uint8_t byte;
    byte = bytes[position];
    position++;

    return byte;
}

int
ByteReader::read_int() {
    const std::size_t size = sizeof(int);  // size = 4 for 'int'.

    if (failed || position + (size - 1) >= bytes.size()) {
        failed = true;
        return 0;
    }

    int number;
    std::memcpy(&number, bytes.data() + position, size);
    position += size;

    return number;
}

bool
ByteReader::has_failed() const {
    return failed;
}

bool
ByteReader::is_at_end() const {
    return position == bytes.size();
}
