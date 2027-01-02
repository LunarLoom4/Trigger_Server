#include <cerrno>
#include <cstdint>
#include <stdexcept>

#include <string>

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "connection.h"
#include "linux_error.h"


// ---------- Helper Functions ----------

// Allocates a new, unconnected IPv4 TCP socket file descriptor from the OS.
static int
create_socket() {
    const int socket_number = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_number < 0) throw_error("Could not create a socket.");

    return socket_number;
}

// Builds an IPv4 address struct for 127.0.0.1:<port> in network byte order (Big-Endian).
static sockaddr_in
address_of_port(int port) {
    // Zero-initializes unused padding bytes (sin_zero).
    sockaddr_in address{};

    // Uses IPv4 addressing.
    address.sin_family = AF_INET;

    // Port is 'port'.
    address.sin_port = htons(static_cast<std::uint16_t>(port));

    // IPv4 Address is the Source Device itself (127.0.0.1), and not the Internet.
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    return address;
}


// ---------- Connection ----------

Connection::Connection(int socket_number) : socket_number(socket_number) {}

Connection::~Connection() {
    // After a move, this object has no connection anymore.
    if (socket_number != -1) ::close(socket_number);
}

Connection::Connection(Connection&& other) noexcept : socket_number(other.socket_number) {
    other.socket_number = -1;
}

int
Connection::get_socket_number() const {
    return socket_number;
}

void
Connection::send_bytes(const Bytes& bytes) {
    // Not all bytes are sent in one-go and the number of sent bytes can be fewer than what we asked the OS Kernel to send.
    // So, a loop is needed to send the remaining data.
    std::size_t num_bytes_sent = 0;

    while (num_bytes_sent < bytes.size()) {
        // Copy N bytes of BUFFER data into the 'Kernel Send Buffer' via the socket connection.
        // Returns the number of bytes sent or -1 for errors.
        const ssize_t bytes_sent = ::send(socket_number, bytes.data() + num_bytes_sent, bytes.size() - num_bytes_sent, MSG_NOSIGNAL);

        if (bytes_sent == 0) {
            // Should never happen, because we always ask for at least 1 byte. Without this check, we could loop forever.
            throw std::runtime_error("Could not send: The OS Kernel has taken no bytes.");
        }
        else if (bytes_sent == -1) {
            // A signal interrupted us before any byte was sent. The connection is fine, so try again.
            if (errno == EINTR) continue;

            // Every other error means that the connection can NOT be used anymore.
            throw_error("Could not send.");
        }

        num_bytes_sent += static_cast<std::size_t>(bytes_sent);
    }
}

Bytes
Connection::receive_bytes() {
    Bytes bytes(4096);      // 4KB chunk buffer

    while (true) {
        // Copy N bytes into BUFFER data from the 'Kernel Receive Buffer' via the socket connection.
        // Returns the number of bytes copied (read) OR 0 for Graceful Disconnect OR -1 for errors.
        const ssize_t bytes_received = ::recv(socket_number, bytes.data(), bytes.size(), 0);

        if (bytes_received == 0) {
            // The other program has closed the connection (EOF). Empty Bytes tells this to the caller.
            return Bytes{};
        }
        else if (bytes_received == -1) {
            // A signal interrupted us before any byte arrived. The connection is fine, so wait again.
            if (errno == EINTR) continue;

            // Every other error means that the connection can NOT be used anymore.
            throw_error("Could not receive.");
        }

        // Keep only the bytes that have really arrived, and cut off the rest of the 4096.
        bytes.resize(static_cast<std::size_t>(bytes_received));
        return bytes;
    }
}


// ---------- Listener ----------

// Passing 'port' as 0 tells Linux to "pick any free temporary port".
Listener::Listener(int port) : socket_number(create_socket()) {
    // Bypasses TCP's post-shutdown ~60s port quarantine time (TIME_WAIT) so that the server can restart immediately on that port.
    const int yes = 1;
    ::setsockopt(socket_number, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    // Claim 127.0.0.1:<port> (bind), and switch from outgoing-client mode to passive incoming-door mode (listen).
    const sockaddr_in address = address_of_port(port);
    if (::bind(socket_number, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0 ||
        ::listen(socket_number, SOMAXCONN) < 0)
    {
        const int reason = errno;
        ::close(socket_number);
        errno = reason;
        throw_error("Could not wait on port " + std::to_string(port) + ".");
    }
}

Listener::~Listener() {
    ::close(socket_number);
}

int
Listener::get_socket_number() const {
    return socket_number;
}

// Queries the OS Kernel for the local port bound to this socket (essential when the bound port is not known).
int
Listener::get_port() const {
    sockaddr_in address{};
    socklen_t size = sizeof(address);

    if (::getsockname(socket_number, reinterpret_cast<sockaddr*>(&address), &size) < 0) {
        throw_error("Could not find the port.");
    }

    // Converts 'sin_port' from Network Byte Order (Big-Endian) back to Host Byte Order (Little-Endian).
    return ntohs(address.sin_port);
}

// '::accept' blocks (sleeps) until a client finishes the TCP handshake, then pops it from the listen queue (SOMAXCONN),
// and returns a dedicated socket for that client (leaving 'socket_number' open for other clients to connect to).
Connection
Listener::accept_connection() {
    // nullptr args: If passed, the Kernel writes the client's IP Address and Port into it before returning.
    const int new_socket_number = ::accept(socket_number, nullptr, nullptr);

    if (new_socket_number < 0) throw_error("Could not accept a connection.");

    return Connection(new_socket_number);
}


// ---------- Connecting to the Server ----------

// Opens a TCP connection to a Server hosted locally on the Source Device itself, and listening on Port 'port'.
Connection
connect_to_server(int port) {
    const int socket_number = create_socket();

    const sockaddr_in address = address_of_port(port);
    if (::connect(socket_number, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        // Preserves 'errno' after the ::close() call so we report why the ::connect() call failed.
        const int reason = errno;

        ::close(socket_number);
        errno = reason;

        throw_error("Could not connect to port " + std::to_string(port) + ".");
    }

    return Connection(socket_number);
}
