#pragma once

#include<cstdint>
#include<cstddef>
#include<string>
#include<vector>
const size_t kMaxBlockSize=4096;
struct File{
    std::string name;
    uint64_t size=0;
    uint32_t block_size=8;
};
bool WriteNumber(std::ofstream& out,uint64_t value,int bytes);

bool ReadNumber(std::ifstream& in,uint64_t& value,int bytes);

bool WriteHeaderArchive(std::ofstream& out,uint32_t file_count);

bool ReadHeaderArchive(std::ifstream& in,uint32_t& file_count);

bool RewriteFileCount(std::ofstream& out,uint32_t file_count);

bool WriteInfoFile(std::ofstream& out,const File& info);

bool ReadInfoFile(std::ifstream& in,File& info);

bool WriteFile(std::ofstream& out,const std::string& path,size_t block_size);

bool ExtractFile(std::ifstream& in,std::ofstream& out,const File& info);

bool NextFile(std::ifstream& in,const File& info);

bool CopyFile(std::ifstream&in,std::ofstream& out,const File& info);

bool CopyRest(std::ifstream& in,std::ofstream& out);
