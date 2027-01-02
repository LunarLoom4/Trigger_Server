#include <cerrno>

#include <sys/epoll.h>
#include <unistd.h>

#include "linux_error.h"
#include "watcher.h"


Watcher::Watcher() : epoll_number(::epoll_create1(0)) {
    if (epoll_number == -1) throw_error("Could not create a Watcher.");
}

Watcher::~Watcher() {
    ::close(epoll_number);
}

void
Watcher::add(int socket_number) {
    epoll_event event{};
    event.events = EPOLLIN;             // Wake us up when there is something to read.
    event.data.fd = socket_number;      // Linux gives this number back to us in 'wait'.

    if (::epoll_ctl(epoll_number, EPOLL_CTL_ADD, socket_number, &event) == -1) {
        throw_error("Could not watch a socket (fd = " + std::to_string(socket_number) + ").");
    }
}

std::vector<int>
Watcher::wait() {
    const int max_events = 64;
    epoll_event events[max_events];

    while (true) {
        // Sleeps until at least one socket is ready. The -1 means: Wait as long as it takes.
        // Returns the number of ready sockets or -1 for errors.
        const int num_events = ::epoll_wait(epoll_number, events, max_events, -1);

        if (num_events == -1) {
            // A signal interrupted us while we were waiting. Nothing is broken, so wait again.
            if (errno == EINTR) continue;

            throw_error("Could not wait for the sockets.");
        }

        std::vector<int> ready_sockets;
        for (int i = 0; i < num_events; ++i) {
            ready_sockets.push_back(events[i].data.fd);
        }

        return ready_sockets;
    }
}
