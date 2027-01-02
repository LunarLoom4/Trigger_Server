#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <sys/resource.h>
#include <unistd.h>

#include "trigger_server.h"


// The Server and the Users are in the same thread here. So a test decides exactly when the Server works.

// Lets the Server work until this many Users are connected.
void wait_for_users(TriggerServer& server, int num_users)
{
    while (server.get_num_users() != num_users) {
        server.handle_next_events();
    }
}


TEST(TriggerServer, SendsTheBytesBack)
{
    TriggerServer server(0);
    Connection meera = connect_to_server(server.get_port());
    wait_for_users(server, 1);

    meera.send_bytes(Bytes{1, 2, 3});
    server.handle_next_events();
    EXPECT_EQ(meera.receive_bytes(), (Bytes{1, 2, 3}));

    meera.send_bytes(Bytes{4, 5});
    server.handle_next_events();
    EXPECT_EQ(meera.receive_bytes(), (Bytes{4, 5}));
}

TEST(TriggerServer, ServesAshaWhileMeeraIsSilent)
{
    TriggerServer server(0);
    Connection meera = connect_to_server(server.get_port());
    Connection asha = connect_to_server(server.get_port());
    wait_for_users(server, 2);

    // Meera is connected, but she sends nothing.
    asha.send_bytes(Bytes{9});
    server.handle_next_events();
    EXPECT_EQ(asha.receive_bytes(), (Bytes{9}));

    // Later, Meera is served normally.
    meera.send_bytes(Bytes{7});
    server.handle_next_events();
    EXPECT_EQ(meera.receive_bytes(), (Bytes{7}));
}

TEST(TriggerServer, SendsEveryUserTheirOwnBytes)
{
    const int num_users = 100;
    TriggerServer server(0);

    std::vector<Connection> users;
    for (int i = 0; i < num_users; ++i) {
        users.push_back(connect_to_server(server.get_port()));
    }
    wait_for_users(server, num_users);

    for (int i = 0; i < num_users; ++i) {
        users[i].send_bytes(Bytes{static_cast<std::uint8_t>(i)});
    }

    // One call handles at most 64 sockets, so the Server needs two calls for 100 Users.
    server.handle_next_events();
    server.handle_next_events();

    for (int i = 0; i < num_users; ++i) {
        EXPECT_EQ(users[i].receive_bytes(), (Bytes{static_cast<std::uint8_t>(i)}));
    }
}

TEST(TriggerServer, KeepsRunningWhenAUserLeaves)
{
    TriggerServer server(0);
    Connection asha = connect_to_server(server.get_port());

    // Meera connects, and leaves at the closing bracket.
    {
        Connection meera = connect_to_server(server.get_port());
        wait_for_users(server, 2);
    }
    wait_for_users(server, 1);

    asha.send_bytes(Bytes{9});
    server.handle_next_events();
    EXPECT_EQ(asha.receive_bytes(), (Bytes{9}));

    // A new User can connect, although Linux may give her the old socket number of Meera.
    Connection priya = connect_to_server(server.get_port());
    wait_for_users(server, 2);

    priya.send_bytes(Bytes{5});
    server.handle_next_events();
    EXPECT_EQ(priya.receive_bytes(), (Bytes{5}));
}

TEST(TriggerServer, KeepsRunningWhenAConnectionIsLost)
{
    TriggerServer server(0);
    Connection asha = connect_to_server(server.get_port());

    // Meera leaves without reading her answer. Linux reports this to the Server as a lost connection.
    {
        Connection meera = connect_to_server(server.get_port());
        wait_for_users(server, 2);

        meera.send_bytes(Bytes{7});
        server.handle_next_events();
    }
    server.handle_next_events();
    EXPECT_EQ(server.get_num_users(), 1);

    asha.send_bytes(Bytes{9});
    server.handle_next_events();
    EXPECT_EQ(asha.receive_bytes(), (Bytes{9}));
}

TEST(TriggerServer, RefusesUsersWhenItIsFull)
{
    TriggerServer server(0, 2);
    Connection meera = connect_to_server(server.get_port());
    Connection asha = connect_to_server(server.get_port());
    wait_for_users(server, 2);

    // The Server closes the connection of Priya directly. So she receives no bytes.
    Connection priya = connect_to_server(server.get_port());
    server.handle_next_events();
    EXPECT_EQ(server.get_num_users(), 2);
    EXPECT_EQ(priya.receive_bytes(), Bytes{});

    // The others are still served.
    asha.send_bytes(Bytes{9});
    server.handle_next_events();
    EXPECT_EQ(asha.receive_bytes(), (Bytes{9}));
}

TEST(TriggerServer, KeepsRunningWhenAUserCanNotBeAccepted)
{
    TriggerServer server(0);
    Connection meera = connect_to_server(server.get_port());

    // Linux gives a new socket the lowest free number. So with this limit, no new socket can be created.
    rlimit old_limit{};
    ::getrlimit(RLIMIT_NOFILE, &old_limit);

    const int free_number = ::dup(meera.get_socket_number());
    ::close(free_number);

    rlimit small_limit = old_limit;
    small_limit.rlim_cur = static_cast<rlim_t>(free_number);
    ::setrlimit(RLIMIT_NOFILE, &small_limit);

    EXPECT_NO_THROW(server.handle_next_events());
    EXPECT_EQ(server.get_num_users(), 0);

    // Now Linux allows new sockets again, and Meera is accepted.
    ::setrlimit(RLIMIT_NOFILE, &old_limit);
    wait_for_users(server, 1);
}
