#pragma once

#include <map>

#include "connection.h"
#include "watcher.h"


// The Server. It serves many Users with ONE thread. For now, it sends every byte back to the User who sent it.
class TriggerServer {
private:
    Listener listener;
    Watcher watcher;

    // All connected Users. Key = Socket Number of the connection.
    std::map<int, Connection> users;
    int max_users;

    // Accepts one User who is waiting at the Listener. If the Server is full, the new connection is closed again.
    void accept_user();

    // Receives the bytes of one User and sends them back. Removes the User if the connection is closed or lost.
    void serve_user(int socket_number);

public:
    // Throws std::runtime_error if another program already uses this port. With port 0, Linux chooses a free one.
    // Linux normally allows a program 1024 open sockets and files, so the limit for Users must be a bit lower.
    explicit TriggerServer(int port, int max_users = 1000);

    int get_port() const;

    int get_num_users() const;

    // Sleeps until something happens, and then handles everything that is ready.
    void handle_next_events();
};
