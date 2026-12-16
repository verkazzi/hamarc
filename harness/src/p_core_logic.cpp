// Слой 0: внутренние функции lib/core_logic.cpp по одной.
// Файл лабы подключается целиком: IsGoodBlockSize, FindName, AllFound, AddFile
// и DeleteToTemp в заголовке не объявлены. Программа линкует storage.cpp и
// hamming.cpp, но не core_logic.cpp.

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "core_logic.cpp"  // NOLINT

namespace {

class L0Core : public support::TempTest {};

OptionStruct Opt(const std::string& archive,
                 const std::vector<std::string>& files) {
  OptionStruct opt;
  opt.archive_name_ = archive;
  opt.file_names_ = files;
  return opt;
}

}  // namespace

// --- IsGoodBlockSize ------------------------------------------------------

TEST_F(L0Core, IsGoodBlockSizeBoundaries) {
  EXPECT_FALSE(IsGoodBlockSize(0))
      << "функция IsGoodBlockSize(0): блок нулевой длины — не размер";
  EXPECT_TRUE(IsGoodBlockSize(1))
      << "функция IsGoodBlockSize(1): один байт на блок допустим";
  EXPECT_TRUE(IsGoodBlockSize(8))
      << "функция IsGoodBlockSize(8): значение по умолчанию";
  EXPECT_TRUE(IsGoodBlockSize(kMaxBlockSize))
      << "функция IsGoodBlockSize(kMaxBlockSize): верхняя граница включительно";
  EXPECT_FALSE(IsGoodBlockSize(kMaxBlockSize + 1))
      << "функция IsGoodBlockSize(kMaxBlockSize + 1): за верхней границей";
  EXPECT_FALSE(IsGoodBlockSize(100000))
      << "функция IsGoodBlockSize(100000): далеко за верхней границей";
}

// --- FindName -------------------------------------------------------------

TEST_F(L0Core, FindNameReturnsIndexOrMinusOne) {
  const OptionStruct opt = Opt("a.haf", {"one.txt", "two.txt", "three.txt"});
  EXPECT_EQ(FindName(opt, "one.txt"), 0)
      << "функция FindName: \"one.txt\" стоит в списке первым";
  EXPECT_EQ(FindName(opt, "two.txt"), 1)
      << "функция FindName: \"two.txt\" стоит в списке вторым";
  EXPECT_EQ(FindName(opt, "three.txt"), 2)
      << "функция FindName: \"three.txt\" стоит в списке третьим";
  EXPECT_EQ(FindName(opt, "four.txt"), -1)
      << "функция FindName: имени в списке нет, ответ -1";
  EXPECT_EQ(FindName(opt, "one"), -1)
      << "функция FindName: сравнение имён точное, а не по префиксу";
  EXPECT_EQ(FindName(opt, "ONE.TXT"), -1)
      << "функция FindName: сравнение имён чувствительно к регистру";
  EXPECT_EQ(FindName(opt, ""), -1)
      << "функция FindName: пустого имени в списке нет";
  EXPECT_EQ(FindName(Opt("a.haf", {}), "one.txt"), -1)
      << "функция FindName: список пуст, ответ -1";
}

TEST_F(L0Core, FindNameReturnsFirstMatch) {
  const OptionStruct opt = Opt("a.haf", {"x", "y", "x"});
  EXPECT_EQ(FindName(opt, "x"), 0)
      << "функция FindName: при повторе возвращается первое вхождение";
}

// --- AllFound -------------------------------------------------------------

TEST_F(L0Core, AllFoundOnEveryShortMask) {
  EXPECT_TRUE(AllFound(std::vector<bool>()))
      << "функция AllFound: пустой список — искать было нечего, значит всё"
         " найдено";
  for (int size = 1; size <= 8; ++size) {
    for (int mask = 0; mask < (1 << size); ++mask) {
      std::vector<bool> found;
      bool expected = true;
      for (int index = 0; index < size; ++index) {
        const bool value = ((mask >> index) & 1) != 0;
        found.push_back(value);
        expected = expected && value;
      }
      ASSERT_EQ(AllFound(found), expected)
          << "функция AllFound: список длины " << size << ", маска " << mask
          << " — должна вернуть " << (expected ? "true" : "false");
    }
  }
}

// --- AddFile --------------------------------------------------------------

TEST_F(L0Core, AddFileWritesInfoThenData) {
  const uint64_t sizes[] = {0, 1, 8, 9, 100};
  const std::size_t block_sizes[] = {1, 3, 8};
  for (std::size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
         ++b) {
      const ref::Bytes data = support::Pattern(sizes[s], 21);
      support::WriteFile("src.bin", data);
      {
        std::ofstream out("entry.bin", std::ios::binary | std::ios::trunc);
        ASSERT_TRUE(AddFile(out, "src.bin", block_sizes[b]))
            << "функция AddFile вернула false для " << sizes[s]
            << " байт(ов) и блока " << block_sizes[b];
      }
      ASSERT_TRUE(support::BytesEqual(
          support::ReadFile("entry.bin"),
          ref::Entry("src.bin", data, static_cast<uint32_t>(block_sizes[b]))))
          << "функция AddFile: сначала запись о файле (имя, размер, размер"
             " блока), потом данные. " << sizes[s] << " байт(ов), блок "
          << block_sizes[b];
    }
  }
}

TEST_F(L0Core, AddFileStoresBaseNameOnly) {
  std::filesystem::create_directories("sub/deep");
  support::WriteFile("sub/deep/inner.txt", ref::FromString("data"));
  {
    std::ofstream out("entry.bin", std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(AddFile(out, "sub/deep/inner.txt", 8))
        << "функция AddFile вернула false";
  }
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("entry.bin"),
                                  ref::Entry("inner.txt",
                                             ref::FromString("data"), 8)))
      << "функция AddFile: в архив попадает только имя файла без каталогов";
}

TEST_F(L0Core, AddFileFailsOnMissingSource) {
  std::ofstream out("entry.bin", std::ios::binary | std::ios::trunc);
  EXPECT_FALSE(AddFile(out, "no_such_file.bin", 8))
      << "функция AddFile: исходного файла нет, обязана вернуть false";
}

TEST_F(L0Core, AddFileStoresRealSize) {
  support::WriteFile("src.bin", support::Pattern(1234, 22));
  {
    std::ofstream out("entry.bin", std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(AddFile(out, "src.bin", 8));
  }
  const ref::Bytes written = support::ReadFile("entry.bin");
  const ref::Bytes expected =
      ref::Entry("src.bin", support::Pattern(1234, 22), 8);
  EXPECT_TRUE(support::BytesEqual(written, expected))
      << "функция AddFile: размер файла в записи берётся из tellg после"
         " перемотки в конец";
}

// --- DeleteToTemp ---------------------------------------------------------

TEST_F(L0Core, DeleteToTempKeepsOnlyTheRest) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(10, 31)});
  items.push_back(ref::Item{"b.txt", support::Pattern(20, 32)});
  items.push_back(ref::Item{"c.txt", support::Pattern(30, 33)});
  support::WriteFile("in.haf", ref::Archive(items, 8));

  const OptionStruct opt = Opt("in.haf", {"b.txt"});
  ASSERT_TRUE(DeleteToTemp(opt, "out.haf"))
      << "функция DeleteToTemp вернула false, хотя b.txt в архиве есть";

  std::vector<ref::Item> rest;
  rest.push_back(items[0]);
  rest.push_back(items[2]);
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.haf"),
                                  ref::Archive(rest, 8)))
      << "функция DeleteToTemp: во временный архив переносятся все записи,"
         " кроме удаляемых, и счётчик переписывается на новое число";
}

TEST_F(L0Core, DeleteToTempFailsWhenNameIsMissing) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(10, 41)});
  support::WriteFile("in.haf", ref::Archive(items, 8));
  const OptionStruct opt = Opt("in.haf", {"a.txt", "ghost.txt"});
  EXPECT_FALSE(DeleteToTemp(opt, "out.haf"))
      << "функция DeleteToTemp: имени ghost.txt в архиве нет, операция обязана"
         " провалиться (проверка AllFound)";
}

TEST_F(L0Core, DeleteToTempFailsOnMissingArchive) {
  const OptionStruct opt = Opt("no_such.haf", {"a.txt"});
  EXPECT_FALSE(DeleteToTemp(opt, "out.haf"))
      << "функция DeleteToTemp: исходного архива нет, обязана вернуть false";
}

TEST_F(L0Core, DeleteToTempFailsOnTruncatedRecord) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(10, 61)});
  items.push_back(ref::Item{"b.txt", support::Pattern(20, 62)});
  ref::Bytes raw = ref::Archive(items, 8);
  // Обрываем архив внутри второй записи: счётчик обещает два файла.
  raw.resize(ref::Header(2).size() + ref::Entry("a.txt", items[0].data, 8).size() +
             4);
  support::WriteFile("in.haf", raw);
  const OptionStruct opt = Opt("in.haf", {"a.txt"});
  EXPECT_FALSE(DeleteToTemp(opt, "out.haf"))
      << "функция DeleteToTemp: вторая запись обрезана, ReadInfoFile не"
         " прошла — операция обязана провалиться";
}

TEST_F(L0Core, DeleteToTempFailsOnTruncatedData) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(10, 63)});
  items.push_back(ref::Item{"b.txt", support::Pattern(40, 64)});
  ref::Bytes raw = ref::Archive(items, 8);
  // Запись о втором файле цела, а его данные обрезаны: падать должен CopyFile.
  raw.resize(raw.size() - 5);
  support::WriteFile("in.haf", raw);
  const OptionStruct opt = Opt("in.haf", {"a.txt"});
  EXPECT_FALSE(DeleteToTemp(opt, "out.haf"))
      << "функция DeleteToTemp: данные сохраняемой записи обрезаны, CopyFile не"
         " прошла — операция обязана провалиться, а не обрезать архив молча";
}

TEST_F(L0Core, DeleteToTempDeletesEverything) {
  std::vector<ref::Item> items;
  items.push_back(ref::Item{"a.txt", support::Pattern(10, 51)});
  items.push_back(ref::Item{"b.txt", support::Pattern(11, 52)});
  support::WriteFile("in.haf", ref::Archive(items, 8));
  const OptionStruct opt = Opt("in.haf", {"a.txt", "b.txt"});
  ASSERT_TRUE(DeleteToTemp(opt, "out.haf"));
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.haf"),
                                  ref::Archive(std::vector<ref::Item>(), 8)))
      << "функция DeleteToTemp: удалили всё — остаётся заголовок с нулём";
}
