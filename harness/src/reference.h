#pragma once

// Независимая эталонная реализация расширенного кода Хэмминга (SECDED) и
// формата архива .haf в том виде, в каком его реально пишет lib/. Написана
// отдельно от кода лабы и не включает её заголовки: тесты сравнивают байты
// лабы с байтами эталона, а не гоняют round-trip, в котором парный баг кодера
// и декодера гасит сам себя.
//
// Раскладка блока (по позициям 1..size-1, бит позиции p лежит в block[p-1]):
//   p — степень двойки  -> контрольный бит Хэмминга
//   остальные p         -> биты данных в порядке следования
//   block[size-1]       -> общая чётность всех предыдущих бит
// Биты внутри байта идут от младшего к старшему.

#include <cstdint>
#include <string>
#include <vector>

namespace ref {

using Bytes = std::vector<unsigned char>;
using Bits = std::vector<unsigned char>;

enum class Status { kClean, kCorrected, kDouble };

// Минимальное r, при котором в блок из inform_bits+r+1 позиций помещаются все
// контрольные биты. Считается через ёмкость: 2^r - r - 1 информационных бит.
int CheckBits(int inform_bits);
int BlockSize(int inform_bits);
int BlockBytes(int data_bytes);

// Позиции 1..size-1, являющиеся степенями двойки, и все остальные.
std::vector<int> ParityPositions(int size);
std::vector<int> DataPositions(int size);

Bits ToBits(const Bytes& bytes);
Bytes FromBits(const Bits& bits);

Bits EncodeBits(const Bits& data_bits);
Bytes EncodeBytes(const Bytes& data);
Bytes DecodeBytes(const Bytes& encoded, int data_bytes, Status& status);

// Куски формата в том виде, в каком они лежат на диске (уже закодированные).
Bytes EncodedByte(unsigned char value);
Bytes EncodedNumber(uint64_t value, int bytes);
Bytes Header(uint32_t file_count);
Bytes Info(const std::string& name, uint64_t size, uint32_t block_size);
Bytes Entry(const std::string& name, const Bytes& data, uint32_t block_size);
Bytes EncodedData(const Bytes& data, uint32_t block_size);

struct Item {
  std::string name;
  Bytes data;
};

Bytes Archive(const std::vector<Item>& items, uint32_t block_size);

void Append(Bytes& target, const Bytes& tail);
Bytes FromString(const std::string& text);
std::string ToString(const Bytes& bytes);

// Смещение в архиве, по которому лежит поле «число файлов».
int FileCountOffset();

}  // namespace ref
