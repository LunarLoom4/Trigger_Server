#pragma once

#include <vector>


// Watches many sockets at the same time, and tells which of them need our attention.
class Watcher {
private:
    // The number of the 'epoll' object, which Linux keeps for us. It contains the list of watched sockets.
    int epoll_number;

public:
    Watcher();
    ~Watcher();

    // Copying 'Watcher' leaves two objects holding the same 'epoll_number', causing a double '::close()' when their destructors run.
    Watcher(const Watcher&) = delete;
    Watcher& operator = (const Watcher&) = delete;

    // Puts a socket on the list. Linux takes it off the list by itself, when the socket is closed.
    void add(int socket_number);

    // Sleeps until something happens on at least one watched socket. Returns the numbers of all sockets that are ready:
    // Bytes have arrived, the other program has left, the connection is lost, or (for a Listener) somebody wants to connect.
    std::vector<int> wait();
};
