#pragma once

#include <iostream>

#include <string>

#include "bytes.h"


// Prints a text, and the bytes after it.
inline void
print_bytes(const std::string& text, const Bytes& bytes) {
    std::cout << text;

    for (const std::uint8_t& byte : bytes) {
        std::cout << static_cast<int>(byte) << " ";
    }

    std::cout << std::endl;
}
