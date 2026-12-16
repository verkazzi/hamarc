// Слой 3: разбор аргументов целиком, через публичную функцию Options.
// Отдельные ветки разобраны в слое L0; здесь проверяются целые командные
// строки в том виде, в каком их передаёт main.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "parser.h"

#include "support.h"

namespace {

bool Parse(const std::vector<std::string>& words, OptionStruct& opt) {
  std::vector<std::vector<char> > storage;
  storage.push_back(std::vector<char>({'h', 'a', 'm', 'a', 'r', 'c', '\0'}));
  for (std::size_t index = 0; index < words.size(); ++index) {
    std::vector<char> item(words[index].begin(), words[index].end());
    item.push_back('\0');
    storage.push_back(item);
  }
  std::vector<char*> argv;
  for (std::size_t index = 0; index < storage.size(); ++index) {
    argv.push_back(storage[index].data());
  }
  return Options(static_cast<int>(argv.size()), argv.data(), opt);
}

std::string Join(const std::vector<std::string>& words) {
  std::string result = "hamarc";
  for (std::size_t index = 0; index < words.size(); ++index) {
    result += " " + words[index];
  }
  return result;
}

}  // namespace

TEST(L3Parser, TypicalCreateLine) {
  const std::vector<std::string> words = {"-c", "-f", "a.haf", "x.txt", "y.txt"};
  OptionStruct opt;
  ASSERT_TRUE(Parse(words, opt)) << Join(words) << ": Options вернула false";
  EXPECT_TRUE(opt.is_create_) << Join(words) << ": не распознан -c";
  EXPECT_EQ(opt.archive_name_, "a.haf") << Join(words) << ": не то имя архива";
  ASSERT_EQ(opt.file_names_.size(), 2u) << Join(words) << ": не те файлы";
  EXPECT_EQ(opt.file_names_[0], "x.txt");
  EXPECT_EQ(opt.file_names_[1], "y.txt");
}

TEST(L3Parser, OptionsAfterFileNames) {
  const std::vector<std::string> words = {"x.txt", "--file=a.haf", "--create"};
  OptionStruct opt;
  ASSERT_TRUE(Parse(words, opt)) << Join(words) << ": Options вернула false";
  EXPECT_TRUE(opt.is_create_)
      << Join(words) << ": опции разбираются в любом месте строки";
  EXPECT_EQ(opt.archive_name_, "a.haf");
  ASSERT_EQ(opt.file_names_.size(), 1u);
  EXPECT_EQ(opt.file_names_[0], "x.txt");
}

TEST(L3Parser, LastFileOptionWins) {
  const std::vector<std::string> words = {"-f", "first.haf", "-f", "second.haf"};
  OptionStruct opt;
  ASSERT_TRUE(Parse(words, opt)) << Join(words) << ": Options вернула false";
  EXPECT_EQ(opt.archive_name_, "second.haf")
      << Join(words) << ": имя архива перезаписывается последним -f";
}

TEST(L3Parser, EveryOperationInOneLine) {
  const std::vector<std::string> words = {"-c", "-l", "-x", "-a", "-d", "-A"};
  OptionStruct opt;
  ASSERT_TRUE(Parse(words, opt)) << Join(words) << ": Options вернула false";
  EXPECT_TRUE(opt.is_create_ && opt.is_list_ && opt.is_extract_ &&
              opt.is_append_ && opt.is_delete_ && opt.is_concatenate_)
      << Join(words)
      << ": Options не выбирает между операциями, она поднимает все флаги;"
         " выбор делает цепочка if в main";
}

TEST(L3Parser, NoArgumentsAtAll) {
  OptionStruct opt;
  ASSERT_TRUE(Parse(std::vector<std::string>(), opt))
      << "hamarc без аргументов: Options обязана вернуть true, а об отсутствии"
         " операции сообщает main";
  EXPECT_FALSE(opt.is_create_ || opt.is_list_ || opt.is_extract_ ||
               opt.is_append_ || opt.is_delete_ || opt.is_concatenate_);
  EXPECT_FALSE(opt.is_file_);
}

TEST(L3Parser, DanglingFileOptionIsTheOnlyFailure) {
  const std::vector<std::vector<std::string> > bad = {
      {"-f"}, {"--file"}, {"-c", "x.txt", "-f"}};
  for (std::size_t index = 0; index < bad.size(); ++index) {
    OptionStruct opt;
    ASSERT_FALSE(Parse(bad[index], opt))
        << Join(bad[index])
        << ": единственная причина, по которой Options возвращает false, —"
           " -f/--file без значения";
  }
  const std::vector<std::vector<std::string> > good = {
      {"--file=x"}, {"-z"}, {"--nonsense"}, {"x.txt"}};
  for (std::size_t index = 0; index < good.size(); ++index) {
    OptionStruct opt;
    ASSERT_TRUE(Parse(good[index], opt))
        << Join(good[index]) << ": Options обязана вернуть true";
  }
}

TEST(L3Parser, ArchiveNameIsNotAFileName) {
  const std::vector<std::string> words = {"-d", "-f", "a.haf", "a.haf"};
  OptionStruct opt;
  ASSERT_TRUE(Parse(words, opt));
  EXPECT_EQ(opt.archive_name_, "a.haf");
  ASSERT_EQ(opt.file_names_.size(), 1u)
      << Join(words)
      << ": значение -f съедается сразу, в список файлов попадает только"
         " свободный аргумент";
  EXPECT_EQ(opt.file_names_[0], "a.haf");
}
