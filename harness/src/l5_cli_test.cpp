// Слой 5: собранный бинарник hamarc. Проверяются коды возврата, точные тексты
// в stderr, формат --list и полный сценарий защиты.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

namespace {

class L5Cli : public support::TempTest {};

support::RunResult Hamarc(const std::vector<std::string>& arguments,
                          const std::filesystem::path& work_dir) {
  std::vector<std::string> command;
  command.push_back(HAMARC_EXE);
  for (std::size_t index = 0; index < arguments.size(); ++index) {
    command.push_back(arguments[index]);
  }
  return support::Run(command, work_dir);
}

std::string Line(const std::vector<std::string>& arguments) {
  std::string result = "hamarc";
  for (std::size_t index = 0; index < arguments.size(); ++index) {
    result += " " + arguments[index];
  }
  return result;
}

}  // namespace

TEST_F(L5Cli, NoArgumentsReportsNoOperation) {
  const support::RunResult result = Hamarc({}, dir_);
  EXPECT_EQ(result.code, 1)
      << "hamarc без аргументов обязан вернуть код 1";
  EXPECT_EQ(result.err, "No operation specified\n")
      << "hamarc без аргументов: точный текст в stderr — \"No operation"
         " specified\"; получено \"" << result.err << "\"";
  EXPECT_EQ(result.out, "") << "в stdout при этом ничего быть не должно";
}

TEST_F(L5Cli, DanglingFileOptionReportsInvalidArguments) {
  const support::RunResult result = Hamarc({"-c", "-f"}, dir_);
  EXPECT_EQ(result.code, 1) << Line({"-c", "-f"}) << ": ожидался код 1";
  EXPECT_EQ(result.err, "Invalid arguments\n")
      << Line({"-c", "-f"})
      << ": точный текст в stderr — \"Invalid arguments\"; получено \""
      << result.err << "\"";
}

TEST_F(L5Cli, FailedOperationReportsOperationFailed) {
  const support::RunResult result = Hamarc({"-l", "-f", "missing.haf"}, dir_);
  EXPECT_EQ(result.code, 1)
      << Line({"-l", "-f", "missing.haf"}) << ": ожидался код 1";
  EXPECT_EQ(result.err, "Operation failed\n")
      << Line({"-l", "-f", "missing.haf"})
      << ": точный текст в stderr — \"Operation failed\"; получено \""
      << result.err << "\"";
}

TEST_F(L5Cli, SuccessIsSilentAndReturnsZero) {
  support::WriteText(dir_ / "a.txt", "hello");
  const support::RunResult result =
      Hamarc({"-c", "-f", "a.haf", "a.txt"}, dir_);
  EXPECT_EQ(result.code, 0)
      << Line({"-c", "-f", "a.haf", "a.txt"}) << ": ожидался код 0, stderr: \""
      << result.err << "\"";
  EXPECT_EQ(result.err, "") << "успешная операция ничего не пишет в stderr";
  EXPECT_EQ(result.out, "") << "у --create нет вывода в stdout";
  EXPECT_TRUE(std::filesystem::exists(dir_ / "a.haf"))
      << "архив не создан";
}

TEST_F(L5Cli, EveryOperationIsDispatched) {
  // Каждая операция вызывается на заведомо провальных данных: важно, что main
  // выбирает именно её, а не падает в «No operation specified».
  const std::vector<std::vector<std::string> > lines = {
      {"-c", "-f", "x.haf"},
      {"--create", "-f", "x.haf"},
      {"-l", "-f", "ghost.haf"},
      {"--list", "-f", "ghost.haf"},
      {"-x", "-f", "ghost.haf"},
      {"--extract", "-f", "ghost.haf"},
      {"-a", "-f", "ghost.haf"},
      {"--append", "-f", "ghost.haf"},
      {"-d", "-f", "ghost.haf"},
      {"--delete", "-f", "ghost.haf"},
      {"-A", "-f", "ghost.haf"},
      {"--concatenate", "-f", "ghost.haf"}};
  for (std::size_t index = 0; index < lines.size(); ++index) {
    const support::RunResult result = Hamarc(lines[index], dir_);
    ASSERT_EQ(result.err, "Operation failed\n")
        << Line(lines[index])
        << ": операция обязана быть выбрана и провалиться, а в stderr попало \""
        << result.err << "\". Если это \"No operation specified\", значит"
           " написание не распознаётся; смотри ShortOptions/LongOptions и"
           " цепочку if в bin/main.cpp";
    ASSERT_EQ(result.code, 1) << Line(lines[index]) << ": ожидался код 1";
  }
}

TEST_F(L5Cli, CreateOrderOfIfChain) {
  // -c идёт в цепочке первым: если одновременно даны -c и -l, выполняется
  // create.
  support::WriteText(dir_ / "a.txt", "payload");
  const support::RunResult result =
      Hamarc({"-l", "-c", "-f", "a.haf", "a.txt"}, dir_);
  EXPECT_EQ(result.code, 0)
      << Line({"-l", "-c", "-f", "a.haf", "a.txt"})
      << ": при нескольких флагах выполняется первая ветка цепочки if, то есть"
         " --create; stderr: \"" << result.err << "\"";
  EXPECT_TRUE(std::filesystem::exists(dir_ / "a.haf"));
}

TEST_F(L5Cli, ListFormat) {
  support::WriteFile(dir_ / "a.txt", support::Pattern(17, 1));
  support::WriteFile(dir_ / "b.txt", support::Pattern(0, 2));
  ASSERT_EQ(Hamarc({"-c", "-f", "a.haf", "a.txt", "b.txt"}, dir_).code, 0);
  const support::RunResult result = Hamarc({"-l", "-f", "a.haf"}, dir_);
  EXPECT_EQ(result.code, 0) << "--list на целом архиве обязан вернуть 0";
  EXPECT_EQ(result.out, "a.txt 17 bytes\nb.txt 0 bytes\n")
      << "формат строки --list: имя, пробел, размер, пробел, слово bytes";
}

TEST_F(L5Cli, ArchiveBytesMatchReference) {
  const ref::Bytes data = support::Pattern(100, 3);
  support::WriteFile(dir_ / "a.txt", data);
  ASSERT_EQ(Hamarc({"-c", "-f", "a.haf", "a.txt"}, dir_).code, 0);
  EXPECT_TRUE(support::BytesEqual(
      support::ReadFile(dir_ / "a.haf"),
      ref::Archive(std::vector<ref::Item>(1, ref::Item{"a.txt", data}), 8)))
      << "архив, созданный бинарником, не совпал с эталоном побайтово."
         " Размер блока по умолчанию — 8 байт (поле data_bytes_)";
}

TEST_F(L5Cli, FullScenario) {
  const ref::Bytes a = support::Pattern(17, 11);
  const ref::Bytes b = support::Pattern(0, 12);
  const ref::Bytes c = support::Pattern(300, 13);
  const ref::Bytes d = support::Pattern(64, 14);
  support::WriteFile(dir_ / "a.txt", a);
  support::WriteFile(dir_ / "b.txt", b);
  support::WriteFile(dir_ / "c.txt", c);
  support::WriteFile(dir_ / "d.txt", d);

  ASSERT_EQ(Hamarc({"-c", "-f", "one.haf", "a.txt", "b.txt"}, dir_).code, 0)
      << "сценарий: --create";
  ASSERT_EQ(Hamarc({"-a", "-f", "one.haf", "c.txt"}, dir_).code, 0)
      << "сценарий: --append";
  ASSERT_EQ(Hamarc({"-d", "-f", "one.haf", "b.txt"}, dir_).code, 0)
      << "сценарий: --delete";
  ASSERT_EQ(Hamarc({"-c", "-f", "two.haf", "d.txt"}, dir_).code, 0)
      << "сценарий: --create второго архива";
  ASSERT_EQ(Hamarc({"-A", "-f", "all.haf", "one.haf", "two.haf"}, dir_).code, 0)
      << "сценарий: --concatenate";

  const support::RunResult listing = Hamarc({"-l", "-f", "all.haf"}, dir_);
  EXPECT_EQ(listing.out, "a.txt 17 bytes\nc.txt 300 bytes\nd.txt 64 bytes\n")
      << "сценарий: список итогового архива";

  std::filesystem::create_directories(dir_ / "back");
  std::filesystem::copy_file(dir_ / "all.haf", dir_ / "back/all.haf");
  ASSERT_EQ(Hamarc({"-x", "-f", "all.haf"}, dir_ / "back").code, 0)
      << "сценарий: --extract";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "back/a.txt"), a))
      << "сценарий: a.txt после полного круга";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "back/c.txt"), c))
      << "сценарий: c.txt после полного круга";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "back/d.txt"), d))
      << "сценарий: d.txt после полного круга";
}

TEST_F(L5Cli, SingleBitErrorInArchiveIsRepaired) {
  const ref::Bytes data = support::Pattern(40, 21);
  support::WriteFile(dir_ / "a.txt", data);
  ASSERT_EQ(Hamarc({"-c", "-f", "a.haf", "a.txt"}, dir_).code, 0);
  const ref::Bytes clean = support::ReadFile(dir_ / "a.haf");
  const std::vector<uint64_t> points =
      support::Pick(clean.size() * 8, 12, 3);
  for (std::size_t index = 0; index < points.size(); ++index) {
    ref::Bytes broken = clean;
    support::FlipBit(broken, points[index]);
    support::WriteFile(dir_ / "a.haf", broken);
    std::filesystem::remove(dir_ / "a.txt");
    const support::RunResult result = Hamarc({"-x", "-f", "a.haf"}, dir_);
    ASSERT_EQ(result.code, 0)
        << "одиночная ошибка в бите " << points[index]
        << " архива обязана исправляться, а распаковка — проходить; stderr: \""
        << result.err << "\"";
    ASSERT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "a.txt"), data))
        << "после исправления бита " << points[index]
        << " данные не совпали с исходными";
  }
}

TEST_F(L5Cli, DoubleBitErrorInArchiveIsReported) {
  support::WriteFile(dir_ / "a.txt", support::Pattern(40, 31));
  ASSERT_EQ(Hamarc({"-c", "-f", "a.haf", "a.txt"}, dir_).code, 0);
  ref::Bytes broken = support::ReadFile(dir_ / "a.haf");
  support::FlipBit(broken, 2);
  support::FlipBit(broken, 7);
  support::WriteFile(dir_ / "a.haf", broken);
  const support::RunResult result = Hamarc({"-x", "-f", "a.haf"}, dir_);
  EXPECT_EQ(result.code, 1)
      << "две ошибки в одном блоке обязаны ронять распаковку с кодом 1";
  EXPECT_EQ(result.err, "Operation failed\n")
      << "при неисправимой ошибке в stderr пишется \"Operation failed\"";
}

TEST_F(L5Cli, ExtractByName) {
  support::WriteFile(dir_ / "a.txt", support::Pattern(10, 41));
  support::WriteFile(dir_ / "b.txt", support::Pattern(20, 42));
  ASSERT_EQ(Hamarc({"-c", "-f", "a.haf", "a.txt", "b.txt"}, dir_).code, 0);
  std::filesystem::create_directories(dir_ / "back");
  std::filesystem::copy_file(dir_ / "a.haf", dir_ / "back/a.haf");
  const support::RunResult result =
      Hamarc({"-x", "-f", "a.haf", "b.txt"}, dir_ / "back");
  EXPECT_EQ(result.code, 0) << "--extract по имени: stderr \"" << result.err
                            << "\"";
  EXPECT_TRUE(std::filesystem::exists(dir_ / "back/b.txt"))
      << "--extract по имени: запрошенный файл не появился";
  EXPECT_FALSE(std::filesystem::exists(dir_ / "back/a.txt"))
      << "--extract по имени: лишний файл распакован";

  const support::RunResult ghost =
      Hamarc({"-x", "-f", "a.haf", "ghost.txt"}, dir_ / "back");
  EXPECT_EQ(ghost.code, 1)
      << "--extract по отсутствующему имени обязан провалиться";
}

TEST_F(L5Cli, TeacherScenario) {
  // Та же проверка, что у преподавателя: архивируем двоичный файл, портим один
  // бит, распаковываем и сверяем.
  const ref::Bytes data = support::Pattern(support::Scale(5000, 500), 51);
  support::WriteFile(dir_ / "big.bin", data);
  ASSERT_EQ(Hamarc({"-c", "-f", "big.haf", "big.bin"}, dir_).code, 0);
  support::FlipBitInFile(dir_ / "big.haf", 97);
  std::filesystem::remove(dir_ / "big.bin");
  const support::RunResult result = Hamarc({"-x", "-f", "big.haf"}, dir_);
  ASSERT_EQ(result.code, 0)
      << "сценарий преподавателя: один испорченный бит обязан исправляться;"
         " stderr: \"" << result.err << "\"";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "big.bin"), data))
      << "сценарий преподавателя: распакованный файл не совпал с исходным";
}
