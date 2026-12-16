// Слой 0: внутренние функции lib/storage.cpp по одной.
// Файл лабы подключается целиком: только так видны сигнатура архива kSigna
// (const на уровне файла — внутреннее связывание) и помощники WriteByte,
// ReadByte, NextBlockSize, которых нет в заголовке. Программа линкует
// hamming.cpp (от него storage.cpp зависит), но не storage.cpp.

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "storage.cpp"  // NOLINT

namespace {

class L0Storage : public support::TempTest {};

std::ofstream OpenOut(const std::string& name) {
  return std::ofstream(name, std::ios::binary | std::ios::trunc);
}

std::ifstream OpenIn(const std::string& name) {
  return std::ifstream(name, std::ios::binary);
}

ref::Bytes Written(const std::string& name) {
  return support::ReadFile(name);
}

}  // namespace

// --- kSigna, kMaxBlockSize ------------------------------------------------

TEST_F(L0Storage, Signature) {
  EXPECT_EQ(kSigna[0], 'H') << "константа kSigna: сигнатура архива это HAF1";
  EXPECT_EQ(kSigna[1], 'A') << "константа kSigna: сигнатура архива это HAF1";
  EXPECT_EQ(kSigna[2], 'F') << "константа kSigna: сигнатура архива это HAF1";
  EXPECT_EQ(kSigna[3], '1') << "константа kSigna: сигнатура архива это HAF1";
}

TEST_F(L0Storage, MaxBlockSize) {
  EXPECT_EQ(kMaxBlockSize, 4096u)
      << "константа kMaxBlockSize: потолок размера блока данных";
}

// --- WriteByte / ReadByte -------------------------------------------------

TEST_F(L0Storage, WriteByteEveryValue) {
  ref::Bytes expected;
  {
    std::ofstream out = OpenOut("bytes.bin");
    for (int value = 0; value < 256; ++value) {
      ASSERT_TRUE(WriteByte(out, static_cast<uint8_t>(value)))
          << "функция WriteByte(0x" << support::Hex(
                 static_cast<unsigned char>(value)) << ") вернула false";
      ref::Append(expected, ref::EncodedByte(static_cast<unsigned char>(value)));
    }
  }
  EXPECT_TRUE(support::BytesEqual(Written("bytes.bin"), expected))
      << "функция WriteByte: каждый служебный байт архива пишется отдельным"
         " блоком Хэмминга в CountBlockBytes(1) = " << CountBlockBytes(1)
      << " байт(а)";
}

TEST_F(L0Storage, ReadByteEveryValue) {
  ref::Bytes raw;
  for (int value = 0; value < 256; ++value) {
    ref::Append(raw, ref::EncodedByte(static_cast<unsigned char>(value)));
  }
  support::WriteFile("bytes.bin", raw);
  std::ifstream in = OpenIn("bytes.bin");
  for (int value = 0; value < 256; ++value) {
    uint8_t byte = 0;
    ASSERT_TRUE(ReadByte(in, byte))
        << "функция ReadByte: не прочитала блок номер " << value;
    ASSERT_EQ(byte, static_cast<uint8_t>(value))
        << "функция ReadByte: блок номер " << value << " раскодирован как 0x"
        << support::Hex(byte);
  }
}

TEST_F(L0Storage, ReadByteFailsOnShortStream) {
  ref::Bytes raw = ref::EncodedByte('Z');
  raw.pop_back();
  support::WriteFile("short.bin", raw);
  std::ifstream in = OpenIn("short.bin");
  uint8_t byte = 0;
  EXPECT_FALSE(ReadByte(in, byte))
      << "функция ReadByte: во входе меньше CountBlockBytes(1) = "
      << CountBlockBytes(1) << " байт(а), обязана вернуть false";
}

TEST_F(L0Storage, ReadByteRepairsSingleError) {
  const int bits = CountBlockBytes(1) * 8;
  for (int bit = 0; bit < bits; ++bit) {
    ref::Bytes raw = ref::EncodedByte(0x5A);
    support::FlipBit(raw, static_cast<uint64_t>(bit));
    support::WriteFile("one.bin", raw);
    std::ifstream in = OpenIn("one.bin");
    uint8_t byte = 0;
    ASSERT_TRUE(ReadByte(in, byte))
        << "функция ReadByte: одиночная ошибка в бите " << bit
        << " обязана исправляться";
    ASSERT_EQ(byte, 0x5A)
        << "функция ReadByte: после исправления ошибки в бите " << bit
        << " байт должен быть 0x5a";
  }
}

TEST_F(L0Storage, ReadByteFailsOnDoubleError) {
  const int size = ref::BlockSize(8);
  for (int left = 0; left < size; ++left) {
    for (int right = left + 1; right < size; ++right) {
      ref::Bytes raw = ref::EncodedByte(0x3C);
      support::FlipBit(raw, static_cast<uint64_t>(left));
      support::FlipBit(raw, static_cast<uint64_t>(right));
      support::WriteFile("two.bin", raw);
      std::ifstream in = OpenIn("two.bin");
      uint8_t byte = 0;
      ASSERT_FALSE(ReadByte(in, byte))
          << "функция ReadByte: двойная ошибка (биты " << left << " и " << right
          << ") обязана быть замечена, иначе архив молча читается неверно";
    }
  }
}

// --- WriteNumber / ReadNumber ---------------------------------------------

TEST_F(L0Storage, WriteNumberLittleEndian) {
  struct Case {
    uint64_t value;
    int bytes;
  };
  const Case cases[] = {{0, 1},          {0, 8},        {1, 2},
                        {0x1234u, 2},    {0xFFFFu, 2},  {0x12345678u, 4},
                        {0xFFFFFFFFu, 4}, {0x0123456789ABCDEFull, 8}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    {
      std::ofstream out = OpenOut("num.bin");
      ASSERT_TRUE(WriteNumber(out, cases[index].value, cases[index].bytes))
          << "функция WriteNumber вернула false";
    }
    ASSERT_TRUE(support::BytesEqual(
        Written("num.bin"),
        ref::EncodedNumber(cases[index].value, cases[index].bytes)))
        << "функция WriteNumber(" << cases[index].value << ", "
        << cases[index].bytes
        << "): младший байт пишется первым, каждый байт — отдельным блоком";
  }
}

TEST_F(L0Storage, WriteNumberTruncatesToRequestedBytes) {
  {
    std::ofstream out = OpenOut("num.bin");
    ASSERT_TRUE(WriteNumber(out, 0x1FFu, 1));
  }
  EXPECT_TRUE(support::BytesEqual(Written("num.bin"), ref::EncodedByte(0xFF)))
      << "функция WriteNumber(0x1ff, 1): записать нужно только младший байт";
}

TEST_F(L0Storage, WriteNumberZeroBytesWritesNothing) {
  {
    std::ofstream out = OpenOut("num.bin");
    ASSERT_TRUE(WriteNumber(out, 42, 0))
        << "функция WriteNumber(..., 0) вернула false";
  }
  EXPECT_TRUE(Written("num.bin").empty())
      << "функция WriteNumber(..., 0): писать нечего";
}

TEST_F(L0Storage, ReadNumberLittleEndian) {
  struct Case {
    uint64_t value;
    int bytes;
  };
  const Case cases[] = {{0, 1},        {0x1234u, 2},     {0x00FF00FFu, 4},
                        {0x12345678u, 4}, {0xFFFFFFFFu, 4},
                        {0x0123456789ABCDEFull, 8}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    support::WriteFile("num.bin",
                       ref::EncodedNumber(cases[index].value, cases[index].bytes));
    std::ifstream in = OpenIn("num.bin");
    uint64_t value = 0xDEADBEEFull;
    ASSERT_TRUE(ReadNumber(in, value, cases[index].bytes))
        << "функция ReadNumber вернула false";
    ASSERT_EQ(value, cases[index].value)
        << "функция ReadNumber(" << cases[index].bytes
        << " байт): младший байт идёт первым, получено " << value;
  }
}

TEST_F(L0Storage, ReadNumberClearsValueFirst) {
  support::WriteFile("num.bin", ref::Bytes());
  std::ifstream in = OpenIn("num.bin");
  uint64_t value = 0xDEADBEEFull;
  EXPECT_TRUE(ReadNumber(in, value, 0))
      << "функция ReadNumber(..., 0) вернула false";
  EXPECT_EQ(value, 0u)
      << "функция ReadNumber: обязана обнулить value до чтения, иначе в числе"
         " остаётся мусор вызывающего";
}

TEST_F(L0Storage, ReadNumberFailsOnShortStream) {
  ref::Bytes raw = ref::EncodedNumber(0x1234u, 2);
  raw.resize(raw.size() - 1);
  support::WriteFile("num.bin", raw);
  std::ifstream in = OpenIn("num.bin");
  uint64_t value = 0;
  EXPECT_FALSE(ReadNumber(in, value, 2))
      << "функция ReadNumber: второй байт недочитан, обязана вернуть false";
}

// --- WriteHeaderArchive / ReadHeaderArchive / RewriteFileCount ------------

TEST_F(L0Storage, WriteHeaderArchiveBytes) {
  const uint32_t counts[] = {0, 1, 2, 255, 256, 0x12345678u, 0xFFFFFFFFu};
  for (std::size_t index = 0; index < sizeof(counts) / sizeof(counts[0]);
       ++index) {
    {
      std::ofstream out = OpenOut("head.bin");
      ASSERT_TRUE(WriteHeaderArchive(out, counts[index]))
          << "функция WriteHeaderArchive вернула false";
    }
    ASSERT_TRUE(
        support::BytesEqual(Written("head.bin"), ref::Header(counts[index])))
        << "функция WriteHeaderArchive(" << counts[index]
        << "): сигнатура HAF1 четырьмя блоками, затем число файлов четырьмя"
           " блоками, младший байт первым";
  }
}

TEST_F(L0Storage, ReadHeaderArchiveAcceptsOwnHeader) {
  const uint32_t counts[] = {0, 1, 300, 0x12345678u, 0xFFFFFFFFu};
  for (std::size_t index = 0; index < sizeof(counts) / sizeof(counts[0]);
       ++index) {
    support::WriteFile("head.bin", ref::Header(counts[index]));
    std::ifstream in = OpenIn("head.bin");
    uint32_t file_count = 7;
    ASSERT_TRUE(ReadHeaderArchive(in, file_count))
        << "функция ReadHeaderArchive: собственный заголовок архива не принят";
    ASSERT_EQ(file_count, counts[index])
        << "функция ReadHeaderArchive: число файлов прочитано неверно";
  }
}

TEST_F(L0Storage, ReadHeaderArchiveRejectsForeignSignature) {
  const std::string magic = "HAF1";
  for (int position = 0; position < 4; ++position) {
    ref::Bytes raw;
    for (int index = 0; index < 4; ++index) {
      const char byte = index == position ? 'X' : magic[index];
      ref::Append(raw, ref::EncodedByte(static_cast<unsigned char>(byte)));
    }
    ref::Append(raw, ref::EncodedNumber(1, 4));
    support::WriteFile("head.bin", raw);
    std::ifstream in = OpenIn("head.bin");
    uint32_t file_count = 0;
    ASSERT_FALSE(ReadHeaderArchive(in, file_count))
        << "функция ReadHeaderArchive: байт " << position
        << " сигнатуры заменён на 'X', а заголовок принят — проверка сигнатуры"
           " обязана ловить каждый из четырёх байтов";
  }
}

TEST_F(L0Storage, ReadHeaderArchiveRejectsShortFile) {
  for (int keep = 0; keep < 15; keep += 3) {
    ref::Bytes raw = ref::Header(1);
    raw.resize(static_cast<std::size_t>(keep));
    support::WriteFile("head.bin", raw);
    std::ifstream in = OpenIn("head.bin");
    uint32_t file_count = 0;
    ASSERT_FALSE(ReadHeaderArchive(in, file_count))
        << "функция ReadHeaderArchive: в файле всего " << keep
        << " байт(ов), заголовок обязан быть отвергнут";
  }
}

TEST_F(L0Storage, RewriteFileCountWritesOverTheCountField) {
  const ref::Bytes before = ref::Archive(
      std::vector<ref::Item>(1, ref::Item{"a.txt", support::Pattern(20, 2)}), 8);
  support::WriteFile("arc.haf", before);
  {
    std::ofstream out("arc.haf", std::ios::in | std::ios::out | std::ios::binary);
    ASSERT_TRUE(out) << "не удалось открыть архив на запись";
    ASSERT_TRUE(RewriteFileCount(out, 42))
        << "функция RewriteFileCount вернула false";
  }
  ref::Bytes expected = before;
  const ref::Bytes field = ref::EncodedNumber(42, 4);
  for (std::size_t index = 0; index < field.size(); ++index) {
    expected[static_cast<std::size_t>(ref::FileCountOffset()) + index] =
        field[index];
  }
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"), expected))
      << "функция RewriteFileCount: обязана встать на смещение "
      << ref::FileCountOffset() << " (4 блока сигнатуры по "
      << CountBlockBytes(1) << " байт(а)) и переписать только поле счётчика";
}

// --- WriteInfoFile / ReadInfoFile ----------------------------------------

TEST_F(L0Storage, WriteInfoFileBytes) {
  struct Case {
    const char* name;
    uint64_t size;
    uint32_t block_size;
  };
  const Case cases[] = {{"a", 0, 1},
                        {"a.txt", 20, 8},
                        {"long name with spaces.bin", 0x0123456789ABull, 4096},
                        {"\x01\xff", 1, 2}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    File info;
    info.name = cases[index].name;
    info.size = cases[index].size;
    info.block_size = cases[index].block_size;
    {
      std::ofstream out = OpenOut("info.bin");
      ASSERT_TRUE(WriteInfoFile(out, info))
          << "функция WriteInfoFile вернула false для имени " << info.name;
    }
    ASSERT_TRUE(support::BytesEqual(
        Written("info.bin"),
        ref::Info(info.name, info.size, info.block_size)))
        << "функция WriteInfoFile: порядок полей — длина имени (2 байта), имя,"
           " размер (8 байт), размер блока (2 байта), всё little-endian";
  }
}

TEST_F(L0Storage, WriteInfoFileRejectsBadNames) {
  File empty;
  empty.name = "";
  {
    std::ofstream out = OpenOut("info.bin");
    EXPECT_FALSE(WriteInfoFile(out, empty))
        << "функция WriteInfoFile: пустое имя записать нельзя, длина имени 0 —"
           " это признак битого архива при чтении";
  }
  File huge;
  huge.name = std::string(65536, 'a');
  {
    std::ofstream out = OpenOut("info2.bin");
    EXPECT_FALSE(WriteInfoFile(out, huge))
        << "функция WriteInfoFile: длина имени пишется в два байта, 65536"
           " символов туда не влезают";
  }
  File limit;
  limit.name = std::string(65535, 'a');
  {
    std::ofstream out = OpenOut("info3.bin");
    EXPECT_TRUE(WriteInfoFile(out, limit))
        << "функция WriteInfoFile: 65535 символов — ещё допустимая длина";
  }
}

TEST_F(L0Storage, ReadInfoFileReadsOwnFields) {
  File info;
  info.name = "some name.txt";
  info.size = 0x0123456789ABull;
  info.block_size = 4096;
  support::WriteFile("info.bin", ref::Info(info.name, info.size, info.block_size));
  std::ifstream in = OpenIn("info.bin");
  File read;
  read.name = "garbage";
  ASSERT_TRUE(ReadInfoFile(in, read))
      << "функция ReadInfoFile: собственная запись о файле не прочиталась";
  EXPECT_EQ(read.name, info.name)
      << "функция ReadInfoFile: имя прочитано неверно (обязана очистить старое"
         " значение перед чтением)";
  EXPECT_EQ(read.size, info.size)
      << "функция ReadInfoFile: размер файла прочитан неверно";
  EXPECT_EQ(read.block_size, info.block_size)
      << "функция ReadInfoFile: размер блока прочитан неверно";
}

TEST_F(L0Storage, ReadInfoFileRejectsBadFields) {
  support::WriteFile("zero.bin", ref::Info("", 0, 8));
  {
    std::ifstream in = OpenIn("zero.bin");
    File info;
    EXPECT_FALSE(ReadInfoFile(in, info))
        << "функция ReadInfoFile: длина имени 0 — битая запись";
  }
  support::WriteFile("bs0.bin", ref::Info("a", 1, 0));
  {
    std::ifstream in = OpenIn("bs0.bin");
    File info;
    EXPECT_FALSE(ReadInfoFile(in, info))
        << "функция ReadInfoFile: размер блока 0 — битая запись";
  }
  support::WriteFile("bs_big.bin", ref::Info("a", 1, kMaxBlockSize + 1));
  {
    std::ifstream in = OpenIn("bs_big.bin");
    File info;
    EXPECT_FALSE(ReadInfoFile(in, info))
        << "функция ReadInfoFile: размер блока больше kMaxBlockSize = "
        << kMaxBlockSize << " — битая запись";
  }
  support::WriteFile("bs_max.bin", ref::Info("a", 1, kMaxBlockSize));
  {
    std::ifstream in = OpenIn("bs_max.bin");
    File info;
    EXPECT_TRUE(ReadInfoFile(in, info))
        << "функция ReadInfoFile: размер блока ровно kMaxBlockSize допустим";
  }
  // Обрыв в каждом из четырёх полей записи по очереди: длина имени, имя,
  // размер файла, размер блока.
  const ref::Bytes whole = ref::Info("abcdef", 1, 8);
  const std::size_t block = static_cast<std::size_t>(CountBlockBytes(1));
  const std::size_t cuts[] = {block,                      // посреди длины имени
                              3 * block,                  // посреди имени
                              2 * block + 6 * block + 2,  // посреди размера
                              whole.size() - block};      // посреди блока
  for (std::size_t index = 0; index < sizeof(cuts) / sizeof(cuts[0]); ++index) {
    ref::Bytes cut = whole;
    cut.resize(cuts[index]);
    support::WriteFile("cut.bin", cut);
    std::ifstream in = OpenIn("cut.bin");
    File info;
    ASSERT_FALSE(ReadInfoFile(in, info))
        << "функция ReadInfoFile: запись обрезана на " << cuts[index]
        << " байт(ах) из " << whole.size()
        << " — недочитанное поле обязано ронять чтение записи, иначе дальше"
           " читается мусор";
  }
}

// --- сломанный поток вывода ------------------------------------------------

TEST_F(L0Storage, WritersReportBrokenOutputStream) {
  // Поток, в который больше нельзя писать: каждая функция записи обязана
  // заметить это и вернуть false, а не отчитаться об успехе.
  support::WriteFile("src.bin", support::Pattern(40, 15));
  File info;
  info.name = "a.txt";
  info.size = 40;
  info.block_size = 8;
  {
    std::ofstream out = OpenOut("x1.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(WriteByte(out, 7))
        << "функция WriteByte: поток вывода сломан, обязана вернуть false";
  }
  {
    std::ofstream out = OpenOut("x2.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(WriteNumber(out, 7, 4))
        << "функция WriteNumber: первый же WriteByte не прошёл, обязана"
           " вернуть false";
  }
  {
    std::ofstream out = OpenOut("x3.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(WriteHeaderArchive(out, 1))
        << "функция WriteHeaderArchive: поток вывода сломан, обязана вернуть"
           " false";
  }
  {
    std::ofstream out = OpenOut("x4.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(WriteInfoFile(out, info))
        << "функция WriteInfoFile: поток вывода сломан, обязана вернуть false";
  }
  {
    std::ofstream out = OpenOut("x5.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(WriteFile(out, "src.bin", 8))
        << "функция WriteFile: поток вывода сломан, обязана вернуть false";
  }
  {
    std::ofstream out = OpenOut("x6.bin");
    out.setstate(std::ios::badbit);
    EXPECT_FALSE(RewriteFileCount(out, 3))
        << "функция RewriteFileCount: поток вывода сломан, обязана вернуть"
           " false";
  }
}

// --- NextBlockSize --------------------------------------------------------

TEST_F(L0Storage, NextBlockSizeTakesTheSmaller) {
  for (uint64_t left = 0; left <= 40; ++left) {
    for (std::size_t block_size = 1; block_size <= 9; ++block_size) {
      const std::size_t expected =
          left < block_size ? static_cast<std::size_t>(left) : block_size;
      ASSERT_EQ(NextBlockSize(left, block_size), expected)
          << "функция NextBlockSize(" << left << ", " << block_size
          << "): последний кусок файла короче блока, остальные равны блоку";
    }
  }
}

// --- WriteFile ------------------------------------------------------------

TEST_F(L0Storage, WriteFileMatchesReference) {
  const uint64_t sizes[] = {0, 1, 7, 8, 9, 16, 17, 100};
  const std::size_t block_sizes[] = {1, 3, 8, 16};
  for (std::size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
         ++b) {
      const ref::Bytes data = support::Pattern(sizes[s], 5);
      support::WriteFile("src.bin", data);
      {
        std::ofstream out = OpenOut("out.bin");
        ASSERT_TRUE(WriteFile(out, "src.bin", block_sizes[b]))
            << "функция WriteFile вернула false для " << sizes[s]
            << " байт(ов) и блока " << block_sizes[b];
      }
      ASSERT_TRUE(support::BytesEqual(
          Written("out.bin"),
          ref::EncodedData(data, static_cast<uint32_t>(block_sizes[b]))))
          << "функция WriteFile: " << sizes[s] << " байт(ов) данных блоками по "
          << block_sizes[b]
          << " — файл режется на куски по block_size, последний кусок короче,"
             " каждый кусок кодируется отдельно";
    }
  }
}

TEST_F(L0Storage, WriteFileFailsOnMissingSource) {
  std::ofstream out = OpenOut("out.bin");
  EXPECT_FALSE(WriteFile(out, "no_such_file.bin", 8))
      << "функция WriteFile: исходного файла нет, обязана вернуть false";
}

// --- ExtractFile ----------------------------------------------------------

TEST_F(L0Storage, ExtractFileRestoresData) {
  const uint64_t sizes[] = {0, 1, 8, 9, 100};
  const uint32_t block_sizes[] = {1, 3, 8};
  for (std::size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
         ++b) {
      const ref::Bytes data = support::Pattern(sizes[s], 6);
      support::WriteFile("enc.bin", ref::EncodedData(data, block_sizes[b]));
      File info;
      info.name = "x";
      info.size = sizes[s];
      info.block_size = block_sizes[b];
      {
        std::ifstream in = OpenIn("enc.bin");
        std::ofstream out = OpenOut("plain.bin");
        ASSERT_TRUE(ExtractFile(in, out, info))
            << "функция ExtractFile вернула false для " << sizes[s]
            << " байт(ов) и блока " << block_sizes[b];
      }
      ASSERT_TRUE(support::BytesEqual(Written("plain.bin"), data))
          << "функция ExtractFile: " << sizes[s] << " байт(ов) блоками по "
          << block_sizes[b] << " восстановились неверно";
    }
  }
}

TEST_F(L0Storage, ExtractFileFailsOnTruncatedStream) {
  const ref::Bytes data = support::Pattern(24, 7);
  ref::Bytes encoded = ref::EncodedData(data, 8);
  encoded.resize(encoded.size() - 3);
  support::WriteFile("enc.bin", encoded);
  File info;
  info.size = 24;
  info.block_size = 8;
  std::ifstream in = OpenIn("enc.bin");
  std::ofstream out = OpenOut("plain.bin");
  EXPECT_FALSE(ExtractFile(in, out, info))
      << "функция ExtractFile: последний блок недочитан, обязана вернуть false";
}

TEST_F(L0Storage, ExtractFileFailsOnDoubleError) {
  const ref::Bytes data = support::Pattern(8, 8);
  ref::Bytes encoded = ref::EncodedData(data, 8);
  support::FlipBit(encoded, 1);
  support::FlipBit(encoded, 4);
  support::WriteFile("enc.bin", encoded);
  File info;
  info.size = 8;
  info.block_size = 8;
  std::ifstream in = OpenIn("enc.bin");
  std::ofstream out = OpenOut("plain.bin");
  EXPECT_FALSE(ExtractFile(in, out, info))
      << "функция ExtractFile: двойная ошибка в блоке данных обязана ронять"
         " распаковку, а не выдавать мусор";
}

TEST_F(L0Storage, ExtractFileRepairsSingleError) {
  const ref::Bytes data = support::Pattern(16, 9);
  for (uint64_t bit = 0; bit < 24; ++bit) {
    ref::Bytes encoded = ref::EncodedData(data, 8);
    support::FlipBit(encoded, bit);
    support::WriteFile("enc.bin", encoded);
    File info;
    info.size = 16;
    info.block_size = 8;
    {
      std::ifstream in = OpenIn("enc.bin");
      std::ofstream out = OpenOut("plain.bin");
      ASSERT_TRUE(ExtractFile(in, out, info))
          << "функция ExtractFile: одиночная ошибка в бите " << bit
          << " обязана исправляться";
    }
    ASSERT_TRUE(support::BytesEqual(Written("plain.bin"), data))
        << "функция ExtractFile: после исправления бита " << bit
        << " данные не совпали";
  }
}

// --- NextFile -------------------------------------------------------------

TEST_F(L0Storage, NextFileSkipsExactlyTheEncodedSize) {
  const uint64_t sizes[] = {0, 1, 8, 9, 100};
  const uint32_t block_sizes[] = {1, 3, 8};
  for (std::size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
         ++b) {
      const ref::Bytes data = support::Pattern(sizes[s], 10);
      ref::Bytes raw = ref::EncodedData(data, block_sizes[b]);
      const ref::Bytes tail = ref::FromString("TAIL");
      const std::size_t skip = raw.size();
      ref::Append(raw, tail);
      support::WriteFile("enc.bin", raw);
      File info;
      info.size = sizes[s];
      info.block_size = block_sizes[b];
      std::ifstream in = OpenIn("enc.bin");
      ASSERT_TRUE(NextFile(in, info))
          << "функция NextFile вернула false для " << sizes[s]
          << " байт(ов) и блока " << block_sizes[b];
      ASSERT_EQ(static_cast<std::size_t>(in.tellg()), skip)
          << "функция NextFile: при " << sizes[s] << " байт(ах) данных блоками"
             " по " << block_sizes[b] << " нужно перешагнуть ровно " << skip
          << " байт(а)";
    }
  }
}

TEST_F(L0Storage, NextFileFailsOnBrokenStream) {
  support::WriteFile("enc.bin", support::Pattern(4, 11));
  std::ifstream in = OpenIn("enc.bin");
  char buffer[32];
  in.read(buffer, sizeof(buffer));  // недочитали: failbit
  File info;
  info.size = 8;
  info.block_size = 8;
  EXPECT_FALSE(NextFile(in, info))
      << "функция NextFile: поток уже сломан, перемотка не удалась — обязана"
         " вернуть false, а не делать вид, что запись пропущена";
}

// --- CopyFile -------------------------------------------------------------

TEST_F(L0Storage, CopyFileCopiesEncodedBytesVerbatim) {
  const ref::Bytes data = support::Pattern(37, 12);
  ref::Bytes raw = ref::EncodedData(data, 8);
  const std::size_t encoded_size = raw.size();
  ref::Append(raw, ref::FromString("TAIL"));
  support::WriteFile("enc.bin", raw);
  File info;
  info.size = 37;
  info.block_size = 8;
  {
    std::ifstream in = OpenIn("enc.bin");
    std::ofstream out = OpenOut("copy.bin");
    ASSERT_TRUE(CopyFile(in, out, info)) << "функция CopyFile вернула false";
    ASSERT_EQ(static_cast<std::size_t>(in.tellg()), encoded_size)
        << "функция CopyFile: после копирования поток ввода обязан стоять сразу"
           " за данными файла";
  }
  ref::Bytes expected = ref::EncodedData(data, 8);
  EXPECT_TRUE(support::BytesEqual(Written("copy.bin"), expected))
      << "функция CopyFile: данные переносятся закодированными, без"
         " перекодирования";
}

TEST_F(L0Storage, CopyFileFailsOnTruncatedStream) {
  ref::Bytes raw = ref::EncodedData(support::Pattern(16, 13), 8);
  raw.resize(raw.size() - 2);
  support::WriteFile("enc.bin", raw);
  File info;
  info.size = 16;
  info.block_size = 8;
  std::ifstream in = OpenIn("enc.bin");
  std::ofstream out = OpenOut("copy.bin");
  EXPECT_FALSE(CopyFile(in, out, info))
      << "функция CopyFile: данных меньше обещанного, обязана вернуть false";
}

// --- CopyRest -------------------------------------------------------------

TEST_F(L0Storage, CopyRestCopiesFromCurrentPosition) {
  const uint64_t sizes[] = {0, 1, 1000, 65535, 65536, 65537, 200000};
  for (std::size_t index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index) {
    const uint64_t size = support::FastMode() && sizes[index] > 70000
                              ? 70000
                              : sizes[index];
    ref::Bytes raw = ref::FromString("SKIPME");
    const ref::Bytes tail = support::Pattern(size, 14);
    ref::Append(raw, tail);
    support::WriteFile("src.bin", raw);
    {
      std::ifstream in = OpenIn("src.bin");
      in.seekg(6, std::ios::beg);
      std::ofstream out = OpenOut("dst.bin");
      ASSERT_TRUE(CopyRest(in, out)) << "функция CopyRest вернула false";
    }
    ASSERT_TRUE(support::BytesEqual(Written("dst.bin"), tail))
        << "функция CopyRest: " << size
        << " байт(ов) от текущей позиции до конца потока скопировались неверно"
           " (буфер чтения 65536 байт, проверяются границы вокруг него)";
  }
}

TEST_F(L0Storage, CopyRestOnEmptyTail) {
  support::WriteFile("src.bin", ref::FromString("ABC"));
  {
    std::ifstream in = OpenIn("src.bin");
    in.seekg(3, std::ios::beg);
    std::ofstream out = OpenOut("dst.bin");
    ASSERT_TRUE(CopyRest(in, out));
  }
  EXPECT_TRUE(Written("dst.bin").empty())
      << "функция CopyRest: копировать нечего, выход обязан остаться пустым";
}
