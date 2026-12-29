#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>


using Bytes = std::vector<std::uint8_t>;


// Builds a message piece by piece.
class ByteWriter {
private:
    Bytes bytes;

public:
    void write_byte(std::uint8_t byte);

    // Copies the 4 bytes of a number, exactly as they are in memory.
    void write_int(int number);

    const Bytes& get_bytes() const;
};

// Reads a message piece by piece, in the same order as it was written.
class ByteReader {
private:
    // Only looks at the bytes, does NOT own them.
    std::span<const std::uint8_t> bytes;

    // Position of the next byte to read.
    size_t position = 0;

    // True if an attempt was made to read beyond the end of the bytes.
    bool failed = false;

public:
    explicit ByteReader(std::span<const std::uint8_t> bytes);

    std::uint8_t read_byte();
    int read_int();

    // Returns true if an attempt was made to read beyond the end of the bytes.
    bool has_failed() const;

    // Returns true if every byte was read.
    bool is_at_end() const;
};
