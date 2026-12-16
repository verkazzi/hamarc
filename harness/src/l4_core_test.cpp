// Слой 4: шесть операций архиватора прямыми вызовами, через core_logic.h.
// Архивы, которые лаба пишет, сверяются с эталоном побайтово.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core_logic.h"
#include "parser.h"
#include "storage.h"

#include "support.h"

namespace {

class L4Core : public support::TempTest {};

OptionStruct Opt(const std::string& archive,
                 const std::vector<std::string>& files,
                 std::size_t data_bytes = 8) {
  OptionStruct opt;
  opt.archive_name_ = archive;
  opt.file_names_ = files;
  opt.data_bytes_ = data_bytes;
  return opt;
}

std::vector<ref::Item> Lay(const std::vector<std::string>& names,
                           const std::vector<uint64_t>& sizes) {
  std::vector<ref::Item> items;
  for (std::size_t index = 0; index < names.size(); ++index) {
    ref::Item item;
    item.name = names[index];
    item.data = support::Pattern(sizes[index], static_cast<uint32_t>(index + 1));
    support::WriteFile(item.name, item.data);
    items.push_back(item);
  }
  return items;
}

std::string Captured(bool& ok, const OptionStruct& opt) {
  std::ostringstream buffer;
  std::streambuf* saved = std::cout.rdbuf(buffer.rdbuf());
  ok = ListArchive(opt);
  std::cout.rdbuf(saved);
  return buffer.str();
}

bool Listed(const OptionStruct& opt) {
  bool ok = false;
  Captured(ok, opt);
  return ok;
}

// Архив с чужой сигнатурой: формат тот же, магия другая.
ref::Bytes ForeignArchive() {
  ref::Bytes result;
  for (int index = 0; index < 4; ++index) {
    ref::Append(result, ref::EncodedByte('X'));
  }
  ref::Append(result, ref::EncodedNumber(1, 4));
  return result;
}

}  // namespace

// --- CreateArchive --------------------------------------------------------

TEST_F(L4Core, CreateArchiveMatchesReference) {
  const std::size_t block_sizes[] = {1, 3, 8, 100};
  for (std::size_t b = 0; b < sizeof(block_sizes) / sizeof(block_sizes[0]);
       ++b) {
    const std::vector<ref::Item> items =
        Lay({"a.txt", "b.bin", "c.dat"}, {0, 1, 73});
    const OptionStruct opt =
        Opt("out.haf", {"a.txt", "b.bin", "c.dat"}, block_sizes[b]);
    ASSERT_TRUE(CreateArchive(opt))
        << "CreateArchive вернула false при блоке " << block_sizes[b];
    ASSERT_TRUE(support::BytesEqual(
        support::ReadFile("out.haf"),
        ref::Archive(items, static_cast<uint32_t>(block_sizes[b]))))
        << "архив из трёх файлов блоками по " << block_sizes[b]
        << " байт(ов) не совпал с эталоном побайтово";
  }
}

TEST_F(L4Core, CreateArchiveRejectsBadInput) {
  Lay({"a.txt"}, {10});
  EXPECT_FALSE(CreateArchive(Opt("out.haf", {})))
      << "CreateArchive: архивировать нечего, обязана вернуть false";
  EXPECT_FALSE(CreateArchive(Opt("out.haf", {"a.txt"}, 0)))
      << "CreateArchive: размер блока 0 недопустим (IsGoodBlockSize)";
  EXPECT_FALSE(CreateArchive(Opt("out.haf", {"a.txt"}, kMaxBlockSize + 1)))
      << "CreateArchive: размер блока больше kMaxBlockSize недопустим";
  EXPECT_FALSE(CreateArchive(Opt("out.haf", {"ghost.txt"})))
      << "CreateArchive: исходного файла нет, обязана вернуть false";
}

TEST_F(L4Core, CreateArchiveStoresBaseNames) {
  std::filesystem::create_directories("sub");
  const ref::Bytes data = support::Pattern(20, 7);
  support::WriteFile("sub/inner.txt", data);
  ASSERT_TRUE(CreateArchive(Opt("out.haf", {"sub/inner.txt"})));
  EXPECT_TRUE(support::BytesEqual(
      support::ReadFile("out.haf"),
      ref::Archive(std::vector<ref::Item>(1, ref::Item{"inner.txt", data}), 8)))
      << "CreateArchive: в архив кладётся имя файла без каталогов";
}

// --- ListArchive ----------------------------------------------------------

TEST_F(L4Core, ListArchivePrintsNameAndSize) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt"}, {0, 1234});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  bool ok = false;
  const std::string text = Captured(ok, Opt("arc.haf", {}));
  ASSERT_TRUE(ok) << "ListArchive вернула false на целом архиве";
  EXPECT_EQ(text, "a.txt 0 bytes\nb.txt 1234 bytes\n")
      << "ListArchive: строка на файл — имя, размер и слово bytes, в порядке"
         " записей архива";
}

TEST_F(L4Core, ListArchiveRejectsBrokenArchives) {
  EXPECT_FALSE(Listed(Opt("no_such.haf", {})))
      << "ListArchive: архива нет, обязана вернуть false";

  support::WriteFile("foreign.haf", ForeignArchive());
  EXPECT_FALSE(Listed(Opt("foreign.haf", {})))
      << "ListArchive: чужая сигнатура, обязана вернуть false";

  const std::vector<ref::Item> items = Lay({"a.txt"}, {40});
  ref::Bytes cut = ref::Archive(items, 8);
  cut.resize(cut.size() / 2);
  support::WriteFile("cut.haf", cut);
  EXPECT_FALSE(Listed(Opt("cut.haf", {})))
      << "ListArchive: архив обрезан, обязана вернуть false";

  ref::Bytes lying = ref::Archive(items, 8);
  const ref::Bytes field = ref::EncodedNumber(2, 4);
  for (std::size_t index = 0; index < field.size(); ++index) {
    lying[static_cast<std::size_t>(ref::FileCountOffset()) + index] =
        field[index];
  }
  support::WriteFile("lying.haf", lying);
  EXPECT_FALSE(Listed(Opt("lying.haf", {})))
      << "ListArchive: счётчик обещает два файла, а запись одна — обязана"
         " вернуть false";
}

// --- ExtractArchive -------------------------------------------------------

TEST_F(L4Core, ExtractArchiveRestoresEveryFile) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt"}, {0, 7, 300});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  for (std::size_t index = 0; index < items.size(); ++index) {
    std::filesystem::remove(items[index].name);
  }
  ASSERT_TRUE(ExtractArchive(Opt("arc.haf", {})))
      << "ExtractArchive вернула false без списка файлов";
  for (std::size_t index = 0; index < items.size(); ++index) {
    ASSERT_TRUE(support::BytesEqual(support::ReadFile(items[index].name),
                                    items[index].data))
        << "ExtractArchive: файл " << items[index].name
        << " распакован неверно";
  }
}

TEST_F(L4Core, ExtractArchiveTakesOnlyRequestedFiles) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt"}, {11, 22, 33});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  for (std::size_t index = 0; index < items.size(); ++index) {
    std::filesystem::remove(items[index].name);
  }
  ASSERT_TRUE(ExtractArchive(Opt("arc.haf", {"b.txt"})))
      << "ExtractArchive вернула false для существующего имени";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("b.txt"), items[1].data))
      << "ExtractArchive: запрошенный файл распакован неверно";
  EXPECT_FALSE(std::filesystem::exists("a.txt"))
      << "ExtractArchive: файл a.txt не просили, он не должен появиться";
  EXPECT_FALSE(std::filesystem::exists("c.txt"))
      << "ExtractArchive: файл c.txt не просили, он не должен появиться";
}

TEST_F(L4Core, ExtractArchiveFailsOnUnknownName) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {11});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  EXPECT_FALSE(ExtractArchive(Opt("arc.haf", {"ghost.txt"})))
      << "ExtractArchive: запрошенного имени в архиве нет, обязана вернуть"
         " false (проверка AllFound)";
}

TEST_F(L4Core, ExtractArchiveSurvivesSingleBitErrors) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {40});
  const ref::Bytes clean = ref::Archive(items, 8);
  std::filesystem::remove("a.txt");
  const std::vector<uint64_t> points =
      support::Pick(clean.size() * 8, 40, 6);
  for (std::size_t index = 0; index < points.size(); ++index) {
    ref::Bytes broken = clean;
    support::FlipBit(broken, points[index]);
    support::WriteFile("arc.haf", broken);
    std::filesystem::remove("a.txt");
    ASSERT_TRUE(ExtractArchive(Opt("arc.haf", {})))
        << "ExtractArchive: одиночная ошибка в бите " << points[index]
        << " архива обязана исправляться кодом Хэмминга";
    ASSERT_TRUE(support::BytesEqual(support::ReadFile("a.txt"), items[0].data))
        << "ExtractArchive: после исправления бита " << points[index]
        << " данные не совпали";
  }
}

TEST_F(L4Core, ExtractArchiveFailsOnDoubleBitError) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {40});
  ref::Bytes broken = ref::Archive(items, 8);
  support::FlipBit(broken, 0);
  support::FlipBit(broken, 5);
  support::WriteFile("arc.haf", broken);
  EXPECT_FALSE(ExtractArchive(Opt("arc.haf", {})))
      << "ExtractArchive: две ошибки в одном блоке обязаны ронять распаковку";
}

TEST_F(L4Core, ExtractArchiveFailsOnTruncatedRecord) {
  const std::vector<ref::Item> items = Lay({"a.txt", "b.txt"}, {10, 40});
  ref::Bytes raw = ref::Archive(items, 8);
  raw.resize(ref::Header(2).size() +
             ref::Entry("a.txt", items[0].data, 8).size() + 6);
  support::WriteFile("arc.haf", raw);
  for (std::size_t index = 0; index < items.size(); ++index) {
    std::filesystem::remove(items[index].name);
  }
  EXPECT_FALSE(ExtractArchive(Opt("arc.haf", {})))
      << "ExtractArchive: вторая запись обрезана, ReadInfoFile не прошла —"
         " операция обязана провалиться";
}

TEST_F(L4Core, ExtractArchiveFailsWhenOutputCannotBeOpened) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {10});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  std::filesystem::remove("a.txt");
  std::filesystem::create_directory("a.txt");  // имя занято каталогом
  EXPECT_FALSE(ExtractArchive(Opt("arc.haf", {})))
      << "ExtractArchive: файл назначения открыть нельзя (имя занято"
         " каталогом), обязана вернуть false";
}

// --- AppendToArchive ------------------------------------------------------

TEST_F(L4Core, AppendToArchiveMatchesReference) {
  std::vector<ref::Item> items = Lay({"a.txt", "b.txt"}, {10, 20});
  support::WriteFile("arc.haf", ref::Archive(
      std::vector<ref::Item>(items.begin(), items.begin() + 1), 8));
  ASSERT_TRUE(AppendToArchive(Opt("arc.haf", {"b.txt"})))
      << "AppendToArchive вернула false";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(items, 8)))
      << "AppendToArchive: запись дописывается в конец, а счётчик в заголовке"
         " переписывается на новое число";
}

TEST_F(L4Core, AppendToArchiveAddsSeveralAtOnce) {
  std::vector<ref::Item> items = Lay({"a.txt", "b.txt", "c.txt"}, {5, 6, 7});
  support::WriteFile("arc.haf", ref::Archive(
      std::vector<ref::Item>(items.begin(), items.begin() + 1), 8));
  ASSERT_TRUE(AppendToArchive(Opt("arc.haf", {"b.txt", "c.txt"})));
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(items, 8)))
      << "AppendToArchive: счётчик растёт на число добавленных файлов";
}

TEST_F(L4Core, AppendToArchiveRejectsBadInput) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {10});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  EXPECT_FALSE(AppendToArchive(Opt("arc.haf", {})))
      << "AppendToArchive: добавлять нечего";
  EXPECT_FALSE(AppendToArchive(Opt("no_such.haf", {"a.txt"})))
      << "AppendToArchive: архива нет";
  EXPECT_FALSE(AppendToArchive(Opt("arc.haf", {"ghost.txt"})))
      << "AppendToArchive: добавляемого файла нет — проверка обязана быть до"
         " открытия архива на запись";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(items, 8)))
      << "AppendToArchive: после отказа архив обязан остаться нетронутым";
  // Отсутствующий файл не первый в списке: проверяются все, а не только
  // первый, иначе в архив попадёт недописанная запись.
  EXPECT_FALSE(AppendToArchive(Opt("arc.haf", {"a.txt", "ghost.txt"})))
      << "AppendToArchive: пропавший файл стоит в списке вторым — обязан быть"
         " найден проверкой до записи";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(items, 8)))
      << "AppendToArchive: цикл проверки существования обязан проходить весь"
         " список; иначе в конце архива остаётся запись первого файла, а"
         " счётчик в заголовке её не учитывает";
  EXPECT_FALSE(AppendToArchive(Opt("arc.haf", {"a.txt"}, 0)))
      << "AppendToArchive: размер блока 0 недопустим";

  support::WriteFile("foreign.haf", ForeignArchive());
  EXPECT_FALSE(AppendToArchive(Opt("foreign.haf", {"a.txt"})))
      << "AppendToArchive: чужая сигнатура";
}

// --- DeleteFromArchive ----------------------------------------------------

TEST_F(L4Core, DeleteFromArchiveMatchesReference) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt"}, {10, 20, 30});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  ASSERT_TRUE(DeleteFromArchive(Opt("arc.haf", {"b.txt"})))
      << "DeleteFromArchive вернула false";
  std::vector<ref::Item> rest;
  rest.push_back(items[0]);
  rest.push_back(items[2]);
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(rest, 8)))
      << "DeleteFromArchive: остаются все записи, кроме удалённой";
  EXPECT_FALSE(std::filesystem::exists("arc.haf.tmp"))
      << "DeleteFromArchive: временный файл .tmp обязан исчезнуть";
}

TEST_F(L4Core, DeleteFromArchiveKeepsArchiveOnFailure) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {10});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  EXPECT_FALSE(DeleteFromArchive(Opt("arc.haf", {"ghost.txt"})))
      << "DeleteFromArchive: такого имени в архиве нет";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(items, 8)))
      << "DeleteFromArchive: после отказа исходный архив обязан остаться на"
         " месте и без изменений";
  EXPECT_FALSE(std::filesystem::exists("arc.haf.tmp"))
      << "DeleteFromArchive: после отказа временный файл .tmp обязан быть"
         " удалён";
  EXPECT_FALSE(DeleteFromArchive(Opt("arc.haf", {})))
      << "DeleteFromArchive: удалять нечего";
}

TEST_F(L4Core, DeleteFromArchiveCanEmptyTheArchive) {
  const std::vector<ref::Item> items = Lay({"a.txt", "b.txt"}, {10, 20});
  support::WriteFile("arc.haf", ref::Archive(items, 8));
  ASSERT_TRUE(DeleteFromArchive(Opt("arc.haf", {"a.txt", "b.txt"})));
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("arc.haf"),
                                  ref::Archive(std::vector<ref::Item>(), 8)))
      << "DeleteFromArchive: удалили всё — остаётся заголовок с нулём";
}

// --- ConcatenateArchives --------------------------------------------------

TEST_F(L4Core, ConcatenateArchivesMatchesReference) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt"}, {10, 0, 90});
  std::vector<ref::Item> left;
  left.push_back(items[0]);
  std::vector<ref::Item> right;
  right.push_back(items[1]);
  right.push_back(items[2]);
  support::WriteFile("left.haf", ref::Archive(left, 8));
  support::WriteFile("right.haf", ref::Archive(right, 8));
  ASSERT_TRUE(ConcatenateArchives(Opt("out.haf", {"left.haf", "right.haf"})))
      << "ConcatenateArchives вернула false";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.haf"),
                                  ref::Archive(items, 8)))
      << "ConcatenateArchives: один заголовок с суммарным счётчиком, затем"
         " записи обоих архивов подряд, без перекодирования";
}

TEST_F(L4Core, ConcatenateArchivesRejectsBadInput) {
  const std::vector<ref::Item> items = Lay({"a.txt"}, {10});
  support::WriteFile("left.haf", ref::Archive(items, 8));
  EXPECT_FALSE(ConcatenateArchives(Opt("out.haf", {})))
      << "ConcatenateArchives: склеивать нечего";
  EXPECT_FALSE(ConcatenateArchives(Opt("out.haf", {"left.haf", "ghost.haf"})))
      << "ConcatenateArchives: одного из входных архивов нет";
  EXPECT_FALSE(ConcatenateArchives(Opt("left.haf", {"left.haf"})))
      << "ConcatenateArchives: архив назначения совпадает с входным, иначе он"
         " будет обрезан до того, как его прочитают";
  support::WriteFile("foreign.haf", ForeignArchive());
  EXPECT_FALSE(ConcatenateArchives(Opt("out.haf", {"foreign.haf"})))
      << "ConcatenateArchives: чужая сигнатура у входного архива";
  std::filesystem::create_directory("busy.haf");
  EXPECT_FALSE(ConcatenateArchives(Opt("busy.haf", {"left.haf"})))
      << "ConcatenateArchives: архив назначения открыть нельзя (имя занято"
         " каталогом), обязана вернуть false";
}

TEST_F(L4Core, CreateArchiveFailsWhenArchiveCannotBeOpened) {
  Lay({"a.txt"}, {10});
  std::filesystem::create_directory("busy.haf");
  EXPECT_FALSE(CreateArchive(Opt("busy.haf", {"a.txt"})))
      << "CreateArchive: архив открыть нельзя (имя занято каталогом), обязана"
         " вернуть false";
}

TEST_F(L4Core, ConcatenateArchivesOfThree) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt"}, {10, 20, 30});
  for (std::size_t index = 0; index < items.size(); ++index) {
    support::WriteFile("in" + std::to_string(index) + ".haf",
                       ref::Archive(std::vector<ref::Item>(1, items[index]), 8));
  }
  ASSERT_TRUE(ConcatenateArchives(
      Opt("out.haf", {"in0.haf", "in1.haf", "in2.haf"})));
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.haf"),
                                  ref::Archive(items, 8)))
      << "ConcatenateArchives: порядок входных архивов обязан сохраняться, а"
         " счётчик равняться сумме";
}

// --- Полный сценарий ------------------------------------------------------

TEST_F(L4Core, FullScenario) {
  const std::vector<ref::Item> items =
      Lay({"a.txt", "b.txt", "c.txt", "d.txt"}, {17, 0, 129, 64});

  ASSERT_TRUE(CreateArchive(Opt("one.haf", {"a.txt", "b.txt"})))
      << "сценарий: create не прошёл";
  ASSERT_TRUE(AppendToArchive(Opt("one.haf", {"c.txt"})))
      << "сценарий: append не прошёл";
  ASSERT_TRUE(DeleteFromArchive(Opt("one.haf", {"b.txt"})))
      << "сценарий: delete не прошёл";
  ASSERT_TRUE(CreateArchive(Opt("two.haf", {"d.txt"})))
      << "сценарий: create второго архива не прошёл";
  ASSERT_TRUE(ConcatenateArchives(Opt("all.haf", {"one.haf", "two.haf"})))
      << "сценарий: concatenate не прошёл";

  std::vector<ref::Item> expected;
  expected.push_back(items[0]);
  expected.push_back(items[2]);
  expected.push_back(items[3]);
  ASSERT_TRUE(support::BytesEqual(support::ReadFile("all.haf"),
                                  ref::Archive(expected, 8)))
      << "сценарий: архив после create → append → delete → concatenate не"
         " совпал с эталоном";

  bool ok = false;
  const std::string listing = Captured(ok, Opt("all.haf", {}));
  ASSERT_TRUE(ok) << "сценарий: list не прошёл";
  EXPECT_EQ(listing, "a.txt 17 bytes\nc.txt 129 bytes\nd.txt 64 bytes\n")
      << "сценарий: список файлов итогового архива не тот";

  for (std::size_t index = 0; index < expected.size(); ++index) {
    std::filesystem::remove(expected[index].name);
  }
  ASSERT_TRUE(ExtractArchive(Opt("all.haf", {})))
      << "сценарий: extract не прошёл";
  for (std::size_t index = 0; index < expected.size(); ++index) {
    ASSERT_TRUE(support::BytesEqual(support::ReadFile(expected[index].name),
                                    expected[index].data))
        << "сценарий: файл " << expected[index].name
        << " после полного круга не совпал с исходным";
  }
}
