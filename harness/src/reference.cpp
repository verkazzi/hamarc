#include "reference.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ref {

namespace {

bool PowerOfTwo(int value) {
  if (value <= 0) {
    return false;
  }
  int ones = 0;
  for (int shift = 0; shift < 31; ++shift) {
    if (((value >> shift) & 1) != 0) {
      ++ones;
    }
  }
  return ones == 1;
}

// Ёмкость блока с r контрольными битами: позиций 1..2^r-1 всего 2^r-1, из них
// r заняты контрольными.
int Capacity(int parity_bits) {
  int total = 1;
  for (int step = 0; step < parity_bits; ++step) {
    total *= 2;
  }
  return total - parity_bits - 1;
}

}  // namespace

int CheckBits(int inform_bits) {
  if (inform_bits <= 0) {
    return 0;
  }
  int parity_bits = 0;
  while (Capacity(parity_bits) < inform_bits) {
    ++parity_bits;
  }
  return parity_bits;
}

int BlockSize(int inform_bits) {
  return inform_bits + CheckBits(inform_bits) + 1;
}

int BlockBytes(int data_bytes) {
  const int size = BlockSize(data_bytes * 8);
  return (size + 7) / 8;
}

std::vector<int> ParityPositions(int size) {
  std::vector<int> result;
  for (int position = 1; position < size; ++position) {
    if (PowerOfTwo(position)) {
      result.push_back(position);
    }
  }
  return result;
}

std::vector<int> DataPositions(int size) {
  std::vector<int> result;
  for (int position = 1; position < size; ++position) {
    if (!PowerOfTwo(position)) {
      result.push_back(position);
    }
  }
  return result;
}

Bits ToBits(const Bytes& bytes) {
  Bits bits;
  bits.reserve(bytes.size() * 8);
  for (std::size_t index = 0; index < bytes.size(); ++index) {
    for (int shift = 0; shift < 8; ++shift) {
      bits.push_back(static_cast<unsigned char>((bytes[index] >> shift) & 1));
    }
  }
  return bits;
}

Bytes FromBits(const Bits& bits) {
  Bytes bytes((bits.size() + 7) / 8, 0);
  for (std::size_t index = 0; index < bits.size(); ++index) {
    if (bits[index] != 0) {
      bytes[index / 8] = static_cast<unsigned char>(bytes[index / 8] |
                                                    (1u << (index % 8)));
    }
  }
  return bytes;
}

Bits EncodeBits(const Bits& data_bits) {
  const int inform_bits = static_cast<int>(data_bits.size());
  const int size = BlockSize(inform_bits);
  Bits block(static_cast<std::size_t>(size), 0);

  // Данные раскладываются по своим позициям, и каждый бит данных сразу
  // «рассыпается» по всем контрольным битам, в номер которых он входит
  // (обратный порядок по сравнению с лабой: там сборка, здесь рассылка).
  const std::vector<int> data_positions = DataPositions(size);
  std::vector<unsigned char> parity(static_cast<std::size_t>(size), 0);
  for (std::size_t index = 0; index < data_positions.size(); ++index) {
    if (index >= data_bits.size() || data_bits[index] == 0) {
      continue;
    }
    const int position = data_positions[index];
    block[static_cast<std::size_t>(position - 1)] = 1;
    for (int mask = 1; mask < size; mask *= 2) {
      if ((position & mask) != 0) {
        parity[static_cast<std::size_t>(mask)] ^= 1;
      }
    }
  }
  const std::vector<int> parity_positions = ParityPositions(size);
  for (std::size_t index = 0; index < parity_positions.size(); ++index) {
    const int position = parity_positions[index];
    block[static_cast<std::size_t>(position - 1)] =
        parity[static_cast<std::size_t>(position)];
  }

  unsigned char overall = 0;
  for (int position = 1; position < size; ++position) {
    overall ^= block[static_cast<std::size_t>(position - 1)];
  }
  block[static_cast<std::size_t>(size - 1)] = overall;
  return block;
}

Bytes EncodeBytes(const Bytes& data) {
  return FromBits(EncodeBits(ToBits(data)));
}

Bytes DecodeBytes(const Bytes& encoded, int data_bytes, Status& status) {
  status = Status::kDouble;
  if (static_cast<int>(encoded.size()) != BlockBytes(data_bytes)) {
    return Bytes();
  }
  const int size = BlockSize(data_bytes * 8);
  Bits block = ToBits(encoded);
  block.resize(static_cast<std::size_t>(size));

  int syndrome = 0;
  for (int mask = 1; mask < size; mask *= 2) {
    unsigned char sum = 0;
    for (int position = 1; position < size; ++position) {
      if ((position & mask) != 0) {
        sum ^= block[static_cast<std::size_t>(position - 1)];
      }
    }
    if (sum != 0) {
      syndrome |= mask;
    }
  }
  unsigned char overall = 0;
  for (int index = 0; index < size; ++index) {
    overall ^= block[static_cast<std::size_t>(index)];
  }
  const bool parity_ok = overall == 0;

  if (syndrome >= size) {
    return Bytes();
  }
  if (syndrome != 0 && parity_ok) {
    return Bytes();
  }
  if (syndrome != 0) {
    block[static_cast<std::size_t>(syndrome - 1)] ^= 1;
    status = Status::kCorrected;
  } else if (!parity_ok) {
    block[static_cast<std::size_t>(size - 1)] ^= 1;
    status = Status::kCorrected;
  } else {
    status = Status::kClean;
  }

  Bits data_bits;
  const std::vector<int> positions = DataPositions(size);
  for (std::size_t index = 0; index < positions.size(); ++index) {
    data_bits.push_back(
        block[static_cast<std::size_t>(positions[index] - 1)]);
  }
  return FromBits(data_bits);
}

Bytes EncodedByte(unsigned char value) {
  return EncodeBytes(Bytes(1, value));
}

Bytes EncodedNumber(uint64_t value, int bytes) {
  Bytes result;
  for (int index = 0; index < bytes; ++index) {
    Append(result,
           EncodedByte(static_cast<unsigned char>((value >> (8 * index)) & 0xFF)));
  }
  return result;
}

int FileCountOffset() {
  return 4 * BlockBytes(1);
}

Bytes Header(uint32_t file_count) {
  const std::string magic = "HAF1";
  Bytes result;
  for (std::size_t index = 0; index < magic.size(); ++index) {
    Append(result, EncodedByte(static_cast<unsigned char>(magic[index])));
  }
  Append(result, EncodedNumber(file_count, 4));
  return result;
}

Bytes EncodedData(const Bytes& data, uint32_t block_size) {
  Bytes result;
  std::size_t offset = 0;
  while (offset < data.size()) {
    std::size_t count = data.size() - offset;
    if (count > block_size) {
      count = block_size;
    }
    const Bytes chunk(data.begin() + static_cast<long>(offset),
                      data.begin() + static_cast<long>(offset + count));
    Append(result, EncodeBytes(chunk));
    offset += count;
  }
  return result;
}

Bytes Info(const std::string& name, uint64_t size, uint32_t block_size) {
  Bytes result;
  Append(result, EncodedNumber(name.size(), 2));
  for (std::size_t index = 0; index < name.size(); ++index) {
    Append(result, EncodedByte(static_cast<unsigned char>(name[index])));
  }
  Append(result, EncodedNumber(size, 8));
  Append(result, EncodedNumber(block_size, 2));
  return result;
}

Bytes Entry(const std::string& name, const Bytes& data, uint32_t block_size) {
  Bytes result = Info(name, data.size(), block_size);
  Append(result, EncodedData(data, block_size));
  return result;
}

Bytes Archive(const std::vector<Item>& items, uint32_t block_size) {
  Bytes result = Header(static_cast<uint32_t>(items.size()));
  for (std::size_t index = 0; index < items.size(); ++index) {
    Append(result, Entry(items[index].name, items[index].data, block_size));
  }
  return result;
}

void Append(Bytes& target, const Bytes& tail) {
  target.insert(target.end(), tail.begin(), tail.end());
}

Bytes FromString(const std::string& text) {
  Bytes result;
  for (std::size_t index = 0; index < text.size(); ++index) {
    result.push_back(static_cast<unsigned char>(text[index]));
  }
  return result;
}

std::string ToString(const Bytes& bytes) {
  std::string result;
  for (std::size_t index = 0; index < bytes.size(); ++index) {
    result.push_back(static_cast<char>(bytes[index]));
  }
  return result;
}

}  // namespace ref
