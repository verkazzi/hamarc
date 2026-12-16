
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include <string>
#include <vector>
#include "core_logic.h"
#include "storage.h"

bool IsGoodBlockSize(size_t block_size);
int FindName(const OptionStruct& opt,const std::string& name);
bool AllFound(const std::vector<bool>& found);
bool AddFile(std::ofstream& out,const std::string& path,size_t block_size);
bool DeleteToTemp(const OptionStruct& opt,const std::string& temp_name);

TEST(CoreLogicTest, IsGoodBlockSizeTest){
    EXPECT_TRUE(IsGoodBlockSize(1));
    EXPECT_TRUE(IsGoodBlockSize(8));
    EXPECT_TRUE(IsGoodBlockSize(4096));

    EXPECT_FALSE(IsGoodBlockSize(0));
    EXPECT_FALSE(IsGoodBlockSize(4097));
}

TEST(CoreLogicTest, FindNameTest){
    OptionStruct opt;
    opt.file_names_={"a.txt","b.txt"};

    EXPECT_EQ(FindName(opt,"a.txt"),0);
    EXPECT_EQ(FindName(opt,"b.txt"),1);
    EXPECT_EQ(FindName(opt,"c.txt"),-1);
}

TEST(CoreLogicTest, AllFoundTest){
    EXPECT_TRUE(AllFound({true,true}));
    EXPECT_FALSE(AllFound({true,false}));
    EXPECT_TRUE(AllFound({}));
}

TEST(CoreLogicTest, AddFileTest){
    std::ofstream file("add_source.txt");
    file<<"Hello";
    file.close();

    std::ofstream out("add.haf",std::ios::binary);

    EXPECT_TRUE(AddFile(out,"add_source.txt",8));

    out.close();

    std::ifstream in("add.haf",std::ios::binary);
    File info;

    EXPECT_TRUE(ReadInfoFile(in,info));
    EXPECT_EQ(info.name,"add_source.txt");
    EXPECT_EQ(info.size,5);
    EXPECT_EQ(info.block_size,8);

    in.close();

    std::filesystem::remove("add_source.txt");
    std::filesystem::remove("add.haf");
}

TEST(CoreLogicTest, DeleteToTempTest){
    std::ofstream file("temp_source.txt");
    file<<"Hello";
    file.close();

    OptionStruct opt;
    opt.archive_name_="original_temp.haf";
    opt.file_names_={"temp_source.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    EXPECT_TRUE(DeleteToTemp(opt,"temp.haf"));

    std::ifstream in("temp.haf",std::ios::binary);
    uint32_t count=0;

    EXPECT_TRUE(ReadHeaderArchive(in,count));
    EXPECT_EQ(count,0);

    in.close();

    std::filesystem::remove("temp_source.txt");
    std::filesystem::remove("original_temp.haf");
    std::filesystem::remove("temp.haf");
}

TEST(CoreLogicTest, CreateArchiveTest){
    std::ofstream file("create_source.txt");
    file<<"Hello";
    file.close();

    OptionStruct opt;
    opt.archive_name_="create.haf";
    opt.file_names_={"create_source.txt"};

    EXPECT_TRUE(CreateArchive(opt));

    std::ifstream in("create.haf",std::ios::binary);
    uint32_t count=0;

    EXPECT_TRUE(ReadHeaderArchive(in,count));
    EXPECT_EQ(count,1);

    in.close();

    std::filesystem::remove("create_source.txt");
    std::filesystem::remove("create.haf");
}

TEST(CoreLogicTest, ListArchiveTest){
    std::ofstream file("list_source.txt");
    file<<"Hello";
    file.close();

    OptionStruct opt;
    opt.archive_name_="list.haf";
    opt.file_names_={"list_source.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    EXPECT_TRUE(ListArchive(opt));

    std::filesystem::remove("list_source.txt");
    std::filesystem::remove("list.haf");
}

TEST(CoreLogicTest, ExtractArchiveTest){
    std::ofstream file("extract_source.txt");
    file<<"Hello";
    file.close();

    OptionStruct opt;
    opt.archive_name_="extract.haf";
    opt.file_names_={"extract_source.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    std::filesystem::remove("extract_source.txt");

    EXPECT_TRUE(ExtractArchive(opt));

    std::ifstream in("extract_source.txt");
    std::string text;
    in>>text;

    EXPECT_EQ(text,"Hello");

    in.close();

    std::filesystem::remove("extract_source.txt");
    std::filesystem::remove("extract.haf");
}

TEST(CoreLogicTest, AppendToArchiveTest){
    std::ofstream file1("append_a.txt");
    file1<<"Hello";
    file1.close();

    std::ofstream file2("append_b.txt");
    file2<<"World";
    file2.close();

    OptionStruct opt;
    opt.archive_name_="append.haf";
    opt.file_names_={"append_a.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    opt.file_names_={"append_b.txt"};

    EXPECT_TRUE(AppendToArchive(opt));

    std::ifstream in("append.haf",std::ios::binary);
    uint32_t count=0;

    EXPECT_TRUE(ReadHeaderArchive(in,count));
    EXPECT_EQ(count,2);

    in.close();

    std::filesystem::remove("append_a.txt");
    std::filesystem::remove("append_b.txt");
    std::filesystem::remove("append.haf");
}

TEST(CoreLogicTest, DeleteFromArchiveTest){
    std::ofstream file1("delete_a.txt");
    file1<<"Hello";
    file1.close();

    std::ofstream file2("delete_b.txt");
    file2<<"World";
    file2.close();

    OptionStruct opt;
    opt.archive_name_="delete.haf";
    opt.file_names_={"delete_a.txt","delete_b.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    opt.file_names_={"delete_a.txt"};

    EXPECT_TRUE(DeleteFromArchive(opt));

    std::ifstream in("delete.haf",std::ios::binary);
    uint32_t count=0;
    File info;

    EXPECT_TRUE(ReadHeaderArchive(in,count));
    EXPECT_EQ(count,1);

    EXPECT_TRUE(ReadInfoFile(in,info));
    EXPECT_EQ(info.name,"delete_b.txt");

    in.close();

    std::filesystem::remove("delete_a.txt");
    std::filesystem::remove("delete_b.txt");
    std::filesystem::remove("delete.haf");
}

TEST(CoreLogicTest, ConcatenateArchivesTest){
    std::ofstream file1("concat_a.txt");
    file1<<"Hello";
    file1.close();

    std::ofstream file2("concat_b.txt");
    file2<<"World";
    file2.close();

    OptionStruct opt;
    opt.archive_name_="first.haf";
    opt.file_names_={"concat_a.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    opt.archive_name_="second.haf";
    opt.file_names_={"concat_b.txt"};

    ASSERT_TRUE(CreateArchive(opt));

    opt.archive_name_="combined.haf";
    opt.file_names_={"first.haf","second.haf"};

    EXPECT_TRUE(ConcatenateArchives(opt));

    std::ifstream in("combined.haf",std::ios::binary);
    uint32_t count=0;

    EXPECT_TRUE(ReadHeaderArchive(in,count));
    EXPECT_EQ(count,2);

    in.close();

    std::filesystem::remove("concat_a.txt");
    std::filesystem::remove("concat_b.txt");
    std::filesystem::remove("first.haf");
    std::filesystem::remove("second.haf");
    std::filesystem::remove("combined.haf");
}
