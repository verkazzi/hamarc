
#include <gtest/gtest.h>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <string>

TEST(MainTest, InvalidArgumentsTest){
    std::string command=std::string("\"")+HAMARC_EXE_PATH+"\" -f";

    EXPECT_NE(std::system(command.c_str()),0);
}

TEST(MainTest, NoOperationTest){
    std::string command=std::string("\"")+HAMARC_EXE_PATH+"\"";

    EXPECT_NE(std::system(command.c_str()),0);
}

TEST(MainTest, FailedOperationTest){
    std::filesystem::remove("missing_main.haf");

    std::string command=std::string("\"")+HAMARC_EXE_PATH+
        "\" -l -f missing_main.haf";

    EXPECT_NE(std::system(command.c_str()),0);
}

TEST(MainTest, SuccessTest){
    std::ofstream file("main_source.txt");
    file<<"Hello";
    file.close();

    std::string command=std::string("\"")+HAMARC_EXE_PATH+
        "\" -c -f main_archive.haf main_source.txt";

    EXPECT_EQ(std::system(command.c_str()),0);
    EXPECT_TRUE(std::filesystem::exists("main_archive.haf"));

    std::filesystem::remove("main_source.txt");
    std::filesystem::remove("main_archive.haf");
}
