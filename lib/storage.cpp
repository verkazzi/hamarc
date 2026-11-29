#include"storage.h"
#include"hamming.h"
#include<vector>
#include<fstream>
#include<cstdint>
#include<ios>
#include<cstddef>
const char kSigna[4]={'H','A','F','1'};

bool WriteByte(std::ofstream& out,uint8_t byte){
    std::vector<uint8_t> data(1,byte);
    std::vector<uint8_t> encoded=EncodeBytes(data);
    out.write(reinterpret_cast<const char*>(encoded.data()),encoded.size());
    return out.good();
}
bool ReadByte(std::ifstream& in,uint8_t& byte){
    std::vector<uint8_t> encoded(CountBlockBytes(1));
    in.read(reinterpret_cast<char*>(encoded.data()),encoded.size());
    if(static_cast<size_t>(in.gcount())!=encoded.size()) return false;
    std::vector<uint8_t> decoded;
    if(DecodeBytes(encoded,1,decoded)==Status::kDoubleMistakes) return false;
    byte=decoded[0];
    return true;
}
bool WriteNumber(std::ofstream& out,uint64_t value,int bytes){
    for(int i=0;i<bytes;++i){
        uint8_t byte=static_cast<uint8_t>((value>>(8*i))%256);
        if(!WriteByte(out,byte)) return false;
    }
    return true;
}
bool ReadNumber(std::ifstream& in,uint64_t& value,int bytes){
    value=0;
    for(int i=0;i<bytes;++i){
        uint8_t byte=0;
        if(!ReadByte(in,byte)) return false;
        uint64_t part=byte;
        value=value|(part<<(8*i));
    }
    return true;
}
bool WriteHeaderArchive(std::ofstream& out,uint32_t file_count){
    for(int i=0;i<4;++i){
        if(!WriteByte(out,static_cast<uint8_t>(kSigna[i]))) return false;
    }
    return WriteNumber(out,file_count,4);
}
bool ReadHeaderArchive(std::ifstream& in,uint32_t& file_count){
    for(int i=0;i<4;++i){
        uint8_t byte=0;
        if(!ReadByte(in,byte)) return false;
        if(byte!=static_cast<uint8_t>(kSigna[i])) return false;
    }
    uint64_t count=0;
    if(!ReadNumber(in,count,4)) return false;
    file_count=static_cast<uint32_t>(count);
    return true;
}
bool RewriteFileCount(std::ofstream& out,uint32_t file_count){
    out.seekp(4*CountBlockBytes(1),std::ios::beg);
    return WriteNumber(out,file_count,4);
}
bool WriteInfoFile(std::ofstream& out,const File& info){
    if(info.name.empty()||info.name.size()>65535) return false;
    if(!WriteNumber(out,info.name.size(),2)) return false;
    for(size_t i=0;i<info.name.size();++i){
        if(!WriteByte(out,static_cast<uint8_t>(info.name[i]))) return false;
    }
    if(!WriteNumber(out,info.size,8)) return false;
    return WriteNumber(out,info.block_size,2);
}
bool ReadInfoFile(std::ifstream& in,File& info){
    uint64_t name_size=0;
    if(!ReadNumber(in,name_size,2)) return false;
    if(name_size==0) return false;
    info.name.clear();
    for(uint64_t i=0;i<name_size;++i){
        uint8_t byte=0;
        if(!ReadByte(in,byte)) return false;
        info.name.push_back(static_cast<char>(byte));
    }
    if(!ReadNumber(in,info.size,8)) return false;
    uint64_t block_size=0;
    if(!ReadNumber(in,block_size,2)) return false;
    if(block_size==0||block_size>kMaxBlockSize) return false;
    info.block_size=static_cast<uint32_t>(block_size);
    return true;
}

size_t NextBlockSize(uint64_t bytes_ost,size_t block_size){
    if(bytes_ost<block_size) return static_cast<size_t>(bytes_ost);
    return block_size;
}

bool WriteFile(std::ofstream& out,const std::string& path,size_t block_size){
    std::ifstream file(path,std::ios::binary);
    if(!file) return false;
    std::vector<uint8_t> buffer(block_size);
    while(true){
        file.read(reinterpret_cast<char*>(buffer.data()),block_size);
        size_t count=static_cast<size_t>(file.gcount());
        if(count==0) break;
        std::vector<uint8_t> block(buffer.begin(),buffer.begin()+count);
        std::vector<uint8_t> encoded=EncodeBytes(block);
        out.write(reinterpret_cast<const char*>(encoded.data()),encoded.size());
        if(!out.good()) return false;
    }
    return file.eof();
}
bool ExtractFile(std::ifstream& in,std::ofstream& out,const File& info){
    uint64_t bytes_ost=info.size;
    while(bytes_ost>0){
        size_t count=NextBlockSize(bytes_ost,info.block_size);
        int encoded_size=CountBlockBytes(static_cast<int>(count));
        std::vector<uint8_t> encoded(encoded_size);
        in.read(reinterpret_cast<char*>(encoded.data()),encoded_size);
        if(in.gcount()!=encoded_size) return false;
        std::vector<uint8_t> decoded;
        Status status=DecodeBytes(encoded,static_cast<int>(count),decoded);
        if(status==Status::kDoubleMistakes) return false;
        out.write(reinterpret_cast<const char*>(decoded.data()),decoded.size());
        bytes_ost-=count;
    }
    return true;
}
bool NextFile(std::ifstream& in,const File& info){
    uint64_t bytes_ost=info.size;
    while(bytes_ost>0){
        size_t count=NextBlockSize(bytes_ost,info.block_size);
        int encoded_size=CountBlockBytes(static_cast<int>(count));
        in.seekg(encoded_size,std::ios::cur);
        if(!in.good()) return false;
        bytes_ost-=count;
    }
    return true;
}
bool CopyFile(std::ifstream& in,std::ofstream& out,const File& info){
    uint64_t bytes_ost=info.size;
    while(bytes_ost>0){
        size_t count=NextBlockSize(bytes_ost,info.block_size);
        int encoded_size=CountBlockBytes(static_cast<int>(count));
        std::vector<uint8_t> buffer(encoded_size);
        in.read(reinterpret_cast<char*>(buffer.data()),encoded_size);
        if(in.gcount()!=encoded_size) return false;
        out.write(reinterpret_cast<const char*>(buffer.data()),encoded_size);
        bytes_ost-=count;
    }
    return true;
}
bool CopyRest(std::ifstream& in,std::ofstream& out){
    std::vector<char> buffer(65536);
    while(true){
        in.read(buffer.data(),buffer.size());
        size_t count=static_cast<size_t>(in.gcount());
        if(count==0) break;
        out.write(buffer.data(),count);
    }
    return true;
}
