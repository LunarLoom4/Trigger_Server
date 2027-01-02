#pragma once

#include "bytes.h"


// The Port Number on which the Server waits for connections.
const int SERVER_PORT = 9000;


// One end of a connection between two programs. The connection is closed when this object is destroyed.
class Connection {
private:
    // Linux gives every open connection a number. We name this number whenever we want something from Linux.
    int socket_number;

public:
    explicit Connection(int socket_number);
    ~Connection();

    // A Connection Socket can NOT be copied: Otherwise, two Connection objects would close the same connection.
    Connection(const Connection&) = delete;
    Connection& operator = (const Connection&) = delete;

    // A Connection Socket can be moved: We can transfer ownership of the connection to another Connection object.
    Connection(Connection&& other) noexcept;

    int get_socket_number() const;

    // Sends all the bytes to the other program. Throws std::runtime_error if the connection is lost.
    void send_bytes(const Bytes& bytes);

    // Waits until some bytes arrive, and returns them. They can be a part of a message, or several messages.
    // Returns no bytes ONLY if the other program has closed the connection.
    // Throws std::runtime_error if the connection is lost.
    Bytes receive_bytes();
};


// Used by the Server. Waits on a port for programs that want to connect.
class Listener {
private:
    int socket_number;

public:
    // Throws std::runtime_error if another program already uses this port. With port 0, Linux chooses a free one.
    explicit Listener(int port);
    ~Listener();

    // A Listening Socket can NOT be copied: Otherwise, two Listener objects would close the same listening socket.
    Listener(const Listener&) = delete;
    Listener& operator = (const Listener&) = delete;

    int get_socket_number() const;

    int get_port() const;

    // Waits until a program connects, and returns the Server's end of the new connection.
    Connection accept_connection();
};

// Used by the other programs. Connects to the Server on this computer.
// Throws std::runtime_error if no Server is waiting on this port.
Connection connect_to_server(int port);
