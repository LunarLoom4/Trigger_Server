#include <exception>
#include <iostream>
#include <optional>

#include "connection.h"
#include "message_splitter.h"
#include "print_bytes.h"
#include "requests.h"


// The User program. For now, it sends ONE Request and waits until the Server sends it back.
int main() {
    try {
        Connection server = connect_to_server(SERVER_PORT);
        std::cout << "Connected to the Server." << std::endl;

        std::cout << "Enter your User ID: ";
        int user_id = 0;
        std::cin >> user_id;

        const Bytes request = add_length(encode_request(Request_LogIn{user_id}));
        server.send_bytes(request);
        print_bytes("Sent:     ", request);

        // Collect bytes until one complete message has arrived.
        MessageSplitter splitter;
        std::optional<Bytes> message = splitter.next_message();

        while (!message.has_value()) {
            const Bytes bytes = server.receive_bytes();
            if (bytes.empty()) {
                std::cerr << "Error: The Server has closed the connection." << std::endl;
                return 1;
            }

            print_bytes("Received: ", bytes);
            splitter.add_bytes(bytes);
            message = splitter.next_message();

            if (splitter.has_failed()) {
                std::cerr << "Error: The Server has sent an impossible length." << std::endl;
                return 1;
            }
        }

        print_bytes("The message without its length: ", *message);
    }
    catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}
