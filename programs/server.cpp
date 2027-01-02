#include <exception>
#include <iostream>

#include "trigger_server.h"


// The Server program. It runs until it is stopped with Ctrl+C.
int main() {
    try {
        TriggerServer server(SERVER_PORT);
        std::cout << "Waiting for Users on port " << SERVER_PORT << "..." << std::endl;

        while (true) {
            server.handle_next_events();
        }
    }
    catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}
