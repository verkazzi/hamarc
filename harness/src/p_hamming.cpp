// Слой 0: внутренние функции lib/hamming.cpp по одной.
// Файл лабы подключается в тестовую единицу трансляции целиком — так видны и
// помощники без объявления в заголовке, и внутренние константы. Из-за этого
// программа не линкует hamming.cpp ещё раз (иначе дублирующиеся символы) и на
// каждый файл лабы заведена своя программа.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "hamming.cpp"  // NOLINT

namespace {

using Bits = std::vector<uint8_t>;

// Независимое определение степени двойки: ровно один установленный бит.
bool OneBitSet(int value) {
  if (value <= 0) {
    return false;
  }
  int ones = 0;
  for (int shift = 0; shift < 31; ++shift) {
    ones += (value >> shift) & 1;
  }
  return ones == 1;
}

// Руками посчитанная таблица: CountCheckBits(n) для n = 0..32.
const int kCheckBitsTable[] = {0, 2, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4,
                               5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
                               5, 5, 5, 6, 6, 6, 6, 6, 6};

Bits ToVector(const ref::Bits& bits) {
  return Bits(bits.begin(), bits.end());
}

ref::Bytes ToBytes(const Bits& bits) {
  return ref::Bytes(bits.begin(), bits.end());
}

// Чистый блок лабы для payload из data_bytes байт.
Bits CleanBlock(const ref::Bytes& data) {
  return ToVector(ref::EncodeBits(ref::ToBits(data)));
}

}  // namespace

// --- CountCheckBits -------------------------------------------------------

TEST(L0Hamming_CountCheckBits, HandTable) {
  for (int inform_bits = 0; inform_bits <= 32; ++inform_bits) {
    EXPECT_EQ(CountCheckBits(inform_bits), kCheckBitsTable[inform_bits])
        << "функция CountCheckBits(" << inform_bits << "): контрольных бит должно"
           " быть ровно столько, чтобы 2^r >= "
        << inform_bits << " + 1 + r";
  }
}

TEST(L0Hamming_CountCheckBits, EveryValueUpToBlockLimit) {
  const std::vector<uint64_t> points = support::Pick(4097, 4097, 64);
  for (std::size_t index = 0; index < points.size(); ++index) {
    const int inform_bits = static_cast<int>(points[index]);
    ASSERT_EQ(CountCheckBits(inform_bits), ref::CheckBits(inform_bits))
        << "функция CountCheckBits(" << inform_bits << ") вернула "
        << CountCheckBits(inform_bits) << ", ожидалось "
        << ref::CheckBits(inform_bits);
  }
}

TEST(L0Hamming_CountCheckBits, IsMinimalAndSufficient) {
  for (int inform_bits = 1; inform_bits <= 512; ++inform_bits) {
    const int check_bits = CountCheckBits(inform_bits);
    ASSERT_GE((1 << check_bits), inform_bits + 1 + check_bits)
        << "функция CountCheckBits(" << inform_bits << ") = " << check_bits
        << ": контрольных бит не хватает, 2^r < n + 1 + r";
    ASSERT_LT((1 << (check_bits - 1)), inform_bits + check_bits)
        << "функция CountCheckBits(" << inform_bits << ") = " << check_bits
        << ": это не минимальное r, хватило бы " << (check_bits - 1);
  }
}

TEST(L0Hamming_CountCheckBits, ParityPositionsFillExactly) {
  // Число позиций-степеней двойки в 1..size-1 обязано равняться r, иначе
  // биты данных не помещаются.
  for (int data_bytes = 1; data_bytes <= 64; ++data_bytes) {
    const int inform_bits = data_bytes * 8;
    const int check_bits = CountCheckBits(inform_bits);
    const int size = SizeBlock(inform_bits, check_bits);
    int powers = 0;
    for (int position = 1; position < size; ++position) {
      powers += OneBitSet(position) ? 1 : 0;
    }
    ASSERT_EQ(powers, check_bits)
        << "функции CountCheckBits/SizeBlock при " << data_bytes
        << " байт(ах) данных: в блоке из " << size << " позиций степеней двойки "
        << powers << ", а контрольных бит заявлено " << check_bits;
  }
}

// --- SizeBlock ------------------------------------------------------------

TEST(L0Hamming_SizeBlock, HandValues) {
  EXPECT_EQ(SizeBlock(4, 3), 8) << "функция SizeBlock(4,3) = 4+3+1";
  EXPECT_EQ(SizeBlock(8, 4), 13) << "функция SizeBlock(8,4) = 8+4+1";
  EXPECT_EQ(SizeBlock(0, 0), 1)
      << "функция SizeBlock(0,0): пустой блок это один бит общей чётности";
  EXPECT_EQ(SizeBlock(64, 7), 72) << "функция SizeBlock(64,7) = 64+7+1";
}

TEST(L0Hamming_SizeBlock, SumOfArgumentsPlusOne) {
  for (int inform_bits = 0; inform_bits <= 256; inform_bits += 7) {
    for (int check_bits = 0; check_bits <= 12; ++check_bits) {
      ASSERT_EQ(SizeBlock(inform_bits, check_bits), inform_bits + check_bits + 1)
          << "функция SizeBlock(" << inform_bits << "," << check_bits
          << "): размер блока это сумма аргументов плюс бит общей чётности";
    }
  }
}

// --- PlaceForCheck --------------------------------------------------------

TEST(L0Hamming_PlaceForCheck, EveryValueUpToBlockLimit) {
  for (int value = 0; value <= 4100; ++value) {
    ASSERT_EQ(PlaceForCheck(value), OneBitSet(value))
        << "функция PlaceForCheck(" << value << ") вернула "
        << (PlaceForCheck(value) ? "true" : "false") << ", ожидалось "
        << (OneBitSet(value) ? "true" : "false")
        << " (контрольные биты стоят на позициях-степенях двойки)";
  }
}

TEST(L0Hamming_PlaceForCheck, PowersAndNeighbours) {
  for (int shift = 0; shift < 30; ++shift) {
    const int value = 1 << shift;
    ASSERT_TRUE(PlaceForCheck(value))
        << "функция PlaceForCheck(2^" << shift << ") вернула false";
    if (value > 2) {
      ASSERT_FALSE(PlaceForCheck(value + 1))
          << "функция PlaceForCheck(2^" << shift << " + 1) вернула true";
      ASSERT_FALSE(PlaceForCheck(value - 1))
          << "функция PlaceForCheck(2^" << shift << " - 1) вернула true";
    }
  }
  EXPECT_FALSE(PlaceForCheck(0))
      << "функция PlaceForCheck(0) вернула true: позиции нумеруются с единицы";
}

// --- PlaceInformBits ------------------------------------------------------

TEST(L0Hamming_PlaceInformBits, DataGoesToNonPowerPositions) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const int inform_bits = data_bytes * 8;
    const int size = SizeBlock(inform_bits, CountCheckBits(inform_bits));
    const ref::Bytes data = support::Pattern(data_bytes, 7);
    const Bits bits = ToVector(ref::ToBits(data));
    const Bits block = PlaceInformBits(bits, size);

    ASSERT_EQ(static_cast<int>(block.size()), size)
        << "функция PlaceInformBits: длина блока " << block.size()
        << ", ожидалось " << size;
    const std::vector<int> positions = ref::DataPositions(size);
    for (std::size_t index = 0; index < positions.size(); ++index) {
      const uint8_t expected = index < bits.size() ? bits[index] : 0;
      ASSERT_EQ(block[static_cast<std::size_t>(positions[index] - 1)], expected)
          << "функция PlaceInformBits при " << data_bytes
          << " байт(ах): бит данных " << index << " должен лежать в позиции "
          << positions[index];
    }
    for (int position = 1; position < size; ++position) {
      if (!OneBitSet(position)) {
        continue;
      }
      ASSERT_EQ(block[static_cast<std::size_t>(position - 1)], 0)
          << "функция PlaceInformBits: позиция " << position
          << " контрольная, туда данные класть нельзя";
    }
    ASSERT_EQ(block[static_cast<std::size_t>(size - 1)], 0)
        << "функция PlaceInformBits: последняя позиция блока — общая чётность,"
           " PlaceInformBits её не трогает";
  }
}

TEST(L0Hamming_PlaceInformBits, LastDataPositionIsFilled) {
  // Позиция size-1 — последняя позиция данных. Классический баг: цикл
  // останавливается на шаг раньше, и последний бит данных теряется.
  const int size = 13;
  Bits bits(8, 1);
  const Bits block = PlaceInformBits(bits, size);
  const std::vector<int> positions = ref::DataPositions(size);
  ASSERT_EQ(positions.back(), size - 1);
  EXPECT_EQ(block[static_cast<std::size_t>(size - 2)], 1)
      << "функция PlaceInformBits: последняя позиция данных (" << (size - 1)
      << ") осталась пустой — цикл обрывается на шаг раньше";
}

TEST(L0Hamming_PlaceInformBits, ShortInputLeavesZeros) {
  const Bits bits = {1, 1};
  const Bits block = PlaceInformBits(bits, 13);
  const std::vector<int> positions = ref::DataPositions(13);
  EXPECT_EQ(block[static_cast<std::size_t>(positions[0] - 1)], 1)
      << "функция PlaceInformBits: первый бит данных не на месте";
  EXPECT_EQ(block[static_cast<std::size_t>(positions[1] - 1)], 1)
      << "функция PlaceInformBits: второй бит данных не на месте";
  for (std::size_t index = 2; index < positions.size(); ++index) {
    ASSERT_EQ(block[static_cast<std::size_t>(positions[index] - 1)], 0)
        << "функция PlaceInformBits: бит данных " << index
        << " взялся из ниоткуда, на входе было всего 2 бита";
  }
}

TEST(L0Hamming_PlaceInformBits, ExtraInputIsIgnored) {
  const Bits bits(100, 1);
  const Bits block = PlaceInformBits(bits, 13);
  EXPECT_EQ(static_cast<int>(block.size()), 13)
      << "функция PlaceInformBits: лишние биты на входе не должны удлинять блок";
}

// --- PlaceCheckBits -------------------------------------------------------

TEST(L0Hamming_PlaceCheckBits, EachParityCoversItsPositions) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const int inform_bits = data_bytes * 8;
    const int size = SizeBlock(inform_bits, CountCheckBits(inform_bits));
    const ref::Bytes data = support::Pattern(data_bytes, 11);
    Bits block = PlaceInformBits(ToVector(ref::ToBits(data)), size);
    const Bits before = block;
    PlaceCheckBits(block, size);

    const std::vector<int> parity = ref::ParityPositions(size);
    for (std::size_t index = 0; index < parity.size(); ++index) {
      const int mask = parity[index];
      uint8_t expected = 0;
      for (int position = 1; position < size; ++position) {
        if ((position & mask) != 0 && !OneBitSet(position)) {
          expected ^= before[static_cast<std::size_t>(position - 1)];
        }
      }
      ASSERT_EQ(block[static_cast<std::size_t>(mask - 1)], expected)
          << "функция PlaceCheckBits при " << data_bytes
          << " байт(ах): контрольный бит позиции " << mask
          << " должен быть XOR всех бит данных, в номере позиции которых есть бит "
          << mask;
    }
  }
}

TEST(L0Hamming_PlaceCheckBits, DataBitsStayUntouched) {
  const int size = 39;
  Bits block = PlaceInformBits(ToVector(ref::ToBits(support::Pattern(4, 3))), size);
  const Bits before = block;
  PlaceCheckBits(block, size);
  const std::vector<int> positions = ref::DataPositions(size);
  for (std::size_t index = 0; index < positions.size(); ++index) {
    const std::size_t at = static_cast<std::size_t>(positions[index] - 1);
    ASSERT_EQ(block[at], before[at])
        << "функция PlaceCheckBits: переписала бит данных в позиции "
        << positions[index];
  }
  EXPECT_EQ(block[static_cast<std::size_t>(size - 1)],
            before[static_cast<std::size_t>(size - 1)])
      << "функция PlaceCheckBits: тронула последний бит (общую чётность), это"
         " дело LastBit";
}

TEST(L0Hamming_PlaceCheckBits, HandCountedBlock) {
  Bits block = {0, 0, 1, 0, 0, 1, 1, 0};
  const Bits expected = {0, 1, 1, 0, 0, 1, 1, 0};
  PlaceCheckBits(block, 8);
  EXPECT_TRUE(support::BlockEqual(ref::Bits(block.begin(), block.end()),
                                  ref::Bits(expected.begin(), expected.end()), 8))
      << "функция PlaceCheckBits на руками посчитанном блоке размера 8";
}

// --- LastBit --------------------------------------------------------------

TEST(L0Hamming_LastBit, EqualsParityOfEverythingBefore) {
  for (int size = 1; size <= 72; ++size) {
    Bits block = ToVector(ref::ToBits(support::Pattern(16, 5)));
    block.resize(static_cast<std::size_t>(size));
    uint8_t expected = 0;
    for (int position = 1; position < size; ++position) {
      expected ^= block[static_cast<std::size_t>(position - 1)];
    }
    const Bits before = block;
    LastBit(block, size);
    ASSERT_EQ(block[static_cast<std::size_t>(size - 1)], expected)
        << "функция LastBit при size_block=" << size
        << ": последний бит это XOR всех предыдущих";
    for (int index = 0; index + 1 < size; ++index) {
      ASSERT_EQ(block[static_cast<std::size_t>(index)],
                before[static_cast<std::size_t>(index)])
          << "функция LastBit: тронула бит " << index << " при size_block="
          << size;
    }
  }
}

TEST(L0Hamming_LastBit, MakesTotalNumberOfOnesEven) {
  Bits block = ToVector(ref::ToBits(support::Pattern(8, 9)));
  const int size = static_cast<int>(block.size());
  LastBit(block, size);
  int ones = 0;
  for (int index = 0; index < size; ++index) {
    ones += block[static_cast<std::size_t>(index)] != 0 ? 1 : 0;
  }
  EXPECT_EQ(ones % 2, 0)
      << "функция LastBit: после неё число единиц в блоке обязано быть чётным,"
         " на этом держится обнаружение двойной ошибки";
}

// --- Syndrome -------------------------------------------------------------

TEST(L0Hamming_Syndrome, ZeroOnCleanBlock) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 13);
    const Bits block = CleanBlock(data);
    const int size = static_cast<int>(block.size());
    ASSERT_EQ(Syndrome(block, size), 0)
        << "функция Syndrome: на целом блоке из " << data_bytes
        << " байт(ов) данных синдром обязан быть нулевым, получено "
        << Syndrome(block, size);
  }
}

TEST(L0Hamming_Syndrome, EqualsPositionOfSingleError) {
  for (int data_bytes = 1; data_bytes <= 4; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 17);
    const Bits clean = CleanBlock(data);
    const int size = static_cast<int>(clean.size());
    const std::vector<uint64_t> points =
        support::Sweep(static_cast<uint64_t>(size), 12);
    for (std::size_t point = 0; point < points.size(); ++point) {
      const int position = static_cast<int>(points[point]) + 1;
      if (position >= size) {
        continue;  // последний бит в синдром не входит
      }
      Bits block = clean;
      block[static_cast<std::size_t>(position - 1)] ^= 1;
      ASSERT_EQ(Syndrome(block, size), position)
          << "функция Syndrome: одиночная ошибка в позиции " << position
          << " (" << support::PositionRole(position, size) << ", size_block="
          << size << ") должна дать синдром " << position << ", получено "
          << Syndrome(block, size);
    }
  }
}

TEST(L0Hamming_Syndrome, IgnoresTheOverallParityBit) {
  const Bits clean = CleanBlock(support::Pattern(1, 19));
  const int size = static_cast<int>(clean.size());
  Bits block = clean;
  block[static_cast<std::size_t>(size - 1)] ^= 1;
  EXPECT_EQ(Syndrome(block, size), 0)
      << "функция Syndrome: последний бит блока — общая чётность, в синдром"
         " Хэмминга он не входит";
}

// --- LastBitCheck ---------------------------------------------------------

TEST(L0Hamming_LastBitCheck, TrueOnCleanBlock) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const Bits block = CleanBlock(support::Pattern(data_bytes, 23));
    ASSERT_TRUE(LastBitCheck(block, static_cast<int>(block.size())))
        << "функция LastBitCheck: на целом блоке из " << data_bytes
        << " байт(ов) вернула false";
  }
}

TEST(L0Hamming_LastBitCheck, FalseAfterAnySingleFlip) {
  const Bits clean = CleanBlock(support::Pattern(4, 29));
  const int size = static_cast<int>(clean.size());
  for (int position = 1; position <= size; ++position) {
    Bits block = clean;
    block[static_cast<std::size_t>(position - 1)] ^= 1;
    ASSERT_FALSE(LastBitCheck(block, size))
        << "функция LastBitCheck: после переворота бита в позиции " << position
        << " (" << support::PositionRole(position, size)
        << ") общая чётность обязана не сойтись";
  }
}

TEST(L0Hamming_LastBitCheck, TrueAfterTwoFlips) {
  const Bits clean = CleanBlock(support::Pattern(2, 31));
  const int size = static_cast<int>(clean.size());
  Bits block = clean;
  block[0] ^= 1;
  block[3] ^= 1;
  EXPECT_TRUE(LastBitCheck(block, size))
      << "функция LastBitCheck: две ошибки не меняют общую чётность, она обязана"
         " сойтись — на этом и держится обнаружение двойной ошибки";
}

// --- Correct --------------------------------------------------------------

TEST(L0Hamming_Correct, FlipsExactlyThePositionOfSyndrome) {
  const Bits clean = CleanBlock(support::Pattern(4, 37));
  const int size = static_cast<int>(clean.size());
  for (int syndrome = 1; syndrome < size; ++syndrome) {
    Bits block = clean;
    Correct(block, size, syndrome);
    for (int index = 0; index < size; ++index) {
      const uint8_t expected = index == syndrome - 1
                                   ? static_cast<uint8_t>(
                                         clean[static_cast<std::size_t>(index)] ^ 1)
                                   : clean[static_cast<std::size_t>(index)];
      ASSERT_EQ(block[static_cast<std::size_t>(index)], expected)
          << "функция Correct(block," << size << "," << syndrome
          << "): должна перевернуть ровно бит позиции " << syndrome
          << " (индекс " << (syndrome - 1) << "), а изменился индекс " << index;
    }
  }
}

TEST(L0Hamming_Correct, DoesNothingOutsideTheBlock) {
  const Bits clean = CleanBlock(support::Pattern(2, 41));
  const int size = static_cast<int>(clean.size());
  Bits block = clean;
  Correct(block, size, 0);
  EXPECT_EQ(block, clean)
      << "функция Correct: синдром 0 означает «ошибки нет», блок менять нельзя";
  Correct(block, size, size);
  EXPECT_EQ(block, clean)
      << "функция Correct: синдром " << size
      << " указывает за пределы блока, это двойная ошибка, править нечего";
  Correct(block, size, size + 5);
  EXPECT_EQ(block, clean)
      << "функция Correct: синдром больше размера блока — выхода за границы"
         " буфера быть не должно";
}

// --- ExtractInformBits ----------------------------------------------------

TEST(L0Hamming_ExtractInformBits, ReadsDataPositionsInOrder) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const int inform_bits = data_bytes * 8;
    const int size = SizeBlock(inform_bits, CountCheckBits(inform_bits));
    const ref::Bytes data = support::Pattern(data_bytes, 43);
    const Bits expected = ToVector(ref::ToBits(data));
    const Bits block = CleanBlock(data);
    const Bits actual = ExtractInformBits(block, size);

    const std::vector<int> positions = ref::DataPositions(size);
    ASSERT_EQ(actual.size(), positions.size())
        << "функция ExtractInformBits при " << data_bytes
        << " байт(ах): должна вернуть " << positions.size()
        << " бит(а) — все позиции, кроме степеней двойки и последней";
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ASSERT_EQ(actual[index], expected[index])
          << "функция ExtractInformBits: бит данных " << index
          << " взят не из позиции " << positions[index];
    }
  }
}

TEST(L0Hamming_ExtractInformBits, SkipsParityAndOverallBits) {
  const int size = 13;
  Bits block(static_cast<std::size_t>(size), 0);
  for (int position = 1; position < size; ++position) {
    if (OneBitSet(position)) {
      block[static_cast<std::size_t>(position - 1)] = 1;
    }
  }
  block[static_cast<std::size_t>(size - 1)] = 1;
  const Bits actual = ExtractInformBits(block, size);
  for (std::size_t index = 0; index < actual.size(); ++index) {
    ASSERT_EQ(actual[index], 0)
        << "функция ExtractInformBits: бит " << index
        << " взят из контрольной позиции или из бита общей чётности";
  }
}

// --- Encode ---------------------------------------------------------------

TEST(L0Hamming_Encode, MatchesReferenceBitByBit) {
  for (int data_bytes = 0; data_bytes <= 16; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 47);
    const Bits bits = ToVector(ref::ToBits(data));
    const Bits actual = Encode(bits);
    const ref::Bits expected = ref::EncodeBits(ref::ToBits(data));
    ASSERT_TRUE(support::BlockEqual(ref::Bits(actual.begin(), actual.end()),
                                    expected, static_cast<int>(expected.size())))
        << "функция Encode при " << data_bytes
        << " байт(ах) данных: блок не совпал с эталоном. Смотри"
           " PlaceInformBits (раскладка данных), PlaceCheckBits (контрольные"
           " биты), LastBit (общая чётность)";
  }
}

TEST(L0Hamming_Encode, SingleOneInEveryDataPosition) {
  const int inform_bits = 8;
  const int size = SizeBlock(inform_bits, CountCheckBits(inform_bits));
  for (int bit = 0; bit < inform_bits; ++bit) {
    Bits bits(static_cast<std::size_t>(inform_bits), 0);
    bits[static_cast<std::size_t>(bit)] = 1;
    const Bits actual = Encode(bits);
    const ref::Bits expected =
        ref::EncodeBits(ref::Bits(bits.begin(), bits.end()));
    ASSERT_TRUE(support::BlockEqual(ref::Bits(actual.begin(), actual.end()),
                                    expected, size))
        << "функция Encode: единственная единица в бите данных " << bit
        << " должна дать известный набор контрольных бит";
  }
}

// --- CorrectMistake -------------------------------------------------------

TEST(L0Hamming_CorrectMistake, CleanBlockReportsNoMistakes) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    Bits block = CleanBlock(support::Pattern(data_bytes, 53));
    const Bits before = block;
    const Status status = CorrectMistake(block, static_cast<int>(block.size()));
    ASSERT_EQ(status, Status::kNoMistakes)
        << "функция CorrectMistake: на целом блоке из " << data_bytes
        << " байт(ов) вернула не kNoMistakes";
    ASSERT_EQ(block, before)
        << "функция CorrectMistake: на целом блоке ничего менять нельзя";
  }
}

TEST(L0Hamming_CorrectMistake, EverySingleErrorIsCorrected) {
  for (int data_bytes = 1; data_bytes <= 4; ++data_bytes) {
    const Bits clean = CleanBlock(support::Pattern(data_bytes, 59));
    const int size = static_cast<int>(clean.size());
    const std::vector<uint64_t> points =
        support::Sweep(static_cast<uint64_t>(size), 12);
    for (std::size_t point = 0; point < points.size(); ++point) {
      const int position = static_cast<int>(points[point]) + 1;
      Bits block = clean;
      block[static_cast<std::size_t>(position - 1)] ^= 1;
      const Status status = CorrectMistake(block, size);
      ASSERT_EQ(status, Status::kCorrectedMistake)
          << "функция CorrectMistake: одиночная ошибка в позиции " << position
          << " (" << support::PositionRole(position, size)
          << ") должна быть исправлена, а не объявлена двойной";
      ASSERT_TRUE(support::BlockEqual(ref::Bits(block.begin(), block.end()),
                                      ref::Bits(clean.begin(), clean.end()), size))
          << "функция CorrectMistake: после исправления ошибки в позиции "
          << position << " блок обязан совпасть с исходным";
    }
  }
}

TEST(L0Hamming_CorrectMistake, EveryDoubleErrorIsReported) {
  for (int data_bytes = 1; data_bytes <= 2; ++data_bytes) {
    const Bits clean = CleanBlock(support::Pattern(data_bytes, 61));
    const int size = static_cast<int>(clean.size());
    const std::vector<uint64_t> points =
        support::Pick(static_cast<uint64_t>(size), 40, 8);
    for (std::size_t left = 0; left < points.size(); ++left) {
      for (std::size_t right = left + 1; right < points.size(); ++right) {
        Bits block = clean;
        block[static_cast<std::size_t>(points[left])] ^= 1;
        block[static_cast<std::size_t>(points[right])] ^= 1;
        const Status status = CorrectMistake(block, size);
        ASSERT_EQ(status, Status::kDoubleMistakes)
            << "функция CorrectMistake: две ошибки, в позициях "
            << (points[left] + 1) << " и " << (points[right] + 1)
            << " (size_block=" << size
            << "), обязаны быть объявлены неисправимыми. Смотри порядок веток:"
               " синдром не ноль и общая чётность сошлась — это kDoubleMistakes";
      }
    }
  }
}

TEST(L0Hamming_CorrectMistake, SyndromePointingPastTheBlockIsUncorrectable) {
  // Синдром — это OR позиций-степеней двойки, и он может оказаться ровно
  // равным size_block: при size_block=13 позиции 1, 4 и 8 дают 13. Исправлять
  // в этом случае нечего, позиции 13 в блоке нет.
  const int size = 13;
  Bits block = CleanBlock(support::Pattern(1, 149));
  block[0] ^= 1;
  block[3] ^= 1;
  block[7] ^= 1;
  ASSERT_EQ(Syndrome(block, size), size)
      << "подготовка теста: синдром должен был получиться равным size_block";
  const Status status = CorrectMistake(block, size);
  EXPECT_EQ(status, Status::kDoubleMistakes)
      << "функция CorrectMistake: синдром " << size
      << " указывает за конец блока из " << size
      << " позиций — это неисправимая ошибка. Проверка обязана быть"
         " «синдром >= size_block», строгое неравенство пропускает ровно этот"
         " случай, и дальше Correct молча ничего не делает, а вердикт выходит"
         " kCorrectedMistake";
}

TEST(L0Hamming_CorrectMistake, OverallParityErrorAloneIsCorrected) {
  const Bits clean = CleanBlock(support::Pattern(2, 67));
  const int size = static_cast<int>(clean.size());
  Bits block = clean;
  block[static_cast<std::size_t>(size - 1)] ^= 1;
  const Status status = CorrectMistake(block, size);
  EXPECT_EQ(status, Status::kCorrectedMistake)
      << "функция CorrectMistake: ошибка в самом бите общей чётности —"
         " синдром 0, чётность не сошлась — исправляется переворотом"
         " последнего бита";
  EXPECT_EQ(block, clean)
      << "функция CorrectMistake: восстановленный блок не совпал с исходным";
}

// --- Decode ---------------------------------------------------------------

TEST(L0Hamming_Decode, ReturnsDataOfCleanBlock) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 71);
    const Bits block = CleanBlock(data);
    const Bits actual = Decode(block, static_cast<int>(block.size()));
    const Bits expected = ToVector(ref::ToBits(data));
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ASSERT_EQ(actual[index], expected[index])
          << "функция Decode при " << data_bytes << " байт(ах): бит данных "
          << index << " восстановлен неверно";
    }
  }
}

TEST(L0Hamming_Decode, RepairsSingleErrorAndKeepsCallerBlock) {
  const ref::Bytes data = support::Pattern(2, 73);
  const Bits clean = CleanBlock(data);
  const int size = static_cast<int>(clean.size());
  for (int position = 1; position <= size; ++position) {
    Bits block = clean;
    block[static_cast<std::size_t>(position - 1)] ^= 1;
    const Bits copy = block;
    const Bits actual = Decode(block, size);
    const Bits expected = ToVector(ref::ToBits(data));
    ASSERT_EQ(block, copy)
        << "функция Decode: принимает блок по значению и не должна менять блок"
           " вызывающего";
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ASSERT_EQ(actual[index], expected[index])
          << "функция Decode: ошибка в позиции " << position << " ("
          << support::PositionRole(position, size) << ") не исправлена, бит "
          << index << " данных не тот";
    }
  }
}

TEST(L0Hamming_Decode, EmptyOnDoubleError) {
  const Bits clean = CleanBlock(support::Pattern(2, 79));
  const int size = static_cast<int>(clean.size());
  Bits block = clean;
  block[2] ^= 1;
  block[5] ^= 1;
  const Bits actual = Decode(block, size);
  EXPECT_TRUE(actual.empty())
      << "функция Decode: при двойной ошибке обязана вернуть пустой вектор,"
         " получено " << actual.size() << " бит(а)";
}

// --- BytesToBits / BitsToBytes --------------------------------------------

TEST(L0Hamming_BytesToBits, LowBitFirstForEveryByteValue) {
  const ref::Bytes bytes = support::AllByteValues();
  const Bits actual = BytesToBits(ToBytes(Bits(bytes.begin(), bytes.end())));
  ASSERT_EQ(actual.size(), bytes.size() * 8)
      << "функция BytesToBits: на каждый байт должно приходиться 8 бит";
  for (std::size_t index = 0; index < bytes.size(); ++index) {
    for (int shift = 0; shift < 8; ++shift) {
      const uint8_t expected =
          static_cast<uint8_t>((bytes[index] >> shift) & 1);
      ASSERT_EQ(actual[index * 8 + static_cast<std::size_t>(shift)], expected)
          << "функция BytesToBits: байт 0x" << support::Hex(bytes[index])
          << ", бит " << shift
          << " — внутри байта биты идут от младшего к старшему";
    }
  }
}

TEST(L0Hamming_BytesToBits, EmptyInput) {
  EXPECT_TRUE(BytesToBits(std::vector<uint8_t>()).empty())
      << "функция BytesToBits: на пустом входе должен быть пустой выход";
}

TEST(L0Hamming_BitsToBytes, LowBitFirstAndRoundsUp) {
  for (int size = 0; size <= 80; ++size) {
    Bits bits;
    for (int index = 0; index < size; ++index) {
      bits.push_back(static_cast<uint8_t>((index * 7 + 3) % 2));
    }
    const std::vector<uint8_t> bytes = BitsToBytes(bits);
    ASSERT_EQ(bytes.size(), static_cast<std::size_t>((size + 7) / 8))
        << "функция BitsToBytes: " << size << " бит(а) занимают "
        << ((size + 7) / 8) << " байт(а)";
    for (int index = 0; index < size; ++index) {
      const uint8_t actual = static_cast<uint8_t>(
          (bytes[static_cast<std::size_t>(index / 8)] >> (index % 8)) & 1);
      ASSERT_EQ(actual, bits[static_cast<std::size_t>(index)])
          << "функция BitsToBytes: бит " << index << " попал не в бит "
          << (index % 8) << " байта " << (index / 8);
    }
    for (int index = size; index < static_cast<int>(bytes.size()) * 8; ++index) {
      const uint8_t actual = static_cast<uint8_t>(
          (bytes[static_cast<std::size_t>(index / 8)] >> (index % 8)) & 1);
      ASSERT_EQ(actual, 0)
          << "функция BitsToBytes: хвост последнего байта обязан быть нулевым,"
             " бит " << index << " поднят";
    }
  }
}

TEST(L0Hamming_BitsToBytes, NonZeroBitValuesCountAsOne) {
  const Bits bits = {2, 0, 0, 0, 0, 0, 0, 0};
  const std::vector<uint8_t> bytes = BitsToBytes(bits);
  EXPECT_EQ(bytes[0], 1u)
      << "функция BitsToBytes: любое ненулевое значение бита — это единица";
}

// --- EncodeBytes / DecodeBytes / CountBlockBytes ---------------------------

TEST(L0Hamming_CountBlockBytes, HandTable) {
  const int expected[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18};
  for (int data_bytes = 0; data_bytes <= 16; ++data_bytes) {
    EXPECT_EQ(CountBlockBytes(data_bytes), expected[data_bytes])
        << "функция CountBlockBytes(" << data_bytes
        << "): на диске блок занимает ceil((8n + r + 1) / 8) байт";
  }
}

TEST(L0Hamming_CountBlockBytes, MatchesReference) {
  const std::vector<uint64_t> points = support::Pick(4097, 600, 32);
  for (std::size_t index = 0; index < points.size(); ++index) {
    const int data_bytes = static_cast<int>(points[index]);
    ASSERT_EQ(CountBlockBytes(data_bytes), ref::BlockBytes(data_bytes))
        << "функция CountBlockBytes(" << data_bytes << ") вернула "
        << CountBlockBytes(data_bytes) << ", ожидалось "
        << ref::BlockBytes(data_bytes);
  }
}

TEST(L0Hamming_EncodeBytes, MatchesReferenceByteByByte) {
  const std::vector<uint64_t> sizes = support::Pick(65, 65, 8);
  for (std::size_t index = 0; index < sizes.size(); ++index) {
    const int data_bytes = static_cast<int>(sizes[index]);
    const ref::Bytes data = support::Pattern(data_bytes, 83);
    const std::vector<uint8_t> actual = EncodeBytes(ToBytes(
        Bits(data.begin(), data.end())));
    ASSERT_TRUE(support::BytesEqual(ref::Bytes(actual.begin(), actual.end()),
                                    ref::EncodeBytes(data)))
        << "функция EncodeBytes при " << data_bytes
        << " байт(ах) данных: байты блока не совпали с эталоном";
  }
}

TEST(L0Hamming_EncodeBytes, EveryByteValueAlone) {
  for (int value = 0; value < 256; ++value) {
    const std::vector<uint8_t> data(1, static_cast<uint8_t>(value));
    const std::vector<uint8_t> actual = EncodeBytes(data);
    ASSERT_TRUE(support::BytesEqual(
        ref::Bytes(actual.begin(), actual.end()),
        ref::EncodedByte(static_cast<unsigned char>(value))))
        << "функция EncodeBytes для одного байта 0x" << support::Hex(
               static_cast<unsigned char>(value))
        << ": именно такими блоками пишется весь служебный заголовок архива";
  }
}

TEST(L0Hamming_EncodeBytes, HandCountedVectors) {
  struct Case {
    unsigned char value;
    unsigned char first;
    unsigned char second;
  };
  const Case cases[] = {{0x00, 0x00, 0x00}, {0x01, 0x07, 0x10},
                        {0x48, 0xc8, 0x04}, {0xff, 0x77, 0x0f},
                        {0xaa, 0x58, 0x1a}, {0x55, 0x2f, 0x15}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    const std::vector<uint8_t> data(1, cases[index].value);
    const std::vector<uint8_t> actual = EncodeBytes(data);
    ref::Bytes expected;
    expected.push_back(cases[index].first);
    expected.push_back(cases[index].second);
    ASSERT_TRUE(support::BytesEqual(ref::Bytes(actual.begin(), actual.end()),
                                    expected))
        << "функция EncodeBytes(0x" << support::Hex(cases[index].value)
        << "): руками посчитанный блок";
  }
}

TEST(L0Hamming_DecodeBytes, CleanRoundTrip) {
  const std::vector<uint64_t> sizes = support::Pick(33, 33, 6);
  for (std::size_t index = 0; index < sizes.size(); ++index) {
    const int data_bytes = static_cast<int>(sizes[index]);
    const ref::Bytes data = support::Pattern(data_bytes, 89);
    const ref::Bytes encoded = ref::EncodeBytes(data);
    std::vector<uint8_t> result;
    const Status status = DecodeBytes(
        std::vector<uint8_t>(encoded.begin(), encoded.end()), data_bytes, result);
    ASSERT_EQ(status, Status::kNoMistakes)
        << "функция DecodeBytes: эталонный блок из " << data_bytes
        << " байт(ов) объявлен испорченным";
    ASSERT_TRUE(support::BytesEqual(ref::Bytes(result.begin(), result.end()),
                                    data))
        << "функция DecodeBytes: данные восстановлены неверно при " << data_bytes
        << " байт(ах)";
  }
}

TEST(L0Hamming_DecodeBytes, RejectsWrongLength) {
  const ref::Bytes data = support::Pattern(4, 97);
  const ref::Bytes encoded = ref::EncodeBytes(data);
  for (int delta = -1; delta <= 1; delta += 2) {
    std::vector<uint8_t> broken(encoded.begin(), encoded.end());
    broken.resize(broken.size() + static_cast<std::size_t>(delta));
    std::vector<uint8_t> result(3, 7);
    const Status status = DecodeBytes(broken, 4, result);
    ASSERT_EQ(status, Status::kDoubleMistakes)
        << "функция DecodeBytes: длина входа " << broken.size()
        << " не равна CountBlockBytes(4) = " << CountBlockBytes(4)
        << ", это обязан быть kDoubleMistakes";
    ASSERT_TRUE(result.empty())
        << "функция DecodeBytes: при неверной длине результат обязан быть"
           " очищен";
  }
}

TEST(L0Hamming_DecodeBytes, CorrectsEverySingleBitError) {
  const int data_bytes = 4;
  const ref::Bytes data = support::Pattern(data_bytes, 101);
  const ref::Bytes encoded = ref::EncodeBytes(data);
  const uint64_t bits = encoded.size() * 8;
  const std::vector<uint64_t> points = support::Sweep(bits, 10);
  for (std::size_t index = 0; index < points.size(); ++index) {
    ref::Bytes broken = encoded;
    support::FlipBit(broken, points[index]);
    std::vector<uint8_t> result;
    const Status status = DecodeBytes(
        std::vector<uint8_t>(broken.begin(), broken.end()), data_bytes, result);
    if (status == Status::kDoubleMistakes) {
      // Биты за концом блока (хвост последнего байта) лаба обнуляет вместе с
      // resize, поэтому их порча не видна. Это не ошибка.
      const int size = ref::BlockSize(data_bytes * 8);
      ASSERT_GE(static_cast<int>(points[index]), size)
          << "функция DecodeBytes: одиночная ошибка в бите " << points[index]
          << " объявлена неисправимой";
      continue;
    }
    ASSERT_TRUE(support::BytesEqual(ref::Bytes(result.begin(), result.end()),
                                    data))
        << "функция DecodeBytes: одиночная ошибка в бите " << points[index]
        << " исправлена неверно";
  }
}

TEST(L0Hamming_DecodeBytes, ReportsDoubleBitErrors) {
  const int data_bytes = 2;
  const ref::Bytes data = support::Pattern(data_bytes, 103);
  const ref::Bytes encoded = ref::EncodeBytes(data);
  const int size = ref::BlockSize(data_bytes * 8);
  const std::vector<uint64_t> points =
      support::Pick(static_cast<uint64_t>(size), 30, 6);
  for (std::size_t left = 0; left < points.size(); ++left) {
    for (std::size_t right = left + 1; right < points.size(); ++right) {
      ref::Bytes broken = encoded;
      support::FlipBit(broken, points[left]);
      support::FlipBit(broken, points[right]);
      std::vector<uint8_t> result;
      const Status status = DecodeBytes(
          std::vector<uint8_t>(broken.begin(), broken.end()), data_bytes, result);
      ASSERT_EQ(status, Status::kDoubleMistakes)
          << "функция DecodeBytes: две ошибки, в битах " << points[left]
          << " и " << points[right] << ", обязаны быть неисправимыми";
      ASSERT_TRUE(result.empty())
          << "функция DecodeBytes: при двойной ошибке результат обязан быть"
             " очищен";
    }
  }
}
