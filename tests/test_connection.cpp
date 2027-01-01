#include <chrono>
#include <csignal>
#include <optional>
#include <stdexcept>
#include <thread>

#include <gtest/gtest.h>

#include "connection.h"
#include "message_splitter.h"
#include "requests.h"


// Collects everything that arrives, until the other end closes the connection.
Bytes receive_everything(Connection& connection)
{
    Bytes everything;

    Bytes bytes = connection.receive_bytes();
    while (!bytes.empty()) {
        for (const std::uint8_t& byte : bytes) {
            everything.push_back(byte);
        }

        // No test sends so many bytes. Without this limit, a mistake could fill the whole memory.
        if (everything.size() > 10'000'000) throw std::runtime_error("Received too many bytes");

        bytes = connection.receive_bytes();
    }

    return everything;
}


TEST(Connection, CarriesBytesFromTheUserToTheServer)
{
    const Bytes bytes = {5, 0, 0, 0,  1,  7, 0, 0, 0};
    Listener listener(0);

    // The User's end is destroyed at the closing bracket, so the connection is closed there.
    {
        Connection users_end = connect_to_server(listener.get_port());
        users_end.send_bytes(bytes);
    }

    Connection servers_end = listener.accept_connection();
    EXPECT_EQ(receive_everything(servers_end), bytes);
}

TEST(Connection, CarriesBytesFromTheServerToTheUser)
{
    const Bytes bytes = {9, 0, 0, 0,  1,  7, 0, 0, 0,  0, 0, 0, 0};
    Listener listener(0);
    Connection users_end = connect_to_server(listener.get_port());

    {
        Connection servers_end = listener.accept_connection();
        servers_end.send_bytes(bytes);
    }

    EXPECT_EQ(receive_everything(users_end), bytes);
}

TEST(Connection, CarriesManyBytesInTheRightOrder)
{
    Bytes many_bytes(5'000'000);
    for (size_t i = 0; i < many_bytes.size(); ++i) {
        many_bytes[i] = static_cast<std::uint8_t>(i % 251);
    }

    Listener listener(0);

    // Both ends must work at the same time, because Linux can't store so many bytes. So the User gets its own thread.
    std::jthread user([&] {
        try {
            Connection users_end = connect_to_server(listener.get_port());
            users_end.send_bytes(many_bytes);
        }
        catch (const std::exception& error) {
            ADD_FAILURE() << error.what();
        }
    });

    Connection servers_end = listener.accept_connection();
    EXPECT_TRUE(receive_everything(servers_end) == many_bytes);
}

TEST(Connection, CarriesARequest)
{
    const Request request = Request_AddInstruction{{{0, 148000, true}}};
    Listener listener(0);

    {
        Connection users_end = connect_to_server(listener.get_port());
        users_end.send_bytes(add_length(encode_request(request)));
    }

    Connection servers_end = listener.accept_connection();
    MessageSplitter splitter;
    splitter.add_bytes(receive_everything(servers_end));
    std::optional<Bytes> message = splitter.next_message();

    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(decode_request(*message), request);
}

TEST(Connection, ThrowsWhenSendingToAProgramThatHasLeft)
{
    Listener listener(0);
    Connection users_end = connect_to_server(listener.get_port());

    {
        Connection servers_end = listener.accept_connection();
    }

    // Linux can accept the first bytes, because it finds out only afterwards that nobody receives them.
    auto send_many_times = [&] {
        for (int i = 0; i < 100; ++i) {
            users_end.send_bytes(Bytes{1, 2, 3});
        }
    };
    EXPECT_THROW(send_many_times(), std::runtime_error);
}

TEST(Connection, ReturnsAsSoonAsSomeBytesHaveArrived)
{
    const Bytes bytes = {1, 2, 3};
    Listener listener(0);
    Connection users_end = connect_to_server(listener.get_port());
    Connection servers_end = listener.accept_connection();

    // Both ends stay open, so waiting for more bytes would never end.
    users_end.send_bytes(bytes);
    EXPECT_EQ(servers_end.receive_bytes(), bytes);

    servers_end.send_bytes(bytes);
    EXPECT_EQ(users_end.receive_bytes(), bytes);
}

TEST(Connection, ThrowsWhenReceivingFromALostConnection)
{
    Listener listener(0);
    Connection users_end = connect_to_server(listener.get_port());
    users_end.send_bytes(Bytes{1, 2, 3});

    // The Server leaves without reading the bytes. Linux reports this to the User as a lost connection.
    {
        Connection servers_end = listener.accept_connection();
    }

    EXPECT_THROW(users_end.receive_bytes(), std::runtime_error);
}

TEST(Connection, SendsTheRestWhenLinuxTakesOnlyAPart)
{
    Bytes many_bytes(5'000'000);
    for (size_t i = 0; i < many_bytes.size(); ++i) {
        many_bytes[i] = static_cast<std::uint8_t>(i % 251);
    }

    // A signal interrupts a waiting send(), which then returns after only a part of the bytes.
    std::signal(SIGUSR1, [](int) {});
    Listener listener(0);

    std::jthread user([&] {
        try {
            Connection users_end = connect_to_server(listener.get_port());
            users_end.send_bytes(many_bytes);
        }
        catch (const std::exception& error) {
            ADD_FAILURE() << error.what();
        }
    });

    Connection servers_end = listener.accept_connection();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    pthread_kill(user.native_handle(), SIGUSR1);

    EXPECT_TRUE(receive_everything(servers_end) == many_bytes);
}

TEST(Connection, KeepsWaitingAfterASignal)
{
    // This handler does nothing. But without SA_RESTART, the signal makes a waiting recv() return -1 with the error EINTR.
    struct sigaction action{};
    action.sa_handler = [](int) {};
    sigaction(SIGUSR1, &action, nullptr);

    const Bytes bytes = {1, 2, 3};
    Listener listener(0);
    Connection users_end = connect_to_server(listener.get_port());
    Connection servers_end = listener.accept_connection();

    std::jthread server([&] {
        try {
            EXPECT_EQ(servers_end.receive_bytes(), bytes);
        }
        catch (const std::exception& error) {
            ADD_FAILURE() << error.what();
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    pthread_kill(server.native_handle(), SIGUSR1);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    users_end.send_bytes(bytes);
}

TEST(Listener, ThrowsWhenThePortIsAlreadyUsed)
{
    Listener listener(0);

    EXPECT_THROW(Listener(listener.get_port()), std::runtime_error);
}

TEST(Listener, CanUseThePortAgainAfterItWasClosed)
{
    int port = 0;
    {
        Listener listener(0);
        port = listener.get_port();
    }

    EXPECT_THROW(connect_to_server(port), std::runtime_error);

    Listener listener(port);
    EXPECT_EQ(listener.get_port(), port);
}
