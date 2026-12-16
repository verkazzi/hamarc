# Набор тестов для защиты лабораторной 4 (HamArc)

Этот каталог добавлен поверх лабы и **ничего в ней не меняет**: ни `lib/`, ни
`bin/`, ни `tests/`, ни корневой `CMakeLists.txt`. Он собирается отдельно, своим
`CMakeLists.txt`, и нужен ровно для одного сценария: преподаватель вносит **один**
баг в произвольную строку кода, и его надо найти за ограниченное время.

Главное свойство набора: упавший тест **называет сломанную функцию**, а не просто
показывает два несовпавших байта.

> Ветку `tests-harness` **не вливай в `main` перед сдачей**. Сдавать нужно свой
> код; набор тестов — отдельная ветка для подготовки.

## Быстрый старт (WSL / Ubuntu)

```bash
cd harness
cmake --preset default          # сконфигурировать (скачает googletest)
cmake --build --preset default -j4
ctest --preset default          # прогнать всё, стоп на первом упавшем тесте
```

Нужны `cmake` (от 3.22), `g++` с C++23 и доступ в интернет на первую
конфигурацию. Если googletest уже стоит в системе (`libgtest-dev`), он
подхватится через `FIND_PACKAGE_ARGS` и качать ничего не будет.

Всё работает штатными `cmake` и `ctest`. Никаких shell-скриптов в обязательном
пути нет.

## Все команды

```bash
cmake --preset default                  # сконфигурировать один раз
cmake --build --preset default -j4      # пересобрать после правки лабы
ctest --preset default                  # все слои, стоп на первом упавшем
ctest --preset L0                       # только отдельные функции — начинать отсюда
ctest --preset all                      # не останавливаться, показать все падения

ctest --test-dir build -R L0Hamming --output-on-failure   # один набор по имени
ctest --test-dir build --rerun-failed --output-on-failure # только то, что упало
ctest --test-dir build -L L0 -N                           # список тестов слоя
./build/probe_hamming                                     # программа слоя целиком, быстрее ctest
```

Каждый тест под `ctest` — отдельный процесс, поэтому `--stop-on-failure` (он
включён в пресете `default`) останавливается ровно на первом упавшем тесте и в
выводе нет чужих ошибок.

Переменная `HAMARC_TEST_BUDGET=fast` прореживает переборы (набор тестов и
ассерций тот же, точек меньше) — нужна мутационному скрипту.

### Необязательно: санитайзеры

```bash
cmake --preset san
cmake --build --preset san -j4
ctest --preset san
```

Отдельный пресет, не обязателен. Ловит то, что иначе проходит молча: выход за
границы `std::vector` в кодеке. На WSL работает из коробки (`g++`), отдельный
clang не нужен. На чистом коде лабы всё зелёное и под санитайзерами —
предупреждений нет.

На macOS с системным AppleClang ASan-бинарник падает ещё до `main`
(`AddressSanitizer: CHECK failed: sanitizer_malloc_mac.inc`), это известная
беда самого санитайзера, а не набора; лечится своим clang:
`cmake --preset san -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++`.
В WSL такой проблемы нет.

## Итого 181 тест

| Слой | Тестов | Файл лабы | Что проверяется |
|---|---|---|---|
| `L0Hamming_*` | 50 | `lib/hamming.cpp` | каждая функция по отдельности: `CountCheckBits`, `SizeBlock`, `PlaceForCheck`, `PlaceInformBits`, `PlaceCheckBits`, `LastBit`, `Syndrome`, `LastBitCheck`, `Correct`, `ExtractInformBits`, `Encode`, `CorrectMistake`, `Decode`, `BytesToBits`, `BitsToBytes`, `EncodeBytes`, `DecodeBytes`, `CountBlockBytes` |
| `L0Storage.*` | 36 | `lib/storage.cpp` | `kSigna`, `kMaxBlockSize`, `WriteByte`, `ReadByte`, `WriteNumber`, `ReadNumber`, `WriteHeaderArchive`, `ReadHeaderArchive`, `RewriteFileCount`, `WriteInfoFile`, `ReadInfoFile`, `NextBlockSize`, `WriteFile`, `ExtractFile`, `NextFile`, `CopyFile`, `CopyRest` |
| `L0Parser_*` | 19 | `lib/parser.cpp` | `LongOptions` всеми написаниями, `ShortOptions` всеми буквами, `Options` по формам `-f` / `--file` / `--file=` |
| `L0Core.*` | 14 | `lib/core_logic.cpp` | `IsGoodBlockSize`, `FindName`, `AllFound` полным перебором масок, `AddFile`, `DeleteToTemp` |
| `L1Hamming_*` | 11 | `lib/hamming.cpp` | кодек целиком: вердикты декодера, раскладка бит, контрольные биты, общая чётность, байты блока против эталона, полный перебор одиночных и двойных ошибок |
| `L2Storage.*` | 8 | `lib/storage.cpp` | формат архива на диске: заголовок, цепочка записей, позиции потоков, исправление одиночных ошибок в служебной части |
| `L3Parser.*` | 7 | `lib/parser.cpp` | целые командные строки |
| `L4Core.*` | 23 | `lib/core_logic.cpp` | шесть операций прямыми вызовами, архивы против эталона побайтово, битые и обрезанные архивы, `.tmp` |
| `L5Cli.*` | 13 | `bin/main.cpp` | коды возврата, точные тексты в `stderr`, формат `--list`, полный сценарий create → append → delete → concatenate → list → extract, сценарий преподавателя |

Прогон занимает около **3 секунд** через `ctest` (181 отдельный процесс).

Слои идут снизу вверх по зависимостям, поэтому первый упавший слой — самый
нижний сломанный уровень. Если `L0Hamming` и `L1` зелёные, кодек цел, и баг
выше.

## Как читать упавший тест

Сначала смотри слой **L0**: тест называет функцию и показывает вход, на котором
она соврала.

```
7/181 Test #7: L0Hamming_PlaceForCheck.EveryValueUpToBlockLimit ...***Failed

функция PlaceForCheck(1) вернула false, ожидалось true
(контрольные биты стоят на позициях-степенях двойки)

   ищи баг здесь: lib/hamming.cpp, сломанная функция названа выше
```

Чинить можно сразу, без разбора байтов архива.

Ещё пример — сбитый порядок байтов:

```
функция WriteNumber(1, 2): младший байт пишется первым, каждый байт — отдельным блоком
  получено: 00 00 07 10
  эталон  : 07 10 00 00
```

### Таблица «упал такой-то тест → сломана такая-то функция»

Для L0 имя функции стоит прямо в сообщении. Для слоёв выше:

| Тест | Что сломано, если он упал |
|---|---|
| `L1Hamming_Layout.StatusOnReferenceBlocks` | `Syndrome`, `LastBitCheck`, порядок веток в `CorrectMistake` |
| `L1Hamming_Layout.DataBitsLiveInTheirPositions` | `PlaceForCheck`, `PlaceInformBits` (съехала раскладка данных) |
| `L1Hamming_Layout.ParityBitsMatchReference` | `PlaceCheckBits` (данные уже на местах, значит виноват паритет) |
| `L1Hamming_Layout.OverallParityMakesEvenNumberOfOnes` | `LastBit` |
| `L1Hamming_Codec.*` | `Encode`, `EncodeBytes`, `BitsToBytes`, `BytesToBits`, `CountBlockBytes` |
| `L1Hamming_Errors.*` | `Correct`, `CorrectMistake`, `DecodeBytes` |
| `L2Storage.ArchiveBytesMatchReference` | `WriteHeaderArchive`, `WriteInfoFile`, `WriteFile` (порядок или состав полей) |
| `L2Storage.ReadBackEveryEntryInOrder` | `ReadHeaderArchive`, `ReadInfoFile`, `ExtractFile` (разъехались позиции потока) |
| `L2Storage.SkipAndCopyLeaveTheSamePosition` | `NextFile` или `CopyFile` (один проходит не столько байт, сколько другой) |
| `L2Storage.SingleBitErrorAnywhereInHeaderIsRepaired` | `ReadByte`, `DecodeBytes` (исправление ошибки сломано) |
| `L3Parser.*` | `Options`, `ShortOptions`, `LongOptions` |
| `L4Core.CreateArchiveMatchesReference` | `CreateArchive`, `AddFile` |
| `L4Core.ListArchive*` | `ListArchive`, формат вывода |
| `L4Core.ExtractArchive*` | `ExtractArchive`, `FindName`, `AllFound` |
| `L4Core.AppendToArchive*` | `AppendToArchive`, `RewriteFileCount` |
| `L4Core.DeleteFromArchive*` | `DeleteFromArchive`, `DeleteToTemp` |
| `L4Core.ConcatenateArchives*` | `ConcatenateArchives`, `CopyRest` |
| `L4Core.FullScenario` | сборка операций друг с другом |
| `L5Cli.*` | `bin/main.cpp`: цепочка `if`, коды возврата, тексты в `stderr` |

## Как устроена проверка

**Приём 1 — тесты внутренних функций.** Часть помощников лабы (`WriteByte`,
`ReadByte`, `NextBlockSize`, `IsGoodBlockSize`, `FindName`, `AllFound`,
`AddFile`, `DeleteToTemp`) не объявлена в заголовках, а константа `kSigna` имеет
внутреннее связывание и снаружи вообще не видна. Поэтому тестовая единица
трансляции подключает файл лабы целиком:

```cpp
#include "storage.cpp"  // NOLINT
```

Два следствия, из-за которых в `CMakeLists.txt` по программе на файл:

* два подключённых файла лабы в одной единице трансляции столкнулись бы
  одноимёнными помощниками;
* программа **не линкует библиотеку, содержащую подключённый файл**, иначе
  дублирующиеся символы. Линкуются только соседние: `probe_storage` линкует
  `lab_hamming`, `probe_core` — `lab_storage` и `lab_hamming`.

**Приём 2 — независимый эталон** в `src/reference.cpp`. Проверка «закодировали —
раскодировали — совпало» бесполезна против парного бага в кодере и декодере.
Поэтому эталон написан заново, по тому, что реально делает код лабы, и
намеренно другой структурой: контрольные биты считаются **рассылкой** (каждый
бит данных рассыпается по всем паритетам, в номер которых входит), а у лабы —
**сборкой** (каждый паритет собирает свои позиции). Тесты сравнивают **байты**
архива лабы с байтами эталона. Сам эталон закреплён руками посчитанными
векторами (`L0Hamming_EncodeBytes.HandCountedVectors`, `HandTable`,
`HandCountedBlock`).

**Приём 3 — подсказка «ищи баг здесь».** Вместо `gtest_main` — свой `main`
(`src/test_main.cpp`) со слушателем `::testing::EmptyTestEventListener`, который
в `OnTestEnd` печатает файл лабы по префиксу имени набора. Под `ctest` каждый
тест — отдельный процесс, так что подсказку больше неоткуда взять.

**Приём 4 — порча данных.** Перебор одиночных битовых ошибок (полный там, где
влезает): декодер обязан исправить. Двойные ошибки: обязан сообщить, что не
может. Это же делается и на уровне целого архива.

### Формат архива, как его пишет лаба

Каждый служебный байт кодируется **отдельным** блоком Хэмминга (payload 1 байт →
`CountBlockBytes(1)` = 2 байта на диске). Данные файла режутся на куски по
`block_size` байт, каждый кусок — один блок.

```
заголовок: 'H' 'A' 'F' '1'            4 блока по 1 байту
           число файлов, 4 байта LE    4 блока по 1 байту   (смещение 8)
запись:    длина имени, 2 байта LE     2 блока
           имя, по байту               по блоку на символ
           размер файла, 8 байт LE     8 блоков
           размер блока, 2 байта LE    2 блока
           данные                      кусками по block_size
```

Раскладка блока (позиции 1..size-1, бит позиции `p` лежит в `block[p-1]`):
степени двойки — контрольные биты, остальное — данные по порядку, а
`block[size-1]` — общая чётность всех предыдущих. Биты внутри байта идут от
младшего к старшему. `size = 8n + r + 1`, где `r` — минимальное число, при
котором `2^r >= 8n + 1 + r`.

## Проверка самих тестов: мутационный прогон

```bash
python3 scripts/mutants.py                      # весь lib/ и bin/
python3 scripts/mutants.py --files lib/hamming.cpp
python3 scripts/mutants.py --jobs 8 --budget 900 --report survivors.txt
```

Скрипт копирует `lib/` и `bin/` во временные папки воркеров (репозиторий лабы не
трогается), вносит по одной правке на строку, пересобирает и гоняет тесты в
быстром режиме с остановкой на первой ошибке. Выживший мутант — строка, баг в
которой набор не ловит.

> Прогон занимает около пяти минут и **на итоговой версии набора не
> повторялся**. Он делался один раз на промежуточной версии: 212 мутантов,
> 171 убит, 11 по таймауту (зависание — тоже пойманный баг), 30 выжило. Все
> выжившие были разобраны; те, что были настоящими дырами, закрыты тестами
> (`SyndromePointingPastTheBlockIsUncorrectable`, `WritersReportBrokenOutputStream`,
> обрывы записи в `ReadInfoFile`, `DeleteToTempFailsOnTruncatedRecord`,
> `DeleteToTempFailsOnTruncatedData`, `ExtractArchiveFailsOnTruncatedRecord`,
> `ExtractArchiveFailsWhenOutputCannotBeOpened`,
> `CreateArchiveFailsWhenArchiveCannotBeOpened`, проверка всего списка в
> `AppendToArchiveRejectsBadInput`). Остальные разобраны ниже.
> Вместо мутационного прогона набор проверен ручной инъекцией 13 разных багов
> во временную копию лабы: каждый раз падал нужный тест и называл нужную
> функцию.

### Выжившие мутанты и почему это нормально

Часть строк лабы такова, что их изменение не меняет наблюдаемого поведения или
недостижима, и это не дыра в покрытии:

* `storage.cpp`, `NextBlockSize`: `bytes_ost<block_size` против `<=` — при
  равенстве обе ветки возвращают одно и то же число;
* `storage.cpp`, `CopyRest`: размер буфера 65536 — меняет только число витков
  цикла (границы вокруг буфера проверяются тестом `CopyRestCopiesFromCurrentPosition`
  на 65535, 65536, 65537 и 200000 байт);
* `hamming.cpp`, `Correct`: защита `syndrome<size_block` недостижима — вызывающий
  `CorrectMistake` уже отсеял такой синдром раньше (ловится только под
  `--preset san`, как выход за границы буфера);
* `hamming.cpp`, `PlaceForCheck`: начальное `int j=0` — цикл `while` всё равно
  доводит `j` до нужного значения при любом стартовом значении ≤ искомого;
* инициализации вида `uint32_t file_count=0`, `uint64_t count=0`,
  `uint8_t byte=0` в `core_logic.cpp` и `storage.cpp` — переменная всегда
  перезаписывается чтением до первого использования;
* `storage.cpp:8`, длина массива `const char kSigna[4]` — содержимое не
  меняется, пятый элемент никто не читает;
* вторые и последующие `if (!Write...) return false;` внутри одной функции
  (`WriteInfoFile`, `WriteHeaderArchive`): если поток вывода сломался, первая же
  проверка возвращает `false`, до остальных дело не доходит;
* `core_logic.cpp:69` (`return false` после неудачной `WriteHeaderArchive`) и
  `core_logic.cpp:128`, `core_logic.cpp:164` — чтобы туда попасть, нужно, чтобы
  открытие файла прошло, а запись провалилась;
* `core_logic.cpp:86`, `core_logic.cpp:102` (`if (!NextFile(...)) return false`)
  — `NextFile` делает `seekg` вперёд, а перемотка за конец файла в C++ успешна,
  так что эта ветка срабатывает только на уже сломанном потоке. Следствие — см.
  особенность 9 ниже.

## Известные особенности их кода

Это не подсунутые баги, а слабые места самой лабы. Набор остаётся зелёным и с
ними, чтобы на защите не было ложной тревоги. Чинить их **не нужно**, но знать
полезно: если преподаватель ткнёт в одно из них, это не «мой баг».

1. **Нет опции размера блока.** `OptionStruct::data_bytes_` всегда равно 8:
   `parser.cpp` не разбирает ни `-b`, ни `--block-size`. Поле есть, читается
   `CreateArchive` и `AppendToArchive`, но задать его из командной строки
   нельзя. Тесты слоя L4 вызывают операции напрямую и проверяют все размеры
   блока, а L5 — только значение по умолчанию.
2. **Неизвестные опции молча игнорируются.** `hamarc -z --nonsense -f a.haf`
   отработает так, будто этих слов не было. `Options` возвращает `false` только
   в одном случае: `-f`/`--file` без значения.
3. **`-create` попадает в список файлов.** Аргумент длиной не 2 и без второго
   дефиса не считается опцией и уходит в `file_names_`.
4. **Значение после `-f` берётся буквально.** `hamarc -c -f -l x.txt` создаст
   архив с именем `-l`.
5. **Недописанные файлы при ошибке.** `--create` и `--concatenate` оставляют на
   диске обрезанный архив, `--extract` — обрезанный файл, `--append` — неполную
   запись в конце архива. Отката нет.
6. **Имя из архива не проверяется.** `--extract` открывает файл по имени,
   записанному в архиве, не проверяя `/` и `..`.
7. **`--concatenate` сравнивает пути как строки.** `a.haf` и `./a.haf` для него
   разные файлы, так что архив назначения можно затереть до чтения.
8. **`--append` не проверяет повторы.** Один и тот же файл можно дописать
   дважды; `--delete` потом удалит обе записи разом.
9. **`--list` не замечает завравшийся размер.** `NextFile` перематывает поток
   вперёд, а перемотка за конец файла считается успешной, поэтому запись,
   обещающая больше данных, чем есть в архиве, печатается и `--list`
   возвращает 0. `--extract` на том же архиве честно падает.

## Что делать на защите

1. `cmake --build --preset default -j4 && ctest --preset default` — если упал
   тест слоя L0, он прямо называет сломанную функцию и вход, на котором она
   врёт. Этого обычно достаточно.
2. Если L0 зелёный, а выше красное, баг в сборке функций, а не в них самих:
   смотри таблицу «упал такой-то тест → сломана такая-то функция».
3. Если всё зелёное, а баг обещан, прогнать `ctest --preset san`: часть багов —
   это выход за границы буфера, который без санитайзера проходит молча.
4. Если и там чисто, смотреть раздел «выжившие мутанты»: там перечислены строки,
   изменение которых ничего не меняет.
5. `ctest --test-dir build -R L0Storage --output-on-failure` — гонять один набор,
   пока правишь код; потом `ctest --test-dir build --rerun-failed`.
