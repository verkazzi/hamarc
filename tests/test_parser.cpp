
#include <gtest/gtest.h>
#include "parser.h"

TEST(ParserTest, LongOptionsTest){
    OptionStruct opt;

    char create[]="--create";
    char list[]="--list";
    char extract[]="--extract";
    char append[]="--append";
    char del[]="--delete";
    char concat[]="--concatenate";

    LongOptions(create,opt);
    LongOptions(list,opt);
    LongOptions(extract,opt);
    LongOptions(append,opt);
    LongOptions(del,opt);
    LongOptions(concat,opt);

    EXPECT_TRUE(opt.is_create_);
    EXPECT_TRUE(opt.is_list_);
    EXPECT_TRUE(opt.is_extract_);
    EXPECT_TRUE(opt.is_append_);
    EXPECT_TRUE(opt.is_delete_);
    EXPECT_TRUE(opt.is_concatenate_);
}

TEST(ParserTest, ShortOptionsTest){
    OptionStruct opt;

    ShortOptions('c',opt);
    ShortOptions('l',opt);
    ShortOptions('x',opt);
    ShortOptions('a',opt);
    ShortOptions('d',opt);
    ShortOptions('A',opt);

    EXPECT_TRUE(opt.is_create_);
    EXPECT_TRUE(opt.is_list_);
    EXPECT_TRUE(opt.is_extract_);
    EXPECT_TRUE(opt.is_append_);
    EXPECT_TRUE(opt.is_delete_);
    EXPECT_TRUE(opt.is_concatenate_);
}

TEST(ParserTest, OptionsTest){
    OptionStruct opt;

    char a[]="hamarc";
    char b[]="-c";
    char c[]="-f";
    char d[]="archive.haf";
    char e[]="cat.txt";

    char* argv[]={a,b,c,d,e};

    EXPECT_TRUE(Options(5,argv,opt));

    EXPECT_TRUE(opt.is_create_);
    EXPECT_TRUE(opt.is_file_);
    EXPECT_EQ(opt.archive_name_,"archive.haf");

    ASSERT_EQ(opt.file_names_.size(),1);
    EXPECT_EQ(opt.file_names_[0],"cat.txt");
}
