// Слой 2: формат архива на диске, через публичный заголовок storage.h.
// Здесь проверяется сборка функций друг с другом: позиции потоков переходят от
// записи к записи, а байты архива сверяются с независимым эталоном.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "hamming.h"
#include "storage.h"

#include "support.h"

namespace {

class L2Storage : public support::TempTest {};

File MakeInfo(const std::string& name, uint64_t size, uint32_t block_size) {
  File info;
  info.name = name;
  info.size = size;
  info.block_size = block_size;
  return info;
}

// Архив, собранный только средствами лабы.
void BuildWithLab(const std::string& path, const std::vector<ref::Item>& items,
                  uint32_t block_size) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  ASSERT_TRUE(WriteHeaderArchive(out, static_cast<uint32_t>(items.size())));
  for (std::size_t index = 0; index < items.size(); ++index) {
    support::WriteFile("plain_" + items[index].name, items[index].data);
    ASSERT_TRUE(WriteInfoFile(
        out, MakeInfo(items[index].name, items[index].data.size(), block_size)));
    ASSERT_TRUE(WriteFile(out, "plain_" + items[index].name, block_size));
  }
}

}  // namespace

TEST_F(L2Storage, ArchiveBytesMatchReference) {
  const uint32_t block_sizes[] = {1, 3, 8, 64};
  for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
       ++b) {
    std::vector<ref::Item> items;
    items.push_back(ref::Item{"a.txt", support::Pattern(0, 1)});
    items.push_back(ref::Item{"b.bin", support::Pattern(1, 2)});
    items.push_back(ref::Item{"c", support::Pattern(37, 3)});
    items.push_back(ref::Item{"d.dat", support::Pattern(64, 4)});
    BuildWithLab("lab.haf", items, block_sizes[b]);
    ASSERT_TRUE(support::BytesEqual(support::ReadFile("lab.haf"),
                                    ref::Archive(items, block_sizes[b])))
        << "архив из четырёх файлов блоками по " << block_sizes[b]
        << " байт(ов) не совпал с эталоном побайтово";
  }
}

TEST_F(L2Storage, HeaderIsExactlyFourSignatureAndFourCountBlocks) {
  {
    std::ofstream out("head.bin", std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(WriteHeaderArchive(out, 1));
  }
  const int expected = 8 * CountBlockBytes(1);
  EXPECT_EQ(static_cast<int>(support::ReadFile("head.bin").size()), expected)
      << "заголовок архива это 8 служебных байт (HAF1 и счётчик), каждый в"
         " своём блоке Хэмминга: " << expected << " байт(а) на диске";
  EXPECT_EQ(ref::FileCountOffset(), 4 * CountBlockBytes(1))
      << "поле счётчика начинается сразу за четырьмя блоками сигнатуры";
}

TEST_F(L2Storage, ReadBackEveryEntryInOrder) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"one.txt", support::Pattern(10, 11)});
  items.push_back(ref::Item{"two.txt", support::Pattern(0, 12)});
  items.push_back(ref::Item{"three.txt", support::Pattern(100, 13)});
  support::WriteFile("arc.haf", ref::Archive(items, 8));

  std::ifstream in("arc.haf", std::ios::binary);
  uint32_t file_count = 0;
  ASSERT_TRUE(ReadHeaderArchive(in, file_count));
  ASSERT_EQ(file_count, items.size())
      << "ReadHeaderArchive вернула не то число файлов";
  for (std::size_t index = 0; index < items.size(); ++index) {
    File info;
    ASSERT_TRUE(ReadInfoFile(in, info))
        << "ReadInfoFile не прочитала запись номер " << index
        << ": поток встал не туда после предыдущей записи";
    ASSERT_EQ(info.name, items[index].name)
        << "запись номер " << index << ": имя прочитано неверно";
    ASSERT_EQ(info.size, items[index].data.size())
        << "запись номер " << index << ": размер прочитан неверно";
    std::ofstream out("got_" + info.name, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(ExtractFile(in, out, info))
        << "ExtractFile не распаковала запись номер " << index;
    out.close();
    ASSERT_TRUE(support::BytesEqual(support::ReadFile("got_" + info.name),
                                    items[index].data))
        << "запись номер " << index << ": данные восстановлены неверно";
  }
  in.peek();
  EXPECT_TRUE(in.eof())
      << "после последней записи поток обязан стоять ровно в конце архива:"
         " иначе сбиты размеры блоков где-то в цепочке";
}

TEST_F(L2Storage, SkipAndCopyLeaveTheSamePosition) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"one.txt", support::Pattern(45, 21)});
  support::WriteFile("arc.haf", ref::Archive(items, 8));

  std::streampos after_skip = 0;
  {
    std::ifstream in("arc.haf", std::ios::binary);
    uint32_t file_count = 0;
    ASSERT_TRUE(ReadHeaderArchive(in, file_count));
    File info;
    ASSERT_TRUE(ReadInfoFile(in, info));
    ASSERT_TRUE(NextFile(in, info));
    after_skip = in.tellg();
  }
  std::streampos after_copy = 0;
  {
    std::ifstream in("arc.haf", std::ios::binary);
    std::ofstream out("copy.bin", std::ios::binary | std::ios::trunc);
    uint32_t file_count = 0;
    ASSERT_TRUE(ReadHeaderArchive(in, file_count));
    File info;
    ASSERT_TRUE(ReadInfoFile(in, info));
    ASSERT_TRUE(CopyFile(in, out, info));
    after_copy = in.tellg();
  }
  EXPECT_EQ(after_skip, after_copy)
      << "NextFile и CopyFile обязаны проходить ровно одинаковое число байт:"
         " иначе --delete и --list разъезжаются на одном и том же архиве";
  EXPECT_EQ(static_cast<std::size_t>(after_skip),
            std::filesystem::file_size("arc.haf"))
      << "после единственной записи обе функции обязаны встать в конец архива";
}

TEST_F(L2Storage, SingleBitErrorAnywhereInHeaderIsRepaired) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(8, 31)});
  const ref::Bytes clean = ref::Archive(items, 8);
  const uint64_t header_bits =
      static_cast<uint64_t>(ref::Info("a.txt", 8, 8).size() +
                            static_cast<std::size_t>(8 * CountBlockBytes(1))) *
      8;
  const std::vector<uint64_t> points = support::Pick(header_bits, 64, 8);
  for (std::size_t index = 0; index < points.size(); ++index) {
    ref::Bytes broken = clean;
    support::FlipBit(broken, points[index]);
    support::WriteFile("arc.haf", broken);
    std::ifstream in("arc.haf", std::ios::binary);
    uint32_t file_count = 0;
    ASSERT_TRUE(ReadHeaderArchive(in, file_count))
        << "одиночная ошибка в бите " << points[index]
        << " служебной части архива обязана исправляться кодом Хэмминга";
    ASSERT_EQ(file_count, 1u)
        << "одиночная ошибка в бите " << points[index]
        << ": счётчик файлов восстановлен неверно";
    File info;
    ASSERT_TRUE(ReadInfoFile(in, info))
        << "одиночная ошибка в бите " << points[index]
        << ": запись о файле не прочиталась";
    ASSERT_EQ(info.name, "a.txt")
        << "одиночная ошибка в бите " << points[index]
        << ": имя файла восстановлено неверно";
    ASSERT_EQ(info.size, 8u)
        << "одиночная ошибка в бите " << points[index]
        << ": размер файла восстановлен неверно";
  }
}

TEST_F(L2Storage, DoubleBitErrorInSignatureIsNoticed) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(8, 41)});
  const ref::Bytes clean = ref::Archive(items, 8);
  const int size = ref::BlockSize(8);
  for (int left = 0; left < size; left += 3) {
    for (int right = left + 1; right < size; right += 5) {
      ref::Bytes broken = clean;
      support::FlipBit(broken, static_cast<uint64_t>(left));
      support::FlipBit(broken, static_cast<uint64_t>(right));
      support::WriteFile("arc.haf", broken);
      std::ifstream in("arc.haf", std::ios::binary);
      uint32_t file_count = 0;
      ASSERT_FALSE(ReadHeaderArchive(in, file_count))
          << "две ошибки в первом блоке сигнатуры (биты " << left << " и "
          << right << ") обязаны быть замечены";
    }
  }
}

TEST_F(L2Storage, EmptyArchiveHasOnlyAHeader) {
  {
    std::ofstream out("empty.haf", std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(WriteHeaderArchive(out, 0));
  }
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("empty.haf"),
                                  ref::Archive(std::vector<ref::Item>(), 8)))
      << "пустой архив это ровно заголовок с нулевым счётчиком";
  std::ifstream in("empty.haf", std::ios::binary);
  uint32_t file_count = 7;
  EXPECT_TRUE(ReadHeaderArchive(in, file_count));
  EXPECT_EQ(file_count, 0u) << "в пустом архиве ноль файлов";
}

TEST_F(L2Storage, BlockSizeIsStoredPerEntry) {
  // Размер блока лежит в каждой записи, и читатель обязан пользоваться именно
  // им, а не значением по умолчанию.
  const ref::Bytes data = support::Pattern(50, 51);
  support::WriteFile("arc.haf", ref::Archive(
      std::vector<ref::Item>(1, ref::Item{"a.bin", data}), 7));
  std::ifstream in("arc.haf", std::ios::binary);
  uint32_t file_count = 0;
  ASSERT_TRUE(ReadHeaderArchive(in, file_count));
  File info;
  ASSERT_TRUE(ReadInfoFile(in, info));
  ASSERT_EQ(info.block_size, 7u)
      << "размер блока записан в самой записи и обязан читаться оттуда";
  std::ofstream out("got.bin", std::ios::binary | std::ios::trunc);
  ASSERT_TRUE(ExtractFile(in, out, info));
  out.close();
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("got.bin"), data))
      << "данные, записанные блоками по 7 байт, распаковались неверно";
}
