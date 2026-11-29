#pragma once

#include<cstdint>
#include<vector>

enum class Status{
    kNoMistakes,
    kCorrectedMistake,
    kDoubleMistakes,
};

int CountCheckBits(int inform_bits);

int SizeBlock(int inform_bits,int check_bits);

bool PlaceForCheck(int i);

std::vector<uint8_t> PlaceInformBits(const std::vector<uint8_t> bits,int size_block);

void PlaceCheckBits(std::vector<uint8_t>& block,int size_block);

void LastBit(std::vector<uint8_t>& block,int size_block);

int Syndrome(const std::vector<uint8_t>& block,int size_block);

bool LastBitCheck(const std::vector<uint8_t>& block,int size_block);

void Correct(std::vector<uint8_t>& block,int size_block,int syndrome);

std::vector<uint8_t> ExtractInformBits(const std::vector<uint8_t> block,int size_block);

std::vector<uint8_t> Encode(const std::vector<uint8_t>& bits);

Status CorrectMistake(std::vector<uint8_t>& block,int size_block);

std::vector<uint8_t> Decode(const std::vector<uint8_t> block,int size_block);

std::vector<uint8_t> BytesToBits(const std::vector<uint8_t>& bytes);

std::vector <uint8_t> BitsToBytes(const std::vector<uint8_t> bits);
    
std::vector<uint8_t> EncodeBytes(const std::vector<uint8_t>&arr);
    
Status DecodeBytes(const std::vector<uint8_t>& arr,int count_bytes ,std::vector<uint8_t>&result);
    
int CountBlockBytes(int count_bytes);