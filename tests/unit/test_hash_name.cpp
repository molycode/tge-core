#include <gtest/gtest.h>
#include <tge/hash_name.hpp>

#include <cstdint>

//////////////////////////////////////////////////////////////////////////
// Negative control: give the 32-bit width the prime 0x01000197, and "a" and "foobar" read other values.
TEST(HashName, Of32BitsMatchesTheFnv1aTestVectors)
{
	static_assert(Tge::HashName<uint32_t>("") == 0x811c9dc5u);

	EXPECT_EQ(Tge::HashName<uint32_t>("a"), 0xe40c292cu);
	EXPECT_EQ(Tge::HashName<uint32_t>("foobar"), 0xbf9cf968u);
}

//////////////////////////////////////////////////////////////////////////
// Negative control: give the 64-bit width the prime 0x100000001B5, and "a" and "foobar" read other values.
TEST(HashName, Of64BitsMatchesTheFnv1aTestVectors)
{
	static_assert(Tge::HashName<uint64_t>("") == 0xcbf29ce484222325ull);

	EXPECT_EQ(Tge::HashName<uint64_t>("a"), 0xaf63dc4c8601ec8cull);
	EXPECT_EQ(Tge::HashName<uint64_t>("foobar"), 0x85944171f73967e8ull);
}

//////////////////////////////////////////////////////////////////////////
// Where char is signed, a UTF-8 name's high bytes would hash as negative numbers.
// Negative control: XOR the char itself, not its byte, and it reads 0x79fdd5c1.
TEST(HashName, HashesANamesBytesAboveSevenBitsAsBytes)
{
	EXPECT_EQ(Tge::HashName<uint32_t>("caf\xC3\xA9.hdr"), 0x03af65c1u);
}
