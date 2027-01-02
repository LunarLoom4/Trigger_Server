#include <exception>
#include <iostream>
#include <utility>

#include "trigger_server.h"


TriggerServer::TriggerServer(int port, int max_users) : listener(port), max_users(max_users) {
    watcher.add(listener.get_socket_number());
}

int
TriggerServer::get_port() const {
    return listener.get_port();
}

int
TriggerServer::get_num_users() const {
    return static_cast<int>(users.size());
}

void
TriggerServer::handle_next_events() {
    std::vector<int> ready_sockets = watcher.wait();

    for (int socket_fd : ready_sockets) {
        if (socket_fd == listener.get_socket_number()) {
            accept_user();
        }
        else {
            serve_user(socket_fd);
        }
    }

    std::cout << "Served " << ready_sockets.size() << " sockets. Looping again..." << std::endl;
}

void
TriggerServer::accept_user() {
    try {
        Connection new_user_connection = listener.accept_connection();

        const int new_user_socket_number = new_user_connection.get_socket_number();

        if (get_num_users() >= max_users) {
            std::cerr << "Maximum User Limit reached. Please try again after some time." << std::endl;
            return;
        }

        watcher.add(new_user_socket_number);

        users.emplace(new_user_socket_number, std::move(new_user_connection));

        std::cout << "New User with Socket Number: " << new_user_socket_number << " connected successfully." << std::endl;
        return;
    }
    catch (const std::exception& error) {
        std::cerr << "Error while accepting a New User: " << error.what() << std::endl;
        return;
    }
}

void
TriggerServer::serve_user(int socket_number) {
    Connection& user = users.at(socket_number);

    try {
        const Bytes received_bytes = user.receive_bytes();

        if (received_bytes.empty()) {
            std::cout << "User with Socket Number: " << socket_number << " has disconnected." << std::endl;
            users.erase(socket_number);
            return;
        }

        std::cout << "Received " << received_bytes.size() << " bytes from User with Socket Number: " << socket_number << "." << std::endl;

        user.send_bytes(received_bytes);
    }
    catch (const std::exception& error) {
        std::cerr << "Error while serving User with Socket Number: " << socket_number << ". Error: " << error.what() << std::endl;
        users.erase(socket_number);
        return;
    }
}
