
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include <string>
#include "storage.h"

bool WriteByte(std::ofstream& out, uint8_t byte);
bool ReadByte(std::ifstream& in, uint8_t& byte);
size_t NextBlockSize(uint64_t bytes_ost, size_t block_size);

TEST(StorageTest, WriteByteTest){
    std::ofstream out("byte.haf", std::ios::binary);

    EXPECT_TRUE(WriteByte(out, 13));

    out.close();
    EXPECT_EQ(std::filesystem::file_size("byte.haf"), 2);
    std::filesystem::remove("byte.haf");
}

TEST(StorageTest, ReadByteTest){
    std::ofstream out("byte.haf", std::ios::binary);
    WriteByte(out, 13);
    out.close();

    std::ifstream in("byte.haf", std::ios::binary);
    uint8_t byte = 0;

    EXPECT_TRUE(ReadByte(in, byte));
    EXPECT_EQ(byte, 13);

    in.close();
    std::filesystem::remove("byte.haf");
}

TEST(StorageTest, WriteNumberTest){
    std::ofstream out("number.haf", std::ios::binary);

    EXPECT_TRUE(WriteNumber(out, 300, 2));

    out.close();
    EXPECT_EQ(std::filesystem::file_size("number.haf"), 4);
    std::filesystem::remove("number.haf");
}

TEST(StorageTest, ReadNumberTest){
    std::ofstream out("number.haf", std::ios::binary);
    WriteNumber(out, 300, 2);
    out.close();

    std::ifstream in("number.haf", std::ios::binary);
    uint64_t value = 0;

    EXPECT_TRUE(ReadNumber(in, value, 2));
    EXPECT_EQ(value, 300);

    in.close();
    std::filesystem::remove("number.haf");
}

TEST(StorageTest, WriteHeaderArchiveTest){
    std::ofstream out("header.haf", std::ios::binary);

    EXPECT_TRUE(WriteHeaderArchive(out, 3));

    out.close();
    EXPECT_EQ(std::filesystem::file_size("header.haf"), 16);
    std::filesystem::remove("header.haf");
}

TEST(StorageTest, ReadHeaderArchiveTest){
    std::ofstream out("header.haf", std::ios::binary);
    WriteHeaderArchive(out, 3);
    out.close();

    std::ifstream in("header.haf", std::ios::binary);
    uint32_t count = 0;

    EXPECT_TRUE(ReadHeaderArchive(in, count));
    EXPECT_EQ(count, 3);

    in.close();
    std::filesystem::remove("header.haf");
}

TEST(StorageTest, RewriteFileCountTest){
    std::ofstream out("header.haf", std::ios::binary);
    WriteHeaderArchive(out, 3);

    EXPECT_TRUE(RewriteFileCount(out, 5));

    out.close();

    std::ifstream in("header.haf", std::ios::binary);
    uint32_t count = 0;

    EXPECT_TRUE(ReadHeaderArchive(in, count));
    EXPECT_EQ(count, 5);

    in.close();
    std::filesystem::remove("header.haf");
}

TEST(StorageTest, WriteInfoFileTest){
    File info;
    info.name = "cat.txt";
    info.size = 300;
    info.block_size = 8;

    std::ofstream out("info.haf", std::ios::binary);

    EXPECT_TRUE(WriteInfoFile(out, info));

    out.close();
    EXPECT_EQ(std::filesystem::file_size("info.haf"), 38);
    std::filesystem::remove("info.haf");
}

TEST(StorageTest, ReadInfoFileTest){
    File info;
    info.name = "cat.txt";
    info.size = 300;
    info.block_size = 8;

    std::ofstream out("info.haf", std::ios::binary);
    WriteInfoFile(out, info);
    out.close();

    std::ifstream in("info.haf", std::ios::binary);
    File result;

    EXPECT_TRUE(ReadInfoFile(in, result));
    EXPECT_EQ(result.name, "cat.txt");
    EXPECT_EQ(result.size, 300);
    EXPECT_EQ(result.block_size, 8);

    in.close();
    std::filesystem::remove("info.haf");
}

TEST(StorageTest, NextBlockSizeTest){
    EXPECT_EQ(NextBlockSize(19, 8), 8);
    EXPECT_EQ(NextBlockSize(8, 8), 8);
    EXPECT_EQ(NextBlockSize(3, 8), 3);
    EXPECT_EQ(NextBlockSize(0, 8), 0);
}

TEST(StorageTest, WriteFileTest){
    std::ofstream file("source.txt");
    file << "HelloWorld";
    file.close();

    std::ofstream out("file.haf", std::ios::binary);

    EXPECT_TRUE(WriteFile(out, "source.txt", 8));

    out.close();

    EXPECT_EQ(std::filesystem::file_size("file.haf"), 12);

    std::filesystem::remove("source.txt");
    std::filesystem::remove("file.haf");
}

TEST(StorageTest, ExtractFileTest){
    std::ofstream file("source.txt");
    file << "HelloWorld";
    file.close();

    std::ofstream out("file.haf", std::ios::binary);
    WriteFile(out, "source.txt", 8);
    out.close();

    File info;
    info.size = 10;
    info.block_size = 8;

    std::ifstream in("file.haf", std::ios::binary);
    std::ofstream result("result.txt", std::ios::binary);

    EXPECT_TRUE(ExtractFile(in, result, info));

    in.close();
    result.close();

    std::ifstream check("result.txt");
    std::string text;
    check >> text;

    EXPECT_EQ(text, "HelloWorld");

    check.close();

    std::filesystem::remove("source.txt");
    std::filesystem::remove("file.haf");
    std::filesystem::remove("result.txt");
}

TEST(StorageTest, NextFileTest){
    std::ofstream file("source.txt");
    file << "HelloWorld";
    file.close();

    std::ofstream out("file.haf", std::ios::binary);
    WriteFile(out, "source.txt", 8);
    out.close();

    File info;
    info.size = 10;
    info.block_size = 8;

    std::ifstream in("file.haf", std::ios::binary);

    EXPECT_TRUE(NextFile(in, info));
    EXPECT_EQ(in.tellg(), std::streampos(12));

    in.close();

    std::filesystem::remove("source.txt");
    std::filesystem::remove("file.haf");
}

TEST(StorageTest, CopyFileTest){
    std::ofstream file("source.txt");
    file << "HelloWorld";
    file.close();

    std::ofstream out("file.haf", std::ios::binary);
    WriteFile(out, "source.txt", 8);
    out.close();

    File info;
    info.size = 10;
    info.block_size = 8;

    std::ifstream in("file.haf", std::ios::binary);
    std::ofstream copy("copy.haf", std::ios::binary);

    EXPECT_TRUE(CopyFile(in, copy, info));

    in.close();
    copy.close();

    EXPECT_EQ(std::filesystem::file_size("copy.haf"), 12);

    std::filesystem::remove("source.txt");
    std::filesystem::remove("file.haf");
    std::filesystem::remove("copy.haf");
}

TEST(StorageTest, CopyRestTest){
    std::ofstream file("source.txt");
    file << "HelloWorld";
    file.close();

    std::ifstream in("source.txt", std::ios::binary);
    std::ofstream out("copy.txt", std::ios::binary);

    in.seekg(5, std::ios::beg);

    EXPECT_TRUE(CopyRest(in, out));

    in.close();
    out.close();

    std::ifstream check("copy.txt");
    std::string text;
    check >> text;

    EXPECT_EQ(text, "World");

    check.close();

    std::filesystem::remove("source.txt");
    std::filesystem::remove("copy.txt");
}
