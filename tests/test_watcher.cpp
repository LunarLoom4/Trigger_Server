#include <algorithm>
#include <vector>

#include <gtest/gtest.h>

#include "connection.h"
#include "watcher.h"


TEST(Watcher, ReturnsOnlyTheSocketThatIsReady)
{
    Listener listener(0);
    Connection meera = connect_to_server(listener.get_port());
    Connection meeras_server_end = listener.accept_connection();
    Connection asha = connect_to_server(listener.get_port());
    Connection ashas_server_end = listener.accept_connection();

    Watcher watcher;
    watcher.add(listener.get_socket_number());
    watcher.add(meeras_server_end.get_socket_number());
    watcher.add(ashas_server_end.get_socket_number());

    asha.send_bytes(Bytes{1, 2, 3});
    EXPECT_EQ(watcher.wait(), (std::vector<int>{ashas_server_end.get_socket_number()}));
}

TEST(Watcher, ReturnsAllSocketsThatAreReady)
{
    Listener listener(0);
    Connection meera = connect_to_server(listener.get_port());
    Connection meeras_server_end = listener.accept_connection();

    Watcher watcher;
    watcher.add(listener.get_socket_number());
    watcher.add(meeras_server_end.get_socket_number());

    // Meera sends bytes, and Asha wants to connect.
    meera.send_bytes(Bytes{1, 2, 3});
    Connection asha = connect_to_server(listener.get_port());

    std::vector<int> ready_sockets = watcher.wait();
    std::ranges::sort(ready_sockets);

    std::vector<int> expected_sockets = {listener.get_socket_number(), meeras_server_end.get_socket_number()};
    std::ranges::sort(expected_sockets);
    EXPECT_EQ(ready_sockets, expected_sockets);
}

TEST(Watcher, ReturnsASocketAgainUntilItsBytesAreRead)
{
    Listener listener(0);
    Connection meera = connect_to_server(listener.get_port());
    Connection meeras_server_end = listener.accept_connection();

    Watcher watcher;
    watcher.add(meeras_server_end.get_socket_number());
    const std::vector<int> meeras_socket = {meeras_server_end.get_socket_number()};

    meera.send_bytes(Bytes{1, 2, 3});
    EXPECT_EQ(watcher.wait(), meeras_socket);
    EXPECT_EQ(watcher.wait(), meeras_socket);
}
