// Слой 1: кодек lib/hamming.cpp целиком, через публичный заголовок.
// Тесты идут в строгом порядке и разбирают кодек по частям: вердикты декодера,
// раскладка бит данных, контрольные биты, общая чётность. Следующий тест
// опирается на то, что проверил предыдущий, поэтому баг в вердиктах не
// выглядит как сбитая раскладка.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "hamming.h"

#include "support.h"

namespace {

std::vector<uint8_t> Lab(const ref::Bytes& bytes) {
  return std::vector<uint8_t>(bytes.begin(), bytes.end());
}

ref::Bytes Out(const std::vector<uint8_t>& bytes) {
  return ref::Bytes(bytes.begin(), bytes.end());
}

// Биты блока лабы: кодируем data и раскладываем результат обратно в биты.
ref::Bits LabBlockBits(const ref::Bytes& data) {
  const std::vector<uint8_t> encoded = EncodeBytes(Lab(data));
  ref::Bits bits = ref::ToBits(Out(encoded));
  bits.resize(static_cast<std::size_t>(
      ref::BlockSize(static_cast<int>(data.size()) * 8)));
  return bits;
}

const char* Name(Status status) {
  if (status == Status::kNoMistakes) return "kNoMistakes";
  if (status == Status::kCorrectedMistake) return "kCorrectedMistake";
  return "kDoubleMistakes";
}

}  // namespace

// 1. Вердикты декодера на эталонных блоках. Если это красное, сломаны
//    Syndrome, LastBitCheck или порядок веток в CorrectMistake.
TEST(L1Hamming_Layout, StatusOnReferenceBlocks) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 101);
    const ref::Bytes encoded = ref::EncodeBytes(data);
    std::vector<uint8_t> result;
    const Status clean = DecodeBytes(Lab(encoded), data_bytes, result);
    ASSERT_EQ(clean, Status::kNoMistakes)
        << "блок из " << data_bytes
        << " байт(ов) данных, собранный эталоном, объявлен " << Name(clean)
        << ".\n  смотри в hamming.cpp: Syndrome, LastBitCheck, порядок веток"
           " CorrectMistake";

    const int size = ref::BlockSize(data_bytes * 8);
    ref::Bytes single = encoded;
    support::FlipBit(single, 3);
    const Status one = DecodeBytes(Lab(single), data_bytes, result);
    ASSERT_EQ(one, Status::kCorrectedMistake)
        << "одиночная ошибка в блоке из " << data_bytes
        << " байт(ов) объявлена " << Name(one)
        << ".\n  смотри в hamming.cpp: Syndrome, Correct, CorrectMistake";

    ref::Bytes two = encoded;
    support::FlipBit(two, 3);
    support::FlipBit(two, static_cast<uint64_t>(size - 1));
    const Status both = DecodeBytes(Lab(two), data_bytes, result);
    ASSERT_EQ(both, Status::kDoubleMistakes)
        << "двойная ошибка в блоке из " << data_bytes
        << " байт(ов) объявлена " << Name(both)
        << ".\n  смотри в hamming.cpp: ветка «синдром не ноль и общая чётность"
           " сошлась» в CorrectMistake";
  }
}

// 2. Биты данных лежат в своих позициях. Если это красное, съехала раскладка:
//    PlaceForCheck, PlaceInformBits, ExtractInformBits.
TEST(L1Hamming_Layout, DataBitsLiveInTheirPositions) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const int size = ref::BlockSize(data_bytes * 8);
    const std::vector<int> positions = ref::DataPositions(size);
    for (int bit = 0; bit < data_bytes * 8; bit += 3) {
      ref::Bytes data(static_cast<std::size_t>(data_bytes), 0);
      support::FlipBit(data, static_cast<uint64_t>(bit));
      const ref::Bits block = LabBlockBits(data);
      std::string wrong;
      int count = 0;
      for (std::size_t index = 0; index < positions.size(); ++index) {
        const unsigned char actual =
            block[static_cast<std::size_t>(positions[index] - 1)];
        const unsigned char expected =
            static_cast<int>(index) == bit ? 1 : 0;
        if (actual == expected) {
          continue;
        }
        ++count;
        if (count <= 5) {
          wrong += "\n    бит данных " + std::to_string(index) +
                   " (позиция " + std::to_string(positions[index]) + "): " +
                   std::to_string(static_cast<int>(actual)) + ", ожидался " +
                   std::to_string(static_cast<int>(expected));
        }
      }
      ASSERT_EQ(count, 0)
          << "при " << data_bytes << " байт(ах) данных единственная единица в"
             " бите данных " << bit << " легла не в позицию " << positions[
                 static_cast<std::size_t>(bit)]
          << wrong
          << "\n  смотри в hamming.cpp: PlaceForCheck, PlaceInformBits"
             " (позиции данных — всё, кроме степеней двойки и последней)";
    }
  }
}

// 3. Контрольные биты. Данные уже на местах, значит расхождение здесь — это
//    PlaceCheckBits.
TEST(L1Hamming_Layout, ParityBitsMatchReference) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 103);
    const int size = ref::BlockSize(data_bytes * 8);
    const ref::Bits actual = LabBlockBits(data);
    const ref::Bits expected = ref::EncodeBits(ref::ToBits(data));
    const std::vector<int> parity = ref::ParityPositions(size);
    for (std::size_t index = 0; index < parity.size(); ++index) {
      const std::size_t at = static_cast<std::size_t>(parity[index] - 1);
      ASSERT_EQ(actual[at], expected[at])
          << "при " << data_bytes << " байт(ах) данных контрольный бит позиции "
          << parity[index] << " равен " << static_cast<int>(actual[at])
          << ", а по эталону " << static_cast<int>(expected[at])
          << "\n  смотри в hamming.cpp: PlaceCheckBits (XOR всех позиций, в"
             " номере которых установлен бит "
          << parity[index] << ")";
    }
  }
}

// 4. Общая чётность. Всё остальное уже сошлось — значит это LastBit.
TEST(L1Hamming_Layout, OverallParityMakesEvenNumberOfOnes) {
  for (int data_bytes = 1; data_bytes <= 8; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 107);
    const int size = ref::BlockSize(data_bytes * 8);
    const ref::Bits block = LabBlockBits(data);
    int ones = 0;
    for (int index = 0; index < size; ++index) {
      ones += block[static_cast<std::size_t>(index)] != 0 ? 1 : 0;
    }
    ASSERT_EQ(ones % 2, 0)
        << "при " << data_bytes << " байт(ах) данных в блоке " << ones
        << " единиц — нечётное число"
        << "\n  смотри в hamming.cpp: LastBit (последний бит блока доводит"
           " число единиц до чётного)";
  }
}

// 5. Блок целиком, байт в байт с эталоном.
TEST(L1Hamming_Codec, EncodedBytesMatchReference) {
  const std::vector<uint64_t> sizes = support::Pick(129, 129, 10);
  for (std::size_t index = 0; index < sizes.size(); ++index) {
    const int data_bytes = static_cast<int>(sizes[index]);
    const ref::Bytes data = support::Pattern(data_bytes, 109);
    ASSERT_TRUE(support::BytesEqual(Out(EncodeBytes(Lab(data))),
                                    ref::EncodeBytes(data)))
        << "блок при " << data_bytes
        << " байт(ах) данных не совпал с эталоном побайтово";
  }
}

TEST(L1Hamming_Codec, EncodedSizeMatchesCountBlockBytes) {
  const std::vector<uint64_t> sizes = support::Pick(513, 513, 12);
  for (std::size_t index = 0; index < sizes.size(); ++index) {
    const int data_bytes = static_cast<int>(sizes[index]);
    const ref::Bytes data = support::Pattern(data_bytes, 113);
    ASSERT_EQ(static_cast<int>(EncodeBytes(Lab(data)).size()),
              CountBlockBytes(data_bytes))
        << "EncodeBytes при " << data_bytes << " байт(ах) выдал блок длиной "
        << EncodeBytes(Lab(data)).size()
        << ", а CountBlockBytes обещает другое. Читатель архива полагается на"
           " CountBlockBytes, и расхождение рассыпает весь файл";
  }
}

TEST(L1Hamming_Codec, ExtremeByteValues) {
  const unsigned char fills[] = {0x00, 0xFF, 0xAA, 0x55};
  for (std::size_t index = 0; index < sizeof(fills) / sizeof(fills[0]);
       ++index) {
    for (int data_bytes = 1; data_bytes <= 9; ++data_bytes) {
      const ref::Bytes data =
          support::Repeat(fills[index], static_cast<uint64_t>(data_bytes));
      ASSERT_TRUE(support::BytesEqual(Out(EncodeBytes(Lab(data))),
                                      ref::EncodeBytes(data)))
          << "блок из " << data_bytes << " байт(ов) 0x"
          << support::Hex(fills[index]) << " не совпал с эталоном";
    }
  }
}

TEST(L1Hamming_Errors, EverySingleBitErrorIsRepaired) {
  for (int data_bytes = 1; data_bytes <= 5; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 127);
    const ref::Bytes encoded = ref::EncodeBytes(data);
    const int size = ref::BlockSize(data_bytes * 8);
    const std::vector<uint64_t> points =
        support::Sweep(static_cast<uint64_t>(size), 10);
    for (std::size_t index = 0; index < points.size(); ++index) {
      ref::Bytes broken = encoded;
      support::FlipBit(broken, points[index]);
      std::vector<uint8_t> result;
      const Status status = DecodeBytes(Lab(broken), data_bytes, result);
      ASSERT_EQ(status, Status::kCorrectedMistake)
          << "при " << data_bytes << " байт(ах) данных ошибка в бите "
          << points[index] << " (позиция " << (points[index] + 1) << ", "
          << support::PositionRole(static_cast<int>(points[index]) + 1, size)
          << ") объявлена " << Name(status);
      ASSERT_TRUE(support::BytesEqual(Out(result), data))
          << "при " << data_bytes << " байт(ах) данных ошибка в бите "
          << points[index] << " исправлена неверно";
    }
  }
}

TEST(L1Hamming_Errors, EveryDoubleBitErrorIsReported) {
  for (int data_bytes = 1; data_bytes <= 3; ++data_bytes) {
    const ref::Bytes data = support::Pattern(data_bytes, 131);
    const ref::Bytes encoded = ref::EncodeBytes(data);
    const int size = ref::BlockSize(data_bytes * 8);
    const std::vector<uint64_t> points =
        support::Pick(static_cast<uint64_t>(size), 32, 6);
    for (std::size_t left = 0; left < points.size(); ++left) {
      for (std::size_t right = left + 1; right < points.size(); ++right) {
        ref::Bytes broken = encoded;
        support::FlipBit(broken, points[left]);
        support::FlipBit(broken, points[right]);
        std::vector<uint8_t> result;
        const Status status = DecodeBytes(Lab(broken), data_bytes, result);
        ASSERT_EQ(status, Status::kDoubleMistakes)
            << "при " << data_bytes << " байт(ах) данных две ошибки, в битах "
            << points[left] << " и " << points[right] << ", объявлены "
            << Name(status) << ", а должны быть неисправимыми";
      }
    }
  }
}

TEST(L1Hamming_Errors, ReferenceAndLabAgreeOnDecoding) {
  // Эталонный декодер устроен иначе (синдром считается рассылкой, а не
  // сборкой). Расхождение вердиктов означает баг в одном из них.
  const int data_bytes = 3;
  const ref::Bytes data = support::Pattern(data_bytes, 137);
  const ref::Bytes encoded = ref::EncodeBytes(data);
  const uint64_t bits = encoded.size() * 8;
  const std::vector<uint64_t> points = support::Sweep(bits, 10);
  for (std::size_t index = 0; index < points.size(); ++index) {
    ref::Bytes broken = encoded;
    support::FlipBit(broken, points[index]);
    std::vector<uint8_t> lab_result;
    const Status lab = DecodeBytes(Lab(broken), data_bytes, lab_result);
    ref::Status expected = ref::Status::kDouble;
    const ref::Bytes reference =
        ref::DecodeBytes(broken, data_bytes, expected);
    const bool lab_ok = lab != Status::kDoubleMistakes;
    const bool reference_ok = expected != ref::Status::kDouble;
    ASSERT_EQ(lab_ok, reference_ok)
        << "ошибка в бите " << points[index] << ": лаба говорит " << Name(lab)
        << ", эталон — " << (reference_ok ? "исправимо" : "неисправимо");
    if (lab_ok) {
      ASSERT_TRUE(support::BytesEqual(Out(lab_result), reference))
          << "ошибка в бите " << points[index]
          << ": лаба и эталон восстановили разные данные";
    }
  }
}

TEST(L1Hamming_Errors, DecodeBytesRejectsEveryWrongLength) {
  const int data_bytes = 4;
  const ref::Bytes encoded = ref::EncodeBytes(support::Pattern(data_bytes, 139));
  for (int length = 0; length <= static_cast<int>(encoded.size()) + 2;
       ++length) {
    if (length == static_cast<int>(encoded.size())) {
      continue;
    }
    ref::Bytes broken = encoded;
    broken.resize(static_cast<std::size_t>(length));
    std::vector<uint8_t> result(5, 9);
    const Status status = DecodeBytes(Lab(broken), data_bytes, result);
    ASSERT_EQ(status, Status::kDoubleMistakes)
        << "вход длиной " << length << " байт(ов) при CountBlockBytes("
        << data_bytes << ") = " << CountBlockBytes(data_bytes)
        << " обязан быть отвергнут";
    ASSERT_TRUE(result.empty())
        << "при неверной длине входа результат обязан быть очищен";
  }
}
