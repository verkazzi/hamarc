#pragma once

#include<string>
#include<vector>
struct OptionStruct{
    bool is_create_=false;
    bool is_file_=false;
    bool is_list_=false;
    bool is_extract_=false;
	bool is_append_=false;
	bool is_delete_=false;
	bool is_concatenate_=false;
    std::string archive_name_;
    std::vector<std::string> file_names_;
    size_t data_bytes_=8;
    };

void LongOptions(char* arg,OptionStruct& opt);
void ShortOptions(char arg,OptionStruct& opt);
bool Options(int argc,char** argv,OptionStruct& opt);