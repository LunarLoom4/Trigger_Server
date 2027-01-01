#include <exception>
#include <iostream>

#include "connection.h"
#include "print_bytes.h"


// The Server program. For now, it accepts ONE User and sends every byte back.
int main() {
    try {
        Listener listener(SERVER_PORT);
        std::cout << "Waiting for a User on port " << SERVER_PORT << "..." << std::endl;

        Connection user = listener.accept_connection();
        std::cout << "A User has connected." << std::endl;

        Bytes bytes = user.receive_bytes();
        while (!bytes.empty()) {
            print_bytes("Received:  ", bytes);
            user.send_bytes(bytes);
            print_bytes("Sent back: ", bytes);

            bytes = user.receive_bytes();
        }

        std::cout << "The User has left." << std::endl;
    }
    catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}
