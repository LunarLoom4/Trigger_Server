#include <cerrno>
#include <cstring>
#include <format>
#include <stdexcept>

#include "linux_error.h"


[[noreturn]] void
throw_error(const std::string& problem) {
    throw std::runtime_error(std::format("{} : {}", std::strerror(errno), problem));
}
