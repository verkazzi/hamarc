#include "support.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace support {

namespace {

struct Hint {
  const char* prefix;
  const char* text;
};

// Порядок важен: более длинные префиксы идут первыми.
const Hint kHints[] = {
    {"L0Hamming", "lib/hamming.cpp, сломанная функция названа выше"},
    {"L0Storage", "lib/storage.cpp, сломанная функция названа выше"},
    {"L0Parser", "lib/parser.cpp, сломанная функция названа выше"},
    {"L0Core", "lib/core_logic.cpp, сломанная функция названа выше"},
    {"L1Hamming_Layout",
     "lib/hamming.cpp, разбор кодека по частям: смотри подсказку выше"},
    {"L1Hamming", "lib/hamming.cpp (кодек целиком)"},
    {"L2Storage",
     "lib/storage.cpp (заголовок архива, запись о файле, потоки блоков)"},
    {"L3Parser", "lib/parser.cpp (разбор аргументов)"},
    {"L4Core",
     "lib/core_logic.cpp (create, list, extract, append, delete, concatenate)"},
    {"L5Cli", "bin/main.cpp (коды возврата, вывод, склейка операций)"},
};

std::string ReadWholeFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  std::string text;
  char buffer[4096];
  while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0) {
    text.append(buffer, static_cast<std::size_t>(input.gcount()));
  }
  return text;
}

std::string Quote(const std::string& text) {
  std::string result = "'";
  for (std::size_t index = 0; index < text.size(); ++index) {
    if (text[index] == '\'') {
      result += "'\\''";
    } else {
      result.push_back(text[index]);
    }
  }
  result.push_back('\'');
  return result;
}

uint64_t Pid() {
#ifdef _WIN32
  return 0;
#else
  return static_cast<uint64_t>(getpid());
#endif
}

}  // namespace

std::string HintFor(const std::string& test_suite_name) {
  const uint64_t count = sizeof(kHints) / sizeof(kHints[0]);
  for (uint64_t index = 0; index < count; ++index) {
    const std::string prefix = kHints[index].prefix;
    if (test_suite_name.compare(0, prefix.size(), prefix) == 0) {
      return kHints[index].text;
    }
  }
  return "";
}

bool FastMode() {
  const char* value = std::getenv("HAMARC_TEST_BUDGET");
  return value != nullptr && std::string(value) == "fast";
}

std::vector<uint64_t> Sweep(uint64_t total, uint64_t fast_samples) {
  return Pick(total, total, fast_samples);
}

std::vector<uint64_t> Pick(uint64_t total, uint64_t full_samples,
                           uint64_t fast_samples) {
  std::vector<uint64_t> result;
  if (total == 0) {
    return result;
  }
  uint64_t samples = FastMode() ? fast_samples : full_samples;
  if (samples == 0 || samples > total) {
    samples = total;
  }
  const uint64_t step = total / samples;
  for (uint64_t index = 0; index < total; index += step == 0 ? 1 : step) {
    result.push_back(index);
  }
  if (result.empty() || result.back() != total - 1) {
    result.push_back(total - 1);
  }
  return result;
}

uint64_t Scale(uint64_t full_value, uint64_t fast_value) {
  return FastMode() ? fast_value : full_value;
}

ref::Bytes Pattern(uint64_t size, uint32_t seed) {
  ref::Bytes result;
  uint32_t state = seed * 2654435761u + 12345u;
  for (uint64_t index = 0; index < size; ++index) {
    state = state * 1103515245u + 12345u;
    result.push_back(static_cast<unsigned char>((state >> 16) & 0xFF));
  }
  return result;
}

ref::Bytes Repeat(unsigned char byte, uint64_t size) {
  return ref::Bytes(static_cast<std::size_t>(size), byte);
}

ref::Bytes AllByteValues() {
  ref::Bytes result;
  for (int value = 0; value < 256; ++value) {
    result.push_back(static_cast<unsigned char>(value));
  }
  return result;
}

void FlipBit(ref::Bytes& bytes, uint64_t bit_index) {
  const uint64_t byte_index = bit_index / 8;
  if (byte_index >= bytes.size()) {
    return;
  }
  bytes[static_cast<std::size_t>(byte_index)] = static_cast<unsigned char>(
      bytes[static_cast<std::size_t>(byte_index)] ^ (1u << (bit_index % 8)));
}

void FlipBitInFile(const std::filesystem::path& path, uint64_t bit_index) {
  ref::Bytes bytes = ReadFile(path);
  FlipBit(bytes, bit_index);
  WriteFile(path, bytes);
}

uint64_t FileBits(const std::filesystem::path& path) {
  return static_cast<uint64_t>(std::filesystem::file_size(path)) * 8;
}

void WriteFile(const std::filesystem::path& path, const ref::Bytes& bytes) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!bytes.empty()) {
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
  }
}

void WriteText(const std::filesystem::path& path, const std::string& text) {
  WriteFile(path, ref::FromString(text));
}

ref::Bytes ReadFile(const std::filesystem::path& path) {
  const std::string text = ReadWholeFile(path);
  return ref::FromString(text);
}

std::string ReadText(const std::filesystem::path& path) {
  return ReadWholeFile(path);
}

bool FilesEqual(const std::filesystem::path& left,
                const std::filesystem::path& right) {
  return ReadWholeFile(left) == ReadWholeFile(right);
}

std::string Hex(unsigned char byte) {
  const char* digits = "0123456789abcdef";
  std::string result;
  result.push_back(digits[(byte >> 4) & 0xF]);
  result.push_back(digits[byte & 0xF]);
  return result;
}

std::string Describe(const ref::Bytes& bytes, uint64_t limit) {
  std::string result;
  for (uint64_t index = 0; index < bytes.size() && index < limit; ++index) {
    if (index != 0) {
      result.push_back(' ');
    }
    result += Hex(bytes[static_cast<std::size_t>(index)]);
  }
  if (bytes.size() > limit) {
    result += " ...";
  }
  return result;
}

std::string PositionRole(int position, int size) {
  if (position == size) {
    return "общая чётность (последний бит блока)";
  }
  const std::vector<int> parity = ref::ParityPositions(size);
  for (std::size_t index = 0; index < parity.size(); ++index) {
    if (parity[index] == position) {
      return "контрольный бит Хэмминга";
    }
  }
  const std::vector<int> data = ref::DataPositions(size);
  for (std::size_t index = 0; index < data.size(); ++index) {
    if (data[index] == position) {
      return "данные, бит " + std::to_string(index);
    }
  }
  return "вне блока";
}

::testing::AssertionResult BytesEqual(const ref::Bytes& actual,
                                      const ref::Bytes& expected) {
  if (actual.size() != expected.size()) {
    return ::testing::AssertionFailure()
           << "длина " << actual.size() << " байт(а), ожидалось "
           << expected.size() << "\n  получено: " << Describe(actual, 32)
           << "\n  эталон  : " << Describe(expected, 32);
  }
  for (std::size_t index = 0; index < actual.size(); ++index) {
    if (actual[index] != expected[index]) {
      return ::testing::AssertionFailure()
             << "байт " << index << ": 0x" << Hex(actual[index])
             << ", ожидался 0x" << Hex(expected[index]) << " (всего "
             << actual.size() << " байт)"
             << "\n  получено: " << Describe(actual, 32)
             << "\n  эталон  : " << Describe(expected, 32);
    }
  }
  return ::testing::AssertionSuccess();
}

::testing::AssertionResult BlockEqual(const ref::Bits& actual,
                                      const ref::Bits& expected, int size) {
  if (actual.size() != expected.size()) {
    return ::testing::AssertionFailure()
           << "в блоке " << actual.size() << " бит(а), ожидалось "
           << expected.size();
  }
  std::string report;
  int wrong = 0;
  for (int position = 1; position <= size; ++position) {
    const std::size_t index = static_cast<std::size_t>(position - 1);
    if (index >= actual.size() || actual[index] == expected[index]) {
      continue;
    }
    ++wrong;
    if (wrong <= 8) {
      report += "\n    позиция " + std::to_string(position) + " — " +
                PositionRole(position, size) + ": " +
                std::to_string(static_cast<int>(actual[index])) +
                ", ожидался " + std::to_string(static_cast<int>(expected[index]));
    }
  }
  if (wrong == 0) {
    return ::testing::AssertionSuccess();
  }
  return ::testing::AssertionFailure()
         << "разошлись " << wrong << " бит(а) из " << size << report;
}

RunResult Run(const std::vector<std::string>& args,
              const std::filesystem::path& work_dir) {
  RunResult result;
  const std::filesystem::path out_path =
      work_dir / ("hamarc_out_" + std::to_string(Pid()) + ".txt");
  const std::filesystem::path err_path =
      work_dir / ("hamarc_err_" + std::to_string(Pid()) + ".txt");
  std::string command = "cd " + Quote(work_dir.string());
  for (std::size_t index = 0; index < args.size(); ++index) {
    command += (index == 0 ? " && " : " ");
    command += Quote(args[index]);
  }
  command += " > " + Quote(out_path.string());
  command += " 2> " + Quote(err_path.string());
  result.command = command;
  const int status = std::system(command.c_str());
#ifdef _WIN32
  result.code = status;
#else
  result.code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
  result.out = ReadWholeFile(out_path);
  result.err = ReadWholeFile(err_path);
  std::filesystem::remove(out_path);
  std::filesystem::remove(err_path);
  return result;
}

void TempTest::SetUp() {
  previous_ = std::filesystem::current_path();
  const ::testing::TestInfo* info =
      ::testing::UnitTest::GetInstance()->current_test_info();
  std::string name = std::string(info->test_suite_name()) + "_" + info->name();
  for (std::size_t index = 0; index < name.size(); ++index) {
    if (name[index] == '/' || name[index] == '\\') {
      name[index] = '_';
    }
  }
  dir_ = std::filesystem::temp_directory_path() /
         ("hamarc_" + std::to_string(Pid()) + "_" + name);
  std::filesystem::remove_all(dir_);
  std::filesystem::create_directories(dir_);
  std::filesystem::current_path(dir_);
}

void TempTest::TearDown() {
  std::filesystem::current_path(previous_);
  std::error_code error;
  std::filesystem::remove_all(dir_, error);
}

}  // namespace support
