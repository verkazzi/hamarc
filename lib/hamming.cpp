#include"hamming.h"
#include<vector>
#include<cstdint>

int CountCheckBits(int inform_bits){
    int check_bits=0;
    while((1<<check_bits)<inform_bits+1+check_bits){
        check_bits++;
    }
    return check_bits;
}
int SizeBlock(int inform_bits,int check_bits){
    return inform_bits+check_bits+1;
    
}

bool PlaceForCheck(int i){
    int j=0;
    while((1<<j)<i){
        j++;
    }
    if (i==(1<<j))return true;
    else return false;
}
std::vector<uint8_t> PlaceInformBits(const std::vector<uint8_t> bits,int size_block){
    std::vector<uint8_t>block(size_block,0);
    size_t j=0;
    for(int i=0;i<size_block-1;++i){
        if(!PlaceForCheck(i+1) && j<bits.size()){
            block[i]=bits[j];
            ++j;
        }
    }
    return block;
}
void PlaceCheckBits(std::vector<uint8_t>& block,int size_block){
    for(int i=1;i<size_block;++i){
        if(PlaceForCheck(i)){
            uint8_t p=0;
            for(int j=i;j<size_block;++j){
                if (j&i){
                    p=p^block[j-1];
                }
            }
            block[i-1]=p;
        }
    }
}
void LastBit(std::vector<uint8_t>& block,int size_block){
    uint8_t p=0;
    for(int i=1;i<size_block;++i){
        p=p^block[i-1];
    }
    block[size_block-1]=p;
    
}
int Syndrome(const std::vector<uint8_t>& block,int size_block){
    int s=0; 
    for(int i=1;i<size_block;++i){
        if(PlaceForCheck(i)){
            uint8_t p=0;
            for(int j=i;j<size_block;++j){
                if (j&(i)){
                    p=p^block[j-1];
                }
            }
            if (p!=0) s=s|i;
        }
    }
    return s;
}
bool LastBitCheck(const std::vector<uint8_t>& block,int size_block){
    int last=0;
    for(int i=1;i<size_block;++i){
        last=last^block[i-1];
    }
    if (block[size_block-1]==last) return true;
    return false;

}
void Correct(std::vector<uint8_t>& block,int size_block,int syndrome){
    if(syndrome>0 && syndrome<size_block){
        block[syndrome-1]=1^block[syndrome-1];
    }
}
std::vector<uint8_t> ExtractInformBits(const std::vector<uint8_t> block,int size_block){
    std::vector<uint8_t>inform_block;
    for(int i=1;i<size_block;++i){
        if(!PlaceForCheck(i)){
            inform_block.push_back(block[i-1]);
        }
    }
    return inform_block;
}
std::vector<uint8_t> Encode(const std::vector<uint8_t>& bits){
    int inform_bits= static_cast<int>(bits.size());
    int check_bits=CountCheckBits(inform_bits);
    int size_block=SizeBlock(inform_bits,check_bits);
    std::vector<uint8_t> block= PlaceInformBits(bits,size_block);
    PlaceCheckBits(block,size_block);
    LastBit(block,size_block);
    return block;
}
Status CorrectMistake(std::vector<uint8_t>& block,int size_block){
    int syndrome=Syndrome(block,size_block);
    bool last=LastBitCheck(block,size_block);
    if(syndrome>=size_block) return Status::kDoubleMistakes;
    if(syndrome==0 && last) return Status::kNoMistakes;
    if(syndrome!=0 && !last) {
        Correct(block,size_block,syndrome);
        return Status::kCorrectedMistake;
    }
    if(syndrome==0 && !last) {
        block[size_block-1]^=1;
        return Status::kCorrectedMistake;
    }
    return Status::kDoubleMistakes;
    
}
std::vector<uint8_t> Decode(std::vector<uint8_t> block,int size_block){
    if(CorrectMistake(block,size_block)==Status::kDoubleMistakes){
        return {};
    }
    std::vector<uint8_t>inform_block=ExtractInformBits(block,size_block);
    return inform_block;
}
std::vector<uint8_t> BytesToBits(const std::vector<uint8_t>& bytes){
    std::vector<uint8_t> bits;
    for(int i=0;i<bytes.size();++i){
        for(int j=0;j<8;++j){
            bits.push_back((bytes[i]>>j)&1);
        }
    }return bits;
}
std::vector <uint8_t> BitsToBytes(const std::vector<uint8_t> bits){
    std::vector<uint8_t> bytes((bits.size()+7)/8,0);
    for(int i=0;i<bits.size();++i){
        if (bits[i])bytes[i/8]=bytes[i/8]|static_cast<uint8_t>(1<<(i%8));
    }
    return bytes;   
}
std::vector<uint8_t> EncodeBytes(const std::vector<uint8_t>&arr){
    return BitsToBytes(Encode(BytesToBits(arr)));
}
Status DecodeBytes(const std::vector<uint8_t>& arr,int count_bytes ,std::vector<uint8_t>&result){
    int inform_bits=count_bytes*8;
    int check_bits=CountCheckBits(inform_bits);
    int size_block=SizeBlock(inform_bits,check_bits);
    if (arr.size()!=CountBlockBytes(count_bytes)){
        result.clear();
        return Status::kDoubleMistakes;
    }
    std::vector<uint8_t>block=BytesToBits(arr);
    block.resize(size_block);
    Status status=CorrectMistake(block,size_block);
    if(status==Status::kDoubleMistakes){
        result.clear();
        return status;
    }
    result=BitsToBytes(ExtractInformBits(block,size_block));
    return status;
}
int CountBlockBytes(int count_bytes){
    int inform_bits=count_bytes*8;
    int check_bits=CountCheckBits(inform_bits);
    int size_block=SizeBlock(inform_bits,check_bits);
    return (size_block+7)/8;
}