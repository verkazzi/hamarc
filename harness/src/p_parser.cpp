// Слой 0: внутренние функции lib/parser.cpp по одной.
// Файл лабы подключается целиком; программа не линкует parser.cpp ещё раз.

#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "parser.cpp"  // NOLINT

namespace {

// Снимок всех флагов: позволяет проверять не только «нужный флаг поднялся», но
// и «лишний не поднялся». Один чужой флаг в if-цепочке меняет операцию целиком.
struct Flags {
  bool create = false;
  bool file = false;
  bool list = false;
  bool extract = false;
  bool append = false;
  bool remove = false;
  bool concatenate = false;
};

Flags Snapshot(const OptionStruct& opt) {
  Flags flags;
  flags.create = opt.is_create_;
  flags.file = opt.is_file_;
  flags.list = opt.is_list_;
  flags.extract = opt.is_extract_;
  flags.append = opt.is_append_;
  flags.remove = opt.is_delete_;
  flags.concatenate = opt.is_concatenate_;
  return flags;
}

std::string Names(const Flags& flags) {
  std::string result;
  if (flags.create) result += "create ";
  if (flags.file) result += "file ";
  if (flags.list) result += "list ";
  if (flags.extract) result += "extract ";
  if (flags.append) result += "append ";
  if (flags.remove) result += "delete ";
  if (flags.concatenate) result += "concatenate ";
  if (result.empty()) result = "(ни одного)";
  return result;
}

bool Same(const Flags& left, const Flags& right) {
  return left.create == right.create && left.file == right.file &&
         left.list == right.list && left.extract == right.extract &&
         left.append == right.append && left.remove == right.remove &&
         left.concatenate == right.concatenate;
}

Flags Only(const char* which) {
  Flags flags;
  const std::string name = which;
  if (name == "create") flags.create = true;
  if (name == "list") flags.list = true;
  if (name == "extract") flags.extract = true;
  if (name == "append") flags.append = true;
  if (name == "delete") flags.remove = true;
  if (name == "concatenate") flags.concatenate = true;
  return flags;
}

// Запуск Options на готовом списке слов, включая argv[0].
bool CallOptions(const std::vector<std::string>& words, OptionStruct& opt) {
  std::vector<std::vector<char> > storage;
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
  std::string result;
  for (std::size_t index = 0; index < words.size(); ++index) {
    if (index != 0) result += " ";
    result += words[index];
  }
  return result;
}

}  // namespace

// --- LongOptions ----------------------------------------------------------

TEST(L0Parser_LongOptions, EachSpellingSetsExactlyItsFlag) {
  struct Case {
    const char* argument;
    const char* flag;
  };
  const Case cases[] = {{"--create", "create"},
                        {"--list", "list"},
                        {"--extract", "extract"},
                        {"--append", "append"},
                        {"--delete", "delete"},
                        {"--concatenate", "concatenate"}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    OptionStruct opt;
    std::vector<char> argument(cases[index].argument,
                               cases[index].argument +
                                   std::strlen(cases[index].argument) + 1);
    LongOptions(argument.data(), opt);
    const Flags actual = Snapshot(opt);
    const Flags expected = Only(cases[index].flag);
    ASSERT_TRUE(Same(actual, expected))
        << "функция LongOptions(\"" << cases[index].argument
        << "\"): подняты флаги " << Names(actual) << ", ожидались "
        << Names(expected);
  }
}

TEST(L0Parser_LongOptions, UnknownOptionSetsNothing) {
  const char* unknown[] = {"--", "--creat", "--creates", "--Create", "--help",
                           "--file", "-c", "create"};
  for (std::size_t index = 0; index < sizeof(unknown) / sizeof(unknown[0]);
       ++index) {
    OptionStruct opt;
    std::vector<char> argument(unknown[index],
                               unknown[index] + std::strlen(unknown[index]) + 1);
    LongOptions(argument.data(), opt);
    const Flags actual = Snapshot(opt);
    ASSERT_TRUE(Same(actual, Flags()))
        << "функция LongOptions(\"" << unknown[index]
        << "\"): сравнение должно быть точным, а подняты флаги "
        << Names(actual);
  }
}

TEST(L0Parser_LongOptions, DoesNotTouchOtherFields) {
  OptionStruct opt;
  opt.archive_name_ = "keep.haf";
  opt.file_names_.push_back("keep.txt");
  std::vector<char> argument(8);
  std::strcpy(argument.data(), "--list");
  LongOptions(argument.data(), opt);
  EXPECT_EQ(opt.archive_name_, "keep.haf")
      << "функция LongOptions: имя архива — не её дело";
  EXPECT_EQ(opt.file_names_.size(), 1u)
      << "функция LongOptions: список файлов — не её дело";
}

// --- ShortOptions ---------------------------------------------------------

TEST(L0Parser_ShortOptions, EachLetterSetsExactlyItsFlag) {
  struct Case {
    char letter;
    const char* flag;
  };
  const Case cases[] = {{'c', "create"}, {'l', "list"},   {'x', "extract"},
                        {'a', "append"}, {'d', "delete"}, {'A', "concatenate"}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    OptionStruct opt;
    ShortOptions(cases[index].letter, opt);
    const Flags actual = Snapshot(opt);
    const Flags expected = Only(cases[index].flag);
    ASSERT_TRUE(Same(actual, expected))
        << "функция ShortOptions('" << cases[index].letter
        << "'): подняты флаги " << Names(actual) << ", ожидались "
        << Names(expected);
  }
}

TEST(L0Parser_ShortOptions, CaseMatters) {
  OptionStruct upper;
  ShortOptions('A', upper);
  EXPECT_TRUE(upper.is_concatenate_)
      << "функция ShortOptions('A'): большая A это --concatenate";
  EXPECT_FALSE(upper.is_append_)
      << "функция ShortOptions('A'): это не --append, --append это маленькая a";
  OptionStruct lower;
  ShortOptions('a', lower);
  EXPECT_TRUE(lower.is_append_)
      << "функция ShortOptions('a'): маленькая a это --append";
  EXPECT_FALSE(lower.is_concatenate_)
      << "функция ShortOptions('a'): это не --concatenate";
}

TEST(L0Parser_ShortOptions, UnknownLetterSetsNothing) {
  const char unknown[] = {'C', 'L', 'X', 'D', 'f', 'b', 'z', '-', '0'};
  for (std::size_t index = 0; index < sizeof(unknown) / sizeof(unknown[0]);
       ++index) {
    OptionStruct opt;
    ShortOptions(unknown[index], opt);
    ASSERT_TRUE(Same(Snapshot(opt), Flags()))
        << "функция ShortOptions('" << unknown[index]
        << "'): неизвестная буква не должна ничего поднимать, а подняты "
        << Names(Snapshot(opt));
  }
}

// --- Options: значение -f --------------------------------------------------

TEST(L0Parser_Options, FileValueForms) {
  const std::vector<std::vector<std::string> > forms = {
      {"hamarc", "-f", "a.haf"},
      {"hamarc", "--file", "a.haf"},
      {"hamarc", "--file=a.haf"}};
  for (std::size_t index = 0; index < forms.size(); ++index) {
    OptionStruct opt;
    ASSERT_TRUE(CallOptions(forms[index], opt))
        << "функция Options(" << Join(forms[index]) << ") вернула false";
    ASSERT_TRUE(opt.is_file_)
        << "функция Options(" << Join(forms[index])
        << "): флаг is_file_ не поднят";
    ASSERT_EQ(opt.archive_name_, "a.haf")
        << "функция Options(" << Join(forms[index]) << "): имя архива — \""
        << opt.archive_name_ << "\"";
    ASSERT_TRUE(opt.file_names_.empty())
        << "функция Options(" << Join(forms[index])
        << "): имя архива не должно попадать в список файлов";
  }
}

TEST(L0Parser_Options, FileWithoutValueFails) {
  OptionStruct opt;
  EXPECT_FALSE(CallOptions({"hamarc", "-c", "-f"}, opt))
      << "функция Options: после -f нет значения, обязана вернуть false";
  OptionStruct other;
  EXPECT_FALSE(CallOptions({"hamarc", "--file"}, other))
      << "функция Options: после --file нет значения, обязана вернуть false";
}

TEST(L0Parser_Options, FileEqualsEmptyValue) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "--file="}, opt));
  EXPECT_TRUE(opt.is_file_)
      << "функция Options: --file= тоже задаёт имя архива (пустое)";
  EXPECT_EQ(opt.archive_name_, "")
      << "функция Options: имя после --file= берётся со смещения 7";
}

TEST(L0Parser_Options, FileEqualsPrefixIsExact) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "--filex=a.haf"}, opt));
  EXPECT_FALSE(opt.is_file_)
      << "функция Options: \"--filex=\" это не \"--file=\", сравниваются ровно"
         " 7 символов";
}

TEST(L0Parser_Options, ValueAfterFileIsTakenLiterally) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "-f", "-c", "x.txt"}, opt));
  EXPECT_EQ(opt.archive_name_, "-c")
      << "функция Options: значение после -f берётся как есть, следующий"
         " аргумент не разбирается как опция";
  EXPECT_FALSE(opt.is_create_)
      << "функция Options: аргумент, съеденный как значение -f, второй раз"
         " разбирать нельзя";
  ASSERT_EQ(opt.file_names_.size(), 1u);
  EXPECT_EQ(opt.file_names_[0], "x.txt");
}

// --- Options: разбор всего списка ------------------------------------------

TEST(L0Parser_Options, ShortAndLongTogether) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "--create", "-f", "a.haf", "x.txt", "y.txt"},
                          opt));
  EXPECT_TRUE(opt.is_create_) << "функция Options: --create не распознан";
  EXPECT_TRUE(opt.is_file_) << "функция Options: -f не распознан";
  EXPECT_EQ(opt.archive_name_, "a.haf");
  ASSERT_EQ(opt.file_names_.size(), 2u)
      << "функция Options: свободные аргументы попадают в file_names_";
  EXPECT_EQ(opt.file_names_[0], "x.txt");
  EXPECT_EQ(opt.file_names_[1], "y.txt");
}

TEST(L0Parser_Options, FreeArgumentsKeepOrder) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "c", "b", "a"}, opt));
  ASSERT_EQ(opt.file_names_.size(), 3u);
  EXPECT_EQ(opt.file_names_[0], "c")
      << "функция Options: порядок свободных аргументов обязан сохраняться";
  EXPECT_EQ(opt.file_names_[1], "b");
  EXPECT_EQ(opt.file_names_[2], "a");
}

TEST(L0Parser_Options, ProgramNameIsNotAnArgument) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"x.txt"}, opt));
  EXPECT_TRUE(opt.file_names_.empty())
      << "функция Options: разбор начинается с argv[1], имя программы не"
         " аргумент";
}

TEST(L0Parser_Options, UnknownOptionsAreSilentlyIgnored) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "-z", "--unknown", "x.txt"}, opt))
      << "функция Options: неизвестные опции лаба молча пропускает";
  ASSERT_TRUE(Same(Snapshot(opt), Flags()))
      << "функция Options: неизвестные опции ничего не поднимают, а подняты "
      << Names(Snapshot(opt));
  ASSERT_EQ(opt.file_names_.size(), 1u)
      << "функция Options: неизвестная опция не свободный аргумент";
}

TEST(L0Parser_Options, DefaultsBeforeAnyArguments) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc"}, opt));
  EXPECT_EQ(opt.data_bytes_, 8u)
      << "поле data_bytes_ по умолчанию: столько байт данных кладётся в один"
         " блок Хэмминга";
  EXPECT_TRUE(opt.archive_name_.empty());
  EXPECT_TRUE(Same(Snapshot(opt), Flags()));
}

TEST(L0Parser_Options, EveryOperationSpelling) {
  struct Case {
    const char* argument;
    const char* flag;
  };
  const Case cases[] = {
      {"-c", "create"},        {"--create", "create"},
      {"-l", "list"},          {"--list", "list"},
      {"-x", "extract"},       {"--extract", "extract"},
      {"-a", "append"},        {"--append", "append"},
      {"-d", "delete"},        {"--delete", "delete"},
      {"-A", "concatenate"},   {"--concatenate", "concatenate"}};
  for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
    OptionStruct opt;
    ASSERT_TRUE(CallOptions({"hamarc", cases[index].argument}, opt));
    Flags expected = Only(cases[index].flag);
    const Flags actual = Snapshot(opt);
    ASSERT_TRUE(Same(actual, expected))
        << "функция Options(\"" << cases[index].argument << "\"): подняты "
        << Names(actual) << ", ожидались " << Names(expected);
  }
}

TEST(L0Parser_Options, LongOptionDispatchNeedsTwoDashes) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "-create"}, opt));
  EXPECT_TRUE(Same(Snapshot(opt), Flags()))
      << "функция Options: \"-create\" не короткая опция (длина не 2) и не"
         " длинная (нет второго дефиса), подняты " << Names(Snapshot(opt));
  ASSERT_EQ(opt.file_names_.size(), 1u)
      << "функция Options: \"-create\" не подошло ни под одну ветку опций и"
         " попадает в список файлов (известная особенность лабы)";
  EXPECT_EQ(opt.file_names_[0], "-create");
}

TEST(L0Parser_Options, SingleDashIsAFreeArgument) {
  OptionStruct opt;
  ASSERT_TRUE(CallOptions({"hamarc", "-"}, opt));
  EXPECT_EQ(opt.file_names_.size(), 1u)
      << "функция Options: одиночный дефис короче двух символов, разбирается"
         " как свободный аргумент";
}
