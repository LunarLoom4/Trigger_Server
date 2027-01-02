#pragma once

#include <string>


// Linux writes the reason of the last problem into 'errno'. This function turns it into an exception with a human-readable text.
[[noreturn]] void throw_error(const std::string& problem);
