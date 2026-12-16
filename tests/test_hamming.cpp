
#include <gtest/gtest.h>
#include "hamming.h"
#include <vector>
#include <cstdint>

TEST(HammingTest, CountCheckBitsTest){
    EXPECT_EQ(CountCheckBits(1),2);
    EXPECT_EQ(CountCheckBits(4),3);
    EXPECT_EQ(CountCheckBits(8),4);
    EXPECT_EQ(CountCheckBits(12),5);
}

TEST(HammingTest, SizeBlockTest){
    EXPECT_EQ(SizeBlock(4,3),8);
    EXPECT_EQ(SizeBlock(8,4),13);
}

TEST(HammingTest, PlaceForCheckTest){
    EXPECT_TRUE(PlaceForCheck(1));
    EXPECT_TRUE(PlaceForCheck(2));
    EXPECT_TRUE(PlaceForCheck(4));
    EXPECT_FALSE(PlaceForCheck(0));
    EXPECT_FALSE(PlaceForCheck(3));
    EXPECT_FALSE(PlaceForCheck(5));
}

TEST(HammingTest, PlaceInformBitsTest){
    std::vector<uint8_t> bits={1,0,1,1};
    std::vector<uint8_t> expected={0,0,1,0,0,1,1,0};

    EXPECT_EQ(PlaceInformBits(bits,8),expected);
}

TEST(HammingTest, PlaceCheckBitsTest){
    std::vector<uint8_t> block={0,0,1,0,0,1,1,0};
    std::vector<uint8_t> expected={0,1,1,0,0,1,1,0};

    PlaceCheckBits(block,8);

    EXPECT_EQ(block,expected);
}

TEST(HammingTest, LastBitTest){
    std::vector<uint8_t> block={1,0,1,0,1,0,0,0};

    LastBit(block,8);
    EXPECT_EQ(block[7],1);

    block[0]=0;
    LastBit(block,8);
    EXPECT_EQ(block[7],0);
}

TEST(HammingTest, SyndromeTest){
    std::vector<uint8_t> block={0,1,1,0,0,1,1,0};

    EXPECT_EQ(Syndrome(block,8),0);

    block[5]^=1;

    EXPECT_EQ(Syndrome(block,8),6);
}

TEST(HammingTest, LastBitCheckTest){
    std::vector<uint8_t> block={0,1,1,0,0,1,1,0};

    EXPECT_TRUE(LastBitCheck(block,8));

    block[2]^=1;

    EXPECT_FALSE(LastBitCheck(block,8));
}

TEST(HammingTest, CorrectTest){
    std::vector<uint8_t> block={0,1,1,0,0,0,1,0};
    std::vector<uint8_t> expected={0,1,1,0,0,1,1,0};

    Correct(block,8,6);

    EXPECT_EQ(block,expected);
}

TEST(HammingTest, ExtractInformBitsTest){
    std::vector<uint8_t> block={0,1,1,0,0,1,1,0};
    std::vector<uint8_t> expected={1,0,1,1};

    EXPECT_EQ(ExtractInformBits(block,8),expected);
}

TEST(HammingTest, EncodeTest){
    std::vector<uint8_t> bits={1,0,1,1};
    std::vector<uint8_t> expected={0,1,1,0,0,1,1,0};

    EXPECT_EQ(Encode(bits),expected);
}

TEST(HammingTest, CorrectMistakeTest){
    std::vector<uint8_t> expected={0,1,1,0,0,1,1,0};
    std::vector<uint8_t> block=expected;

    EXPECT_EQ(CorrectMistake(block,8),Status::kNoMistakes);

    block[2]^=1;

    EXPECT_EQ(CorrectMistake(block,8),Status::kCorrectedMistake);
    EXPECT_EQ(block,expected);

    block=expected;
    block[7]^=1;

    EXPECT_EQ(CorrectMistake(block,8),Status::kCorrectedMistake);
    EXPECT_EQ(block,expected);

    block=expected;
    block[2]^=1;
    block[5]^=1;

    EXPECT_EQ(CorrectMistake(block,8),Status::kDoubleMistakes);
}

TEST(HammingTest, DecodeTest){
    std::vector<uint8_t> block={0,1,1,0,0,1,1,0};
    std::vector<uint8_t> expected={1,0,1,1};

    EXPECT_EQ(Decode(block,8),expected);

    block[2]^=1;

    EXPECT_EQ(Decode(block,8),expected);

    block[5]^=1;

    EXPECT_TRUE(Decode(block,8).empty());
}

TEST(HammingTest, BytesToBitsTest){
    std::vector<uint8_t> bytes={13};
    std::vector<uint8_t> expected={1,0,1,1,0,0,0,0};

    EXPECT_EQ(BytesToBits(bytes),expected);
}

TEST(HammingTest, BitsToBytesTest){
    std::vector<uint8_t> bits={1,0,1,1,0,0,0,0};
    std::vector<uint8_t> expected={13};

    EXPECT_EQ(BitsToBytes(bits),expected);
}

TEST(HammingTest, EncodeBytesTest){
    std::vector<uint8_t> bytes={1};
    std::vector<uint8_t> expected={7,16};

    EXPECT_EQ(EncodeBytes(bytes),expected);
}

TEST(HammingTest, DecodeBytesTest){
    std::vector<uint8_t> bytes={7,16};
    std::vector<uint8_t> expected={1};
    std::vector<uint8_t> result;

    EXPECT_EQ(DecodeBytes(bytes,1,result),Status::kNoMistakes);
    EXPECT_EQ(result,expected);

    bytes[0]^=1;

    EXPECT_EQ(DecodeBytes(bytes,1,result),Status::kCorrectedMistake);
    EXPECT_EQ(result,expected);

    bytes[0]^=2;

    EXPECT_EQ(DecodeBytes(bytes,1,result),Status::kDoubleMistakes);
    EXPECT_TRUE(result.empty());
}

TEST(HammingTest, CountBlockBytesTest){
    EXPECT_EQ(CountBlockBytes(1),2);
    EXPECT_EQ(CountBlockBytes(2),3);
    EXPECT_EQ(CountBlockBytes(8),9);
}
