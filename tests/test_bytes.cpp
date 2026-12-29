#include <limits>

#include <gtest/gtest.h>

#include "bytes.h"


// Writes one number and returns its bytes.
Bytes bytes_of(int number)
{
    ByteWriter writer;
    writer.write_int(number);
    return writer.get_bytes();
}


TEST(ByteWriter, WritesTheFourBytesOfTheNumber)
{
    EXPECT_EQ(bytes_of(1), (Bytes{1, 0, 0, 0}));
    EXPECT_EQ(bytes_of(256), (Bytes{0, 1, 0, 0}));

    // 150000 = 240 + 73 * 256 + 2 * 65536.
    EXPECT_EQ(bytes_of(150000), (Bytes{240, 73, 2, 0}));

    EXPECT_EQ(bytes_of(-1), (Bytes{255, 255, 255, 255}));
}

TEST(ByteReader, ReadsBackEveryKindOfNumber)
{
    const std::vector<int> numbers = {
        0, 1, -1, 127, 128, 255, 256, 65535, 65536, 150000, -150000,
        std::numeric_limits<int>::max(), std::numeric_limits<int>::min()
    };

    for (int number : numbers) {
        Bytes bytes = bytes_of(number);
        ByteReader reader(bytes);

        EXPECT_EQ(reader.read_int(), number);
        EXPECT_TRUE(reader.is_at_end());
        EXPECT_FALSE(reader.has_failed());
    }
}

TEST(ByteReader, ReadsInTheOrderOfWriting)
{
    ByteWriter writer;
    writer.write_byte(9);
    writer.write_int(150000);
    writer.write_byte(7);

    ByteReader reader(writer.get_bytes());

    EXPECT_EQ(reader.read_byte(), 9);
    EXPECT_EQ(reader.read_int(), 150000);
    EXPECT_FALSE(reader.is_at_end());
    EXPECT_EQ(reader.read_byte(), 7);
    EXPECT_TRUE(reader.is_at_end());
    EXPECT_FALSE(reader.has_failed());
}

TEST(ByteReader, FailsWhenTooFewBytesAreLeft)
{
    const Bytes four_bytes = {1, 2, 3, 4};
    ByteReader reader(four_bytes);

    // After this, only 3 bytes are left.
    EXPECT_EQ(reader.read_byte(), 1);

    EXPECT_EQ(reader.read_int(), 0);
    EXPECT_TRUE(reader.has_failed());
    EXPECT_FALSE(reader.is_at_end());

    // It stays failed, although a single byte would still fit.
    EXPECT_EQ(reader.read_byte(), 0);
    EXPECT_TRUE(reader.has_failed());
}

TEST(ByteReader, FailsWhenThereIsNoByte)
{
    const Bytes no_bytes;
    ByteReader reader(no_bytes);

    EXPECT_TRUE(reader.is_at_end());
    EXPECT_FALSE(reader.has_failed());

    EXPECT_EQ(reader.read_byte(), 0);
    EXPECT_TRUE(reader.has_failed());
}
