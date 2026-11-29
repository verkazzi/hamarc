#include"core_logic.h"
#include"storage.h"
#include<filesystem>
#include<iostream>
#include<fstream>

bool IsGoodBlockSize(size_t block_size) {
    return block_size>=1 && block_size<=kMaxBlockSize;
}
int FindName(const OptionStruct& opt,const std::string& name) {
    for (size_t i=0;i<opt.file_names_.size();++i) {
        if (opt.file_names_[i]==name) return static_cast<int>(i);
    }
    return -1;
}

bool AllFound(const std::vector<bool>& found) {
    for (size_t i=0;i<found.size();++i) {
        if (!found[i]) return false;
    }
    return true;
}
bool AddFile(std::ofstream& out,const std::string& path,size_t block_size) {
    std::ifstream file(path,std::ios::binary);
    if (!file) return false;
    File info;
    info.name=std::filesystem::path(path).filename().string();
    info.block_size=static_cast<uint32_t>(block_size);
    file.seekg(0,std::ios::end);
    info.size=file.tellg();
    file.close();
    if (!WriteInfoFile(out, info)) return false;
    return WriteFile(out, path, block_size);
}

bool DeleteToTemp(const OptionStruct& opt,const std::string& temp_name) {
    std::ifstream in(opt.archive_name_,std::ios::binary);
    if (!in)return false;
    uint32_t file_count=0;
    if (!ReadHeaderArchive(in,file_count)) return false;
    std::ofstream out(temp_name,std::ios::binary);
    if (!out)return false;
    if (!WriteHeaderArchive(out,0)) return false;
    std::vector<bool> found(opt.file_names_.size(), false);
    uint32_t new_count=0;

    for (uint32_t i=0;i<file_count;++i) {
        File info;
        if (!ReadInfoFile(in, info)) return false;
        int index=FindName(opt,info.name);
        if (index>=0) {
            found[index]=true;
            if (!NextFile(in,info)) return false;
        } else {
            if (!WriteInfoFile(out,info)) return false;
            if (!CopyFile(in, out,info)) return false;
            ++new_count;
        }
    }
    if (!AllFound(found)) return false;
    return RewriteFileCount(out,new_count);
}

bool CreateArchive(const OptionStruct& opt) {
    if (opt.file_names_.empty()|| !IsGoodBlockSize(opt.data_bytes_)) return false;
    std::ofstream out(opt.archive_name_, std::ios::binary);
    if (!out)return false;
    if (!WriteHeaderArchive(out, opt.file_names_.size())) {
        return false;
    }
    for (size_t i=0;i<opt.file_names_.size();++i) {
        if (!AddFile(out, opt.file_names_[i], opt.data_bytes_)) return false;
    }
    return out.good();
}

bool ListArchive(const OptionStruct& opt) {
    std::ifstream in(opt.archive_name_, std::ios::binary);
    if (!in) return false;
    uint32_t file_count=0;
    if (!ReadHeaderArchive(in, file_count)) return false;
    for (uint32_t i=0; i<file_count;++i) {
        File info;
        if (!ReadInfoFile(in,info)) return false;
        std::cout<<info.name<<" "<<info.size<<" bytes\n";
        if (!NextFile(in,info)) return false;
    }
    return true;
}

bool ExtractArchive(const OptionStruct& opt) {
    std::ifstream in(opt.archive_name_, std::ios::binary);
    if (!in) return false;
    uint32_t file_count=0;
    if (!ReadHeaderArchive(in, file_count)) return false;
    std::vector<bool> found(opt.file_names_.size(), false);
    for (uint32_t i=0; i<file_count;++i) {
        File info;
        if (!ReadInfoFile(in,info)) return false;
        int index=FindName(opt,info.name);
        if (!opt.file_names_.empty() && index<0) {
            if (!NextFile(in,info)) return false;
            continue;
        }
        if (index>=0) found[index]=true;
        std::ofstream out(info.name, std::ios::binary);
        if (!out) return false;
        if (!ExtractFile(in, out,info)) return false;
    }
    return AllFound(found);
}

bool AppendToArchive(const OptionStruct& opt) {
    if (opt.file_names_.empty()||!IsGoodBlockSize(opt.data_bytes_)) return false;
    std::ifstream in(opt.archive_name_,std::ios::binary);
    if (!in) return false;
    uint32_t file_count=0;
    if (!ReadHeaderArchive(in,file_count)) return false;
    in.close();
    for (size_t i=0;i<opt.file_names_.size();++i) {
        std::ifstream check(opt.file_names_[i], std::ios::binary);
        if (!check) return false;
    }
    std::ofstream out(opt.archive_name_,std::ios::in|std::ios::out|std::ios::binary);
    if (!out) return false;
    out.seekp(0,std::ios::end);
    for (size_t i=0;i<opt.file_names_.size();++i) {
        if (!AddFile(out, opt.file_names_[i],opt.data_bytes_)) return false;
    }
    return RewriteFileCount(out,file_count + static_cast<uint32_t>(opt.file_names_.size()));
}

bool DeleteFromArchive(const OptionStruct& opt) {
    if (opt.file_names_.empty()) return false;
    std::string temp_name=opt.archive_name_ + ".tmp";
    if (!DeleteToTemp(opt,temp_name)) {
        std::filesystem::remove(temp_name);
        return false;
    }
    std::filesystem::remove(opt.archive_name_);
    std::filesystem::rename(temp_name,opt.archive_name_);
    return true;
}

bool ConcatenateArchives(const OptionStruct& opt) {
    if (opt.file_names_.empty()) return false;
    uint32_t total_count=0;
    for (size_t i=0;i<opt.file_names_.size();++i) {
        if (opt.file_names_[i]==opt.archive_name_) return false;
        std::ifstream in(opt.file_names_[i],std::ios::binary);
        if(!in) return false;
        uint32_t count=0;
        if(!ReadHeaderArchive(in,count)) return false;
        total_count+=count;
    }
    std::ofstream out(opt.archive_name_,std::ios::binary);
    if(!out) return false;
    if(!WriteHeaderArchive(out,total_count)) return false;

    for(size_t i=0;i<opt.file_names_.size();++i) {
        std::ifstream in(opt.file_names_[i],std::ios::binary);
        uint32_t count=0;
        if (!ReadHeaderArchive(in,count)) return false;
        if(!CopyRest(in, out))return false;
    }
    return out.good();
}
