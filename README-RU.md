# LogIt++ Library
![LogIt++ Logo](docs/logo-640x320.png)

## Обзор

**LogIt++** — макро-ориентированная библиотека логирования на C++. Ядро и
большинство встроенных бэкендов поддерживают `C++11`; интеграции OTLP,
Prometheus HTTP server и MDBX требуют `C++17`. Библиотека сочетает лёгкие
макросы инструментирования с настраиваемыми бэкендами (консоль, файлы,
память, системные/crash-логгеры, OTLP, Prometheus, MDBX и пользовательские
приёмники). Большинство обычных native-бэкендов асинхронны по умолчанию, но
специализированные бэкенды могут быть синхронными или иметь собственную
очередь и worker.

Ключевые особенности:

- **Макро-ориентированный API.** Единые семейства макросов (`LOGIT_<LEVEL>`, `LOGIT_PRINTF_<LEVEL>`, `LOGIT_STREAM_<LEVEL>` и др.) покрывают мгновенные сообщения, форматирование в стиле `printf`, потоковый вывод, ограничения частоты и работу с тегами. Определите `LOGIT_SHORT_NAME` перед подключением `<logit.hpp>`, чтобы включить компактные алиасы `LOG_I`, `LOG_WPF`, `LOG_S_INFO` и другие.
- **Гибкое форматирование и маршрутизация.** Настраивайте шаблоны формата,
  комбинируйте консольные, файловые, системные, telemetry- и storage-бэкенды
  или подключайте собственные реализации логгеров.
- **Настраиваемая доставка.** Обычные native-бэкенды используют асинхронные
  очереди по умолчанию; размер очереди, политика переполнения, dedicated
  executor и синхронный режим настраиваются для поддерживаемых бэкендов.

Обычное использование библиотеки строится вокруг публичных семейств макросов
`LOGIT_*` / `LOG_*`. Выбирайте семейство под нужный стиль логирования:
обычный вызов, `printf`, потоковый вывод, условие, таргетирование или
scope-замер.

## Структура заголовков

Библиотека включает несколько самодостаточных «зонтичных» заголовков, которые подготавливают зависимости в правильном порядке:

| Точка входа | Назначение |
|-------------|------------|
| `<logit.hpp>` | Подключает конфигурацию, перечисления, утилиты, форматтеры, все логгеры, синглтон `Logger` и публичные макросы. |
| `<logit/utils.hpp>` | Собирает модуль `logit/utils/`, включая `LogRecord`, утилиты форматирования и работы с аргументами. |
| `<logit/formatter.hpp>` | Предоставляет интерфейсы форматтеров и стандартный компилятор паттернов. |
| `<logit/loggers.hpp>` | Экспортирует готовые бэкенды логгеров и подготавливает их внутренние зависимости. |

Обычному прикладному коду достаточно `<logit.hpp>`. Если вы работаете напрямую с конкретным типом модуля и подключаете листовой заголовок явно, соблюдайте правило **NHR (Nearest Header Requirement)**: сначала подключите соответствующий зонтик, затем конкретный файл, например для прямого использования `MemoryLogger`:

```cpp
#include <logit/loggers.hpp>
#include <logit/loggers/MemoryLogger.hpp>
```

Внутренние файлы из `logit/detail/` предназначены только для реализации и не должны подключаться напрямую пользователями.

Ниже приведены примеры макросов; также загляните в каталог `examples/` с отдельными сценариями, включая настройку очереди и обработку аварийного завершения.

Дополнительные руководства и карта документации:

- [`docs/quickstart.md`](docs/quickstart.md) — краткий старт и карта документации.
- [`docs/installation.md`](docs/installation.md) — установка через CMake, vendored и installed package сценарии.
- [`docs/backends.md`](docs/backends.md) — матрица бэкендов, платформ, зависимостей и packaging.
- [`docs/configuration-loading-RU.md`](docs/configuration-loading-RU.md) — parser-neutral pipeline конфигурации и optional JSON frontend.
- [`docs/benchmarks.md`](docs/benchmarks.md) — методика benchmark и исторический snapshot.
- [`docs/comparison-RU.md`](docs/comparison-RU.md) — сравнение со spdlog, Quill, Boost.Log, glog и IceCream-Cpp.

- [`docs/OtlpHttpLogger.md`](docs/OtlpHttpLogger.md) — OTLP/HTTP, callback-экспорт, атрибуты, retries, разбиение payload и сжатие.
- [`docs/PrometheusLogger.md`](docs/PrometheusLogger.md) — payload/server-бэкенды, registry, scrape и ограничения.
- [`docs/TaskExecutor.md`](docs/TaskExecutor.md) — варианты очереди, политики переполнения, hot resize и lifecycle.
- [`docs/backpressure.md`](docs/backpressure.md) — настройка очереди и счётчики отброшенных задач.
- [`docs/future-plans.md`](docs/future-plans.md) — чеклист roadmap с разделением готовых, планируемых и отложенных задач.
- [`docs/adr/README.md`](docs/adr/README.md) — архитектурные решения, границы публичного API и записи о совместимости.

## Примеры макросов

### Полные макросы

```cpp
#include <logit.hpp>

int main() {
    LOGIT_ADD_CONSOLE_DEFAULT();
    LOGIT_SET_MAX_QUEUE(32);
    LOGIT_SET_QUEUE_POLICY(LOGIT_QUEUE_DROP);

    const bool verbose = true;
    int attempt = 1;
    double latency_ms = 12.5;

    LOGIT_TRACE0();
    LOGIT_DEBUG_IF(verbose, "Подробная диагностика включена");
    LOGIT_INFO("Запуск сервиса", attempt);
    LOGIT_WARN_ONCE("инициализация подсистемы");
    LOGIT_ERROR_EVERY_N(3, "повторное подключение", attempt);
    LOGIT_ERROR_THROTTLE(250, "сбой не устранён");
    LOGIT_PRINTF_WARN("Задержка %.2f ms", latency_ms);
    LOGIT_FORMAT_INFO("%.2f", 1.23f, 4.56f);
    LOGIT_INFO_TAG(({{"order_id", 123}, {"side", "BUY"}}), "отправлен ордер");
    LOGIT_SECTION("Proxy");
    LOGIT_RAW("Proxy enabled: False");
    LOGIT_STREAM_INFO() << "Потоковый вывод: " << attempt;

    LOGIT_WAIT();
}
```

### Короткие алиасы

Определите `LOGIT_SHORT_NAME` перед подключением `<logit.hpp>`, чтобы использовать односимвольные префиксы уровней:

```cpp
#define LOGIT_SHORT_NAME
#include <logit.hpp>

void short_names_demo() {
    LOGIT_ADD_CONSOLE_DEFAULT(); // вызывайте один раз при инициализации

    int attempt = 2;

    LOG_I("Короткий алиас для INFO");
    LOG_IPF("Попытка %d завершена", attempt);
    LOG_W("Предупреждение");
    LOG_WPF("Повтор %d/3", attempt);
    LOG_S_INFO() << "Потоковый алиас " << attempt;
}
```

Самодостаточный пример, который объединяет настройки и намеренно завершает работу после fatal-сообщения, расположен в `examples/example_logit_minimal_crash.cpp`.

### Диагностический контекст (MDC/NDC)

При `LOGIT_WITH_CONTEXT=ON` можно хранить thread-local пары MDC и вложенный
стек NDC. Эти значения доступны в форматтере через `%K`, `%K{key}` и `%J`.

```cpp
LOGIT_MDC_PUT("request_id", "req-42");
{
    LOGIT_NDC_GUARD("checkout");
    LOGIT_INFO("обработка заказа");
}
LOGIT_MDC_CLEAR();
```

### Макросы системных ошибок

`LOGIT_SYSERR_<LEVEL>` захватывает текущее значение `errno` (или `GetLastError()` в Windows) и добавляет расшифровку ошибки к исходному сообщению, чтобы в логе оставался как контекст, так и код сбоя. При необходимости можно явно выбрать платформу через `LOGIT_PERROR_<LEVEL>` или `LOGIT_WINERR_<LEVEL>`.

```cpp
#include <logit.hpp>
#include <fcntl.h>

int main() {
    LOGIT_ADD_CONSOLE_DEFAULT();

    if (::open("missing.cfg", O_RDONLY) == -1) {
        LOGIT_SYSERR_ERROR("Не удалось открыть конфигурацию");
    }

    LOGIT_WAIT();
}
```

Формат суффикса можно изменить на этапе компиляции с помощью макросов из `config.hpp`:

```cpp
#define LOGIT_OS_ERROR_JOIN " <- "
#define LOGIT_POSIX_ERROR_PATTERN "[%s] errno=%d (%s)"
#define LOGIT_WINDOWS_ERROR_PATTERN "[%s] GetLastError=%lu (%s)"
#include <logit.hpp>

// ... далее в коде ...
LOGIT_SYSERR_ERROR("Ошибка удаления временного каталога");
```

### Таргетированные, условные и scope-макросы

Помимо базовых вызовов, библиотека предоставляет канонические семейства для
адресного логирования в конкретный бэкенд, условного вывода и измерения
длительности scope.

```cpp
#include <logit.hpp>

void process_request(bool verbose, double latency_ms) {
    LOGIT_ADD_CONSOLE_DEFAULT();
    LOGIT_ADD_UNIQUE_FILE_LOGGER_DEFAULT_SINGLE_MODE();

    LOGIT_INFO_TO(1, "Сообщение только для логгера с индексом 1");
    LOGIT_PRINTF_INFO_IF(verbose, "Latency %.2f ms", latency_ms);

    LOGIT_SCOPE_INFO("process_request");
    LOGIT_SCOPE_PRINTF_WARN_T(50, "slow path latency=%.2f ms", latency_ms);

    LOGIT_WAIT();
}
```

### Буфер последних логов в памяти

Для удалённого управления, диагностических endpoint-ов и операторских
инструментов можно зарегистрировать отдельный in-memory backend и получать
снимок последних логов по индексу логгера.

```cpp
#include <logit.hpp>

int main() {
    LOGIT_ADD_MEMORY_LOGGER_SINGLE_MODE(1000, 1024 * 1024, 24LL * 60 * 60 * 1000); // индекс 0

    LOGIT_INFO_TO(0, "remote-ready info");
    LOGIT_WARN_TO(0, "latest warning");

    const auto lines = LOGIT_GET_BUFFERED_STRINGS(0);
    const auto entries = LOGIT_GET_BUFFERED_ENTRIES(0);
    const auto level = LOGIT_GET_LOG_LEVEL(0);

    (void)lines;
    (void)entries;
    (void)level;
}
```

`MemoryLogger` возвращает снимки в хронологическом порядке: от старых записей к
новым. Параметр `max_bytes` ограничивает суммарный объём именно
отформатированных текстов сообщений, а не полный memory footprint каждого
`BufferedLogEntry`. Snapshot-чтение не берёт глобальный `exec_mx` из `Logger`,
но по-прежнему синхронизируется на собственном mutex самого memory-backend-а,
пока копирует текущий буфер.

Файловые backend-ы также поддерживают доступ к уже сохранённым логам через
`LOGIT_LIST_LOG_FILES(index)`, `LOGIT_READ_LOG_FILE(index, path)` и
`LOGIT_READ_LOG_FILES(index, paths)`. Эти helpers читают только то, что уже
успело попасть на диск, и не дренируют асинхронные очереди. Rotated-файлы `.gz`
и `.zst` распаковываются, когда включена соответствующая feature; иначе read
result возвращает `ok == false`. Используйте `MemoryLogger` для почти real-time
снимков, а файловые API — для операционного чтения логов за сегодня или
предыдущие дни.

### Структурированные и telemetry-бэкенды

В асинхронном режиме `OtlpHttpLogger::wait()` ждёт обработки очереди,
сериализации, отправки всех частей пакета и окончательного ответа HTTP с учётом
повторов. `FailedExportCount` учитывает неудачные попытки и при успешном повторе.

Опциональный `LOGIT_WITH_MDBX` сохраняет структурированные записи и большие
payload в MDBX через `mdbx-containers`. `LOGIT_WITH_OTLP` включает OTLP-экспортёры:
`OtlpHttpLogger` отправляет HTTP через kurlyk, а `OtlpPayloadLogger` передаёт
сериализованные payload через callback. `LOGIT_WITH_PROMETHEUS` предоставляет callback с
Prometheus text payload, а `LOGIT_WITH_PROMETHEUS_SERVER` — встроенный endpoint
`/metrics`. Подробные настройки и ограничения install-сценария описаны в
английских руководствах `docs/`.

При положительном лимите `MdbxLogger::read_recent_result(limit, period_ms, order)`
выбирает последние записи по метке времени и порядковому номеру, затем
упорядочивает их для вывода. Обратный курсор декодирует только выбранные
записи. При ошибке в них метод возвращает ошибку без частичного результата.
Более ранние записи за пределами выборки он пропускает. Нулевой лимит
означает чтение и проверку всех записей в интервале. Чтение выполняется
синхронно и не ожидает сброса очереди записи.

`ConsoleLogger::Config::routes` позволяет направлять диапазоны уровней в
`std::cout`, `std::cerr` или пользовательский поток. Макросы
`LOGIT_CLEAR_LOGGER` и `LOGIT_CLEAR_ALL_LOGGERS` очищают поддерживаемые
буферы/хранилища и возвращают `LogClearResult`.

При асинхронном выводе поток, цвет и метка времени фиксируются при отправке
сообщения. Если запись в консоль остановилась, блокировка конфигурации остаётся
свободной. Пока в очереди есть место, можно добавлять новые записи. При
заполнении действует выбранная политика переполнения. Остальные задания того
же рабочего потока ждут окончания записи. Для изоляции медленной консоли от
других журналов используйте выделенный исполнитель.

Сохраняйте пользовательские потоки вывода до возврата из `wait()` или
`shutdown()`. Это касается и потоков, удалённых из маршрутов через
`set_config()`. Оба метода учитывают задания прежних конфигураций.
Синхронная запись, остановка выделенного исполнителя и ожидание завершения
заданий могут затянуться на неопределённое время, если вывод не возобновится.

При чтении строковых и числовых параметров библиотека освобождает реестр до
обращения к логгеру. Пока один поток ждёт путь к файлу, другой может
регистрировать логгеры. При завершении работы реестр перестаёт принимать
новые запросы и ждёт окончания начатого чтения до остановки логгеров.
Вызов `shutdown()` из самого метода чтения приведёт к ожиданию собственного
возврата.

Во время `LOGIT_WAIT()` отправители сообщений в `FileLogger`, `UniqueFileLogger`
и `WindowsDebugLogger` могут ждать завершения вывода. Предельное время ожидания
не задано. Обработчики подписок `MemoryLogger` и обработчики данных Prometheus
при `emit_on_log=true` выполняются в вызывающем потоке. Если важна задержка
ответа, избегайте в этом потоке общего ожидания и блокирующих обработчиков.

## Обратное давление и горячее изменение размера

Асинхронный `TaskExecutor` поддерживает как очередь на основе `std::deque` под мьютексом, так и опциональный lock-free MPSC ring
 (включается флагом `LOGIT_USE_MPSC_RING`). Имена политик переполнения (`Block`, `DropNewest`, `DropOldest`) доступны в обеих
 конфигурациях, но семантика `DropOldest` различается: deque удаляет старую принятую задачу, а MPSC намеренно отбрасывает **входящую**, чтобы не нарушать порядок уже приня
тых. Кольцевой буфер по умолчанию вмещает `LOGIT_TASK_EXECUTOR_DEFAULT_RING_CAPACITY` задач (1024) и может быть перенастроен ком
бинацией `LOGIT_SET_MAX_QUEUE(...)` с этим макросом, если приложению требуется другой базовый объём. В сборках с MPSC допускаетс
я "горячее" изменение размера очереди без потери принятых задач — продюсеры кратковременно ждут, пока поток-воркер пересобирает
буфер.

## Возможности

- **Гибкое форматирование логов**: 

Настраивайте формат сообщений логов с помощью паттернов. Вы можете переопределить паттерны через макросы или указать их напрямую при добавлении бэкенда логгера. Поддерживаются как стандартные флаги форматирования (`%H`, `%M`, `%S`, `%v` и другие), так и специальные, такие как `%N([...])` для указания fallback-логов без аргументов.

```
#define LOGIT_CONSOLE_PATTERN "%H:%M:%S.%e | %^%N([%!g:%#])%v%$"

try {
    throw std::runtime_error("An example runtime error");
} catch (const std::exception& ex) {
    LOGIT_FATAL(ex);
}

// Вывод:
> 23:59:59.128 | An example runtime error
```

- **Логирование с использованием макросов**: 

Легко логируйте переменные и сообщения с помощью макросов. Выберите макрос в зависимости от стиля форматирования:

* `LOGIT_PRINTF_<LEVEL>` повторяет поведение функции `printf` и позволяет задавать формат для каждого аргумента.
* `LOGIT_FORMAT_<LEVEL>` применяет один и тот же формат ко всему списку аргументов.

```
float someFloat = 123.456f;
int someInt = 789;
LOGIT_INFO(someFloat, someInt);

auto now = std::chrono::system_clock::now();
LOGIT_PRINT_INFO("TimePoint example: ", now);
LOGIT_PRINTF_INFO("%.2f %d", someFloat, someInt); // как printf
LOGIT_FORMAT_INFO("%.2f", someFloat, 654.321f);  // один формат для всех аргументов
```

- **Фильтры и ограничение частоты логов**:

Сократите шум от повторяющихся сообщений с помощью макросов `LOGIT_WARN_ONCE`,
`LOGIT_INFO_EVERY_N` и `LOGIT_ERROR_THROTTLE`. Макросы с суффиксом
`_THROTTLE` (например, `LOGIT_INFO_THROTTLE`) ограничивают вывод одним
сообщением за заданный промежуток времени.

```cpp
for (int i = 0; i < 10; ++i) {
    LOGIT_WARN_ONCE("initializing");                    // выводится один раз
    LOGIT_INFO_EVERY_N(3, "heartbeat", i);              // каждое 3-е сообщение
    LOGIT_ERROR_THROTTLE(200, "repeated error");        // не чаще 1 раза/200 мс
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
}
```

- **Поддержка нескольких бэкендов**:

Легко настройте логгеры для вывода в консоль и файлы. При необходимости добавьте отправку сообщений на сервер или в базу данных, создавая собственные бэкенды.

```
// Добавление трёх бэкендов: консольного, файлового и уникального файлового логгера
LOGIT_ADD_CONSOLE_DEFAULT();
LOGIT_ADD_FILE_LOGGER_DEFAULT();
LOGIT_ADD_UNIQUE_FILE_LOGGER_DEFAULT_SINGLE_MODE();
```

- **Системные бэкенды**:

Использование системных журналов: `SyslogLogger` для POSIX `syslog` и `EventLogLogger` для Windows Event Log.

- **Асинхронное логирование**:

Большинство обычных native-бэкендов по умолчанию работают асинхронно.
Crash-бэкенды и `PrometheusPayloadLogger` синхронны. OTLP HTTP и payload-
экспортёры владеют собственными очередями и worker-потоками и могут работать
синхронно или асинхронно. Dedicated executor создаёт worker для выбранного
бэкенда, а Emscripten без pthreads работает кооперативно без OS-потока.

- **Потоковое логирование**: 

Используйте операторы потоков для сложных сообщений.

```
LOGIT_STREAM_INFO() << "Stream-based info logging with short macro. Integer value: " << 123;
```

- **Расширяемость**: 

Создавайте собственные логгеры и форматтеры для специфических требований.
Полная реализация, соответствующая текущим интерфейсам, приведена в разделе
[«Пользовательский логгер и форматтер»](#пример-пользовательского-логгера-и-форматтера)
ниже.

## Справочник макросов

| Шаблон макроса | Описание |
| --------------- | -------- |
| `LOGIT_<LEVEL>(...)` | Логирование с указанным уровнем (`TRACE`, `DEBUG`, `INFO`, `WARN`, `ERROR`, `FATAL`). |
| `LOGIT_PRINT_<LEVEL>(...)` | Логирование заранее сформированной строки или сообщения, собранного через потоки. |
| `LOGIT_PRINTF_<LEVEL>(fmt, ...)` | Форматирование в стиле `printf` с плейсхолдерами для каждого аргумента. |
| `LOGIT_FORMAT_<LEVEL>(fmt, ...)` | Применение одного и того же формата ко всем аргументам. |
| `LOGIT_FMT_<LEVEL>(fmt, ...)` | Форматирование через `fmt`, если включён `LOGIT_WITH_FMT`. |
| `LOGIT_STREAM_<LEVEL>()` | Потоковое логирование через `<<`; короткие версии `LOG_S_<LEVEL>()` доступны при определении `LOGIT_SHORT_NAME`. |
| `LOGIT_<LEVEL>_IF(condition, ...)` | Логирование только если условие истинно. |
| `LOGIT_PRINT_<LEVEL>_IF(...)`, `LOGIT_PRINTF_<LEVEL>_IF(...)`, `LOGIT_FORMAT_<LEVEL>_IF(...)`, `LOGIT_FMT_<LEVEL>_IF(...)` | Условные варианты для семейств print/printf/format/fmt. |
| `LOGIT_<LEVEL>_ONCE(...)` | Логирование только при первом вызове. |
| `LOGIT_<LEVEL>_EVERY_N(n, ...)` | Логирование каждого `n`-го вызова. |
| `LOGIT_<LEVEL>_THROTTLE(period_ms, ...)` | Логирование не чаще одного раза за `period_ms` миллисекунд. |
| `LOGIT_<LEVEL>_TAG(({{"k", "v"}}), msg)` | Добавление к сообщению пар ключ-значение. |
| `LOGIT_RAW(msg)`, `LOGIT_RAW_TO(index, msg)`, `LOGIT_RAW_IF(condition, msg)` | Вывод готового текста без фильтрации по уровню и без применения formatter-паттерна. |
| `LOGIT_SECTION(name)`, `LOGIT_SECTION_TO(index, name)`, `LOGIT_SECTION_IF(condition, name)` | Вывод raw-секций вида `[Proxy]`. |
| `LOGIT_<LEVEL>_TO(index, ...)` | Логирование только в логгер с указанным индексом, включая single-mode бэкенды. |
| `LOGIT_PRINT_<LEVEL>_TO(...)`, `LOGIT_PRINTF_<LEVEL>_TO(...)`, `LOGIT_FORMAT_<LEVEL>_TO(...)`, `LOGIT_FMT_<LEVEL>_TO(...)`, `LOGIT_STREAM_<LEVEL>_TO(...)` | Таргетированные варианты для print/printf/format/fmt/stream. |
| `LOGIT_SCOPE_<LEVEL>(phase)` / `LOGIT_SCOPE_<LEVEL>_T(threshold_ms, phase)` | RAII-макросы для логирования длительности scope, опционально только при превышении порога. |
| `LOGIT_SCOPE_PRINTF_<LEVEL>(...)` / `LOGIT_SCOPE_PRINTF_<LEVEL>_T(...)` | Scope-таймеры с форматированием в стиле `printf`. |
| `LOGIT_SCOPE_FMT_<LEVEL>(...)` / `LOGIT_SCOPE_FMT_<LEVEL>_T(...)` | Scope-таймеры с форматированием через `fmt`. |
| `LOGIT_CLEAR_LOGGER(index)` / `LOGIT_CLEAR_ALL_LOGGERS()` | Очищают поддерживаемые записи/буферы и возвращают `LogClearResult`; варианты `_EX` принимают `LogClearOptions`. |
| `LOGIT_PERROR_<LEVEL>(msg)`, `LOGIT_WINERR_<LEVEL>(msg)`, `LOGIT_SYSERR_<LEVEL>(msg)` | Добавляют к сообщению расшифрованную платформенную ошибку. |
| `LOGIT_ADD_LOGGER(...)` и backend-макросы семейства `LOGIT_ADD_*` | Регистрируют консольные, memory, файловые, unique-file, crash, syslog, event-log и пользовательские бэкенды. |
| `LOGIT_GET_*`, `LOGIT_SET_*`, `LOGIT_IS_*`, `LOGIT_WAIT()`, `LOGIT_SHUTDOWN()` | Управление состоянием логгеров и исполнителя задач. |
| `LOGIT_QUEUE_*`, `LOGIT_GET_DROPPED_TASKS()`, `LOGIT_RESET_DROPPED_TASKS()` | Константы политики очереди и счётчики отброшенных задач. |

Согласованные алиасы для коротких имён и совместимости тоже существуют, но
в таблице выше перечислены канонические публичные семейства.

### Макросы конфигурации

| Макрос | Описание |
| ------ | -------- |
| `LOGIT_BASE_PATH` | Базовый путь, который обрезается из `__FILE__` в сообщениях. |
| `LOGIT_DEFAULT_COLOR` | Цвет сообщений по умолчанию. |
| `LOGIT_COLOR_TRACE`, `LOGIT_COLOR_DEBUG`, `LOGIT_COLOR_INFO`, `LOGIT_COLOR_WARN`, `LOGIT_COLOR_ERROR`, `LOGIT_COLOR_FATAL`, `LOGIT_COLOR_DEFAULT` | Переопределяют цвета по уровням и цвет по умолчанию для консоли. |
| `LOGIT_WALLCLOCK_MS()` / `LOGIT_MONOTONIC_MS()` | Позволяют заменить источники wall-clock и monotonic времени, используемые библиотекой. |
| `LOGIT_CURRENT_TIMESTAMP_MS()` | Переопределяет основной хук получения timestamp для лог-записей. |
| `LOGIT_CONSOLE_PATTERN` | Паттерн форматирования вывода в консоль по умолчанию. |
| `LOGIT_FILE_LOGGER_PATH` | Каталог для файловых логов. |
| `LOGIT_FILE_LOGGER_AUTO_DELETE_DAYS` | Срок хранения файловых логов перед автоочисткой. |
| `LOGIT_FILE_LOGGER_PATTERN` | Паттерн форматирования файлового логгера по умолчанию. |
| `LOGIT_FILE_LOGGER_MAX_FILE_SIZE_BYTES` | Порог ротации по размеру для файлового логгера. |
| `LOGIT_FILE_LOGGER_MAX_ROTATED_FILES` | Максимальное количество сохранённых ротированных файлов. |
| `LOGIT_UNIQUE_FILE_LOGGER_PATH` | Каталог для логов по одному сообщению в файл. |
| `LOGIT_UNIQUE_FILE_LOGGER_PATTERN` | Паттерн unique-file логгера по умолчанию. |
| `LOGIT_UNIQUE_FILE_LOGGER_HASH_LENGTH` | Длина хеша в именах unique-file логов. |
| `LOGIT_OS_ERROR_JOIN`, `LOGIT_POSIX_ERROR_PATTERN`, `LOGIT_WINDOWS_ERROR_PATTERN`, `LOGIT_SYSTEM_ERROR_PATTERN` | Управляют тем, как к сообщению добавляется расшифровка системной ошибки. |
| `LOGIT_TAGS_JOIN`, `LOGIT_TAG_PAIR_SEP`, `LOGIT_TAG_KV_SEP`, `LOGIT_TAG_QUOTE_VALUES` | Управляют отображением key-value тегов после сообщения. |
| `LOGIT_TASK_EXECUTOR_BLOCK_WAIT_USEC` | Частота ожидания для блокирующих продюсеров при переполнении очереди. |
| `LOGIT_TASK_EXECUTOR_DRAIN_BUDGET` | Сколько задач worker может вычитать за одну итерацию в ring-режиме. |
| `LOGIT_TASK_EXECUTOR_DEFAULT_RING_CAPACITY` | Ёмкость MPSC-ring по умолчанию для очереди без лимита. |
| `LOGIT_SHORT_NAME` | Включает компактные алиасы вроде `LOG_I`, `LOG_WPF`, `LOG_S_INFO`. |

### Функциональные макросы

| Макрос | Описание |
| ------ | -------- |
| `LOGIT_SET_MAX_QUEUE(size)` | Устанавливает размер очереди задач (0 — без ограничений). |
| `LOGIT_SET_QUEUE_POLICY(mode)` | Поведение при переполнении: `LOGIT_QUEUE_DROP_NEWEST`, `LOGIT_QUEUE_DROP_OLDEST` или `LOGIT_QUEUE_BLOCK`. |
| `LOGIT_SET_LOG_LEVEL_TO(index, level)` | Задает минимальный уровень для конкретного логгера. |
| `LOGIT_SET_LOG_LEVEL(level)` | Задает минимальный уровень для всех логгеров. |
| `LOGIT_GET_LOG_LEVEL(index)` | Читает текущий минимальный уровень логирования конкретного логгера. |
| `LOGIT_SET_LOGGER_ENABLED(index, enabled)` | Включает или отключает логгер. |
| `LOGIT_IS_LOGGER_ENABLED(index)` | Проверяет, включен ли логгер. |
| `LOGIT_SET_SINGLE_MODE(index, single_mode)` | Включает режим «один файл — одно сообщение». |
| `LOGIT_IS_SINGLE_MODE(index)` | Проверяет, активен ли режим «один файл — одно сообщение». |
| `LOGIT_SET_TIME_OFFSET(index, offset_ms)` | Сдвигает временную метку логгера. |
| `LOGIT_GET_STRING_PARAM(index, param)` | Получает строковый параметр логгера. |
| `LOGIT_GET_INT_PARAM(index, param)` | Получает целочисленный параметр логгера. |
| `LOGIT_GET_FLOAT_PARAM(index, param)` | Получает параметр с плавающей точкой. |
| `LOGIT_GET_LAST_FILE_NAME(index)` | Имя последнего файла, в который писал логгер. |
| `LOGIT_GET_LAST_FILE_PATH(index)` | Путь к последнему файлу логгера. |
| `LOGIT_GET_LAST_LOG_TIMESTAMP(index)` | Метка времени последнего лога. |
| `LOGIT_GET_TIME_SINCE_LAST_LOG(index)` | Время с последнего лога (в секундах). |
| `LOGIT_GET_BUFFERED_STRINGS(index)` | Возвращает буферизованные готовые строки из логгера, который поддерживает snapshots. |
| `LOGIT_GET_BUFFERED_ENTRIES(index)` | Возвращает буферизованные структурированные записи из логгера, который поддерживает snapshots. |
| `LOGIT_WAIT()` | Ожидает завершения всех асинхронных логгеров. |
| `LOGIT_SHUTDOWN()` | Завершает работу системы логирования. |

У `UniqueFileLogger` запросы имени и пути ждут, пока записи вызывающего потока
будут обработаны или отброшены. Они возвращают последний успешно записанный
файл либо пустую строку, если таких файлов ещё нет. Отказ в приёме, вытеснение
и ошибка записи сохраняют прежний путь. Очистка журнала сбрасывает историю.
Общая кольцевая очередь MPSC при обеих политиках отбрасывает новую задачу.
Общая очередь deque и выделенные исполнители при `DropOldest` вытесняют
старейшую задачу из очереди.

---

## Использование

Ниже приведен простой пример использования LogIt++ в вашем приложении. Размер очереди и поведение при переполнении настраиваются с помощью `LOGIT_SET_MAX_QUEUE` и `LOGIT_SET_QUEUE_POLICY` (используйте `LOGIT_QUEUE_DROP` или `LOGIT_QUEUE_BLOCK`):

```cpp
#define LOGIT_SHORT_NAME
#include <logit.hpp>

int main() {
    LOGIT_ADD_CONSOLE_DEFAULT();
    LOGIT_SET_MAX_QUEUE(64);
    LOGIT_SET_QUEUE_POLICY(LOGIT_QUEUE_DROP);

    float a = 123.456f;
    int b = 789;
    int c = 899;
    const char* someStr = "Hello, World!";

    // Базовое логирование с использованием макросов
    LOG_INFO("Starting the application");
    LOG_DEBUG("Variable values", a, b);
    LOG_WARN("This is a warning message");

    // Логирование с форматированием
    LOG_PRINTF_INFO("Formatted log: value of a = %.2f", a);
    LOG_FORMAT_WARN("%.4d", b, c);

    // Логирование ошибок и фатальных ошибок
    LOG_ERROR("An error occurred", b);
    LOG_FATAL("Fatal error. Terminating application.");

    // Условное логирование
    LOG_ERROR_IF(b < 0, "Value of b is negative");
    LOG_WARN_IF(a > 100, "Value of a exceeds 100");

    // Потоковое логирование с использованием коротких и длинных макросов
    LOG_S_INFO() << "Logging a float: " << a << ", and an int: " << b;
    LOG_S_ERROR() << "Error occurred in the system";
    LOGIT_STREAM_WARN() << "Warning: potential issue detected with value: " << someStr;

    // Использование LOGIT_TRACE для трассировки выполнения функций
    LOGIT_TRACE0();  // Trace without arguments
    LOG_PRINT_TRACE("Entering main function with variable a =", a);

    // Ожидание завершения всех асинхронных операций логирования
    LOGIT_WAIT();

    return 0;
}
```

Для получения дополнительных примеров использования обратитесь к папке `examples` в репозитории, где можно найти подробные демонстрации различных сценариев логирования и конфигураций.

### Уровень логирования на этапе компиляции

Можно исключить сообщения низких уровней из итогового бинарного файла,
задав минимальный уровень, включаемый в компиляцию. Задайте макрос
`LOGIT_COMPILED_LEVEL` при компиляции:

```bash
g++ -DLOGIT_COMPILED_LEVEL=LOGIT_LEVEL_WARN ...
```

В этом примере макросы `TRACE`, `DEBUG` и `INFO` будут отключены на этапе компиляции.

Runtime-смена уровня через `LOGIT_SET_LOG_LEVEL(...)` и
`LOGIT_SET_LOG_LEVEL_TO(...)` продолжает работать для уровней, которые попали в
бинарник, но не может вернуть логи, вырезанные `LOGIT_COMPILED_LEVEL`.

---

## Настройка форматов логов

`LogIt++` поддерживает настраиваемое форматирование сообщений с использованием паттернов, которые определяют вид каждого сообщения. Вы можете задавать паттерны через макросы или передавать их при добавлении бэкендов логгера.

### Пример формата

Пример задания пользовательского формата для консольного логгера:

```
LOGIT_ADD_LOGGER(
    logit::ConsoleLogger, (), 
    logit::SimpleLogFormatter, 
    ("%Y-%m-%d %H:%M:%S.%e [%l] %^%N(%g:%#)%v%$")
);
```

Или задайте паттерн с использованием макросов:

```
#define LOGIT_CONSOLE_PATTERN "%H:%M:%S.%e | %^%N([%!g:%#])%v%$"
LOGIT_ADD_CONSOLE_DEFAULT();
```

Логгер автоматически подставит в шаблон указанные данные, например:

```
23:59:59.128 | path/to/file.cpp:123 A sample log message
```

### Флаги форматирования сообщений

`LogIt++` поддерживает настраиваемое форматирование сообщений лога с использованием флагов форматирования. Вы можете задать, как должно выглядеть каждое сообщение лога, используя заполнители для различных данных, таких как временная метка, уровень лога, имя файла, имя функции и сообщение.

Ниже приведен список поддерживаемых флагов форматирования:

- *Флаги форматирования даты и времени*:

	- `%Y`: Год (например, 2024)
	- `%m`: Месяц (01-12)
	- `%d`: День месяца (01-31)
	- `%H`: Час (00-23)
	- `%M`: Минута (00-59)
	- `%S`: Секунда (00-59)
	- `%e`: Миллисекунда (000-999)
	- `%C`: Двузначный год (например, 24 для 2024 года)
	- `%c`: Полная дата и время (например, Пн Окт 4 12:45:30 2024)
	- `%D`: Короткая дата (например, 04/10/24)
	- `%T`, `%X`: Время в формате ISO 8601 (например, 12:45:30)
	- `%F`: Дата в формате ISO 8601 (например, 2024-10-04)
	- `%s`, `%E`: Unix-временная метка в секундах
	- `%ms`: Unix-временная метка в миллисекундах
	- `%b`: Сокращенное название месяца (например, Янв)
	- `%B`: Полное название месяца (например, Январь)
	- `%a`: Сокращенное название дня недели (например, Пн)
	- `%A`: Полное название дня недели (например, Понедельник)

- *Флаги уровня логирования*:

	- `%l`: Полный уровень лога (например, INFO, ERROR)
	- `%L`: Сокращенный уровень лога (например, I для INFO, E для ERROR)
	
- *Флаги для файла и функции*:

	- `%f`, `%fn`, `%bs`: Имя исходного файла
	- `%g`, `%ffn`: Полный путь к файлу
	- `%#`: Номер строки
	- `%!`: Имя функции
	
- *Флаги потоков*:

	- `%t`: Идентификатор потока
	
- *Флаги цвета*:

	- `%^`: Начало цветового форматирования
	- `%$`: Конец цветового форматирования
	- `%SC`: Начало удаления цветовых кодов (Strip Color)
	- `%EC`: Конец удаления цветовых кодов (End Color)

- *Флаги сообщения*:

	- `%v`: Содержимое сообщения лога
	- `%N(...)`: Используется как замена, если нет аргументов (*например, при вызове* `LOG_TRACE0()`). В скобках указывается шаблон для вывода. Пример: `%N(%g:%#)` добавит имя файла и номер строки, если нет сообщения.

### Поддержка выравнивания и обрезки текста

`LogIt++` позволяет форматировать текст сообщения с помощью ширины (`width`), выравнивания и обрезки:

- Выравнивание:
	- Левое: Используется знак `-` перед числом ширины, например: `%-10v`.
	- Центрирование: Используется знак `=` перед числом ширины, например: `%=10v`.
	- Правое (по умолчанию): `%10v`.

- Обрезка:
	- Символ `!` после числа ширины указывает, что текст нужно обрезать, если он превышает заданную длину. Пример: `%10!v`.

**Примеры**:

- `%10v` – правое выравнивание сообщения на 10 символов.
- `%-10v` – левое выравнивание сообщения на 10 символов.
- `%10!v` – обрезка текста до 10 символов с правым выравниванием.
- `%-10!v` – левое выравнивание сообщения с обрезкой до 10 символов.

### Продвинутая обработка путей

Для флагов, связанных с файлами (%f, %g, %@), при обрезке строки обеспечивается сохранение имени файла и начала пути, а средняя часть заменяется на ..., если ширина меньше длины пути.

**Пример:**

- Вход: `/very/long/path/to/file.cpp`
- Обрезано до ширины 15: `/very...file.cpp`

---

## Укороченные макросы для логирования

`LogIt++` предоставляет укороченные версии макросов для логирования, когда определён флаг `LOGIT_SHORT_NAME`. Эти макросы позволяют лаконично логировать сообщения на разных уровнях, включая стандартное и потоковое логирование.

### Доступные макросы для уровня TRACE:

- Основное логирование:

	- `LOG_T(...)`: Регистрирует сообщение уровня TRACE.
	- `LOG_T0()`: Регистрирует сообщение уровня TRACE без аргументов.
	- `LOG_0T()`: Псевдоним для `LOG_T0()`.
	- `LOG_0_T()`: Псевдоним для `LOG_T0()`.
	- `LOG_T_NOARGS()`: Псевдоним для `LOG_T0()`.
	- `LOG_NOARGS_T()`: Псевдоним для `LOG_T0()`.
	
- Логирование с форматированием:

	- `LOG_TF(fmt, ...)`: Регистрирует отформатированное сообщение уровня TRACE с использованием строк формата.
	- `LOG_FT(fmt, ...)``: Псевдоним для `LOG_TF(fmt, ...)`.
	- `LOG_T_PRINT(...)`: Регистрирует сообщение уровня TRACE, печатая каждый аргумент.
	- `LOG_PRINT_T(...)`: Псевдоним для `LOG_T_PRINT(...)`.
	- `LOG_T_PRINTF(fmt, ...)`: Регистрирует отформатированное сообщение уровня TRACE с использованием форматирования в стиле printf.
	- `LOG_PRINTF_T(fmt, ...)`: Псевдоним для `LOG_T_PRINTF(fmt, ...)`.
	- `LOG_TP(...)`: Псевдоним для `LOG_T_PRINT(...)`.
	- `LOG_PT(...)`: Псевдоним для `LOG_T_PRINT(...)`.
	- `LOG_TPF(fmt, ...)`: Псевдоним для `LOG_T_PRINTF(fmt, ...)`.
	- `LOG_PFT(fmt, ...)`: Псевдоним для `LOG_T_PRINTF(fmt, ...)`.
	
- Альтернативные макросы уровня `TRACE`:

	- `LOG_TRACE(...)`: Регистрирует сообщение уровня TRACE (то же, что и `LOG_T(...)`).
	- `LOG_TRACE0()`: Регистрирует сообщение уровня TRACE без аргументов (то же, что и `LOG_T0()`).
	- `LOG_0TRACE()`: Псевдоним для `LOG_TRACE0()`.
	- `LOG_0_TRACE()`: Псевдоним для `LOG_TRACE0()`.
	- `LOG_TRACE_NOARGS()`: Регистрирует сообщение уровня TRACE без аргументов (то же, что и `LOG_T_NOARGS()`).
	- `LOG_NOARGS_TRACE()`: Псевдоним для `LOG_TRACE_NOARGS()`.
	- `LOG_TRACEF(fmt, ...)`: Регистрирует отформатированное сообщение уровня TRACE (то же, что и `LOG_TF(fmt, ...)`).
	- `LOG_FTRACE(fmt, ...)`: Псевдоним для `LOG_TRACEF(fmt, ...)`.
	- `LOG_TRACE_PRINT(...)`: Регистрирует сообщение уровня TRACE, печатая каждый аргумент (то же, что и `LOG_T_PRINT(...)`).
	- `LOG_PRINT_TRACE(...)`: Псевдоним для `LOG_TRACE_PRINT(...)`.
	- `LOG_TRACE_PRINTF(fmt, ...)`: Регистрирует отформатированное сообщение уровня TRACE с использованием форматирования в стиле printf (так же, как `LOG_T_PRINTF(fmt, ...)`).
	- `LOG_PRINTF_TRACE(fmt, ...)`: Псевдоним для `LOG_TRACE_PRINTF(fmt, ...)`.


Эти макросы обеспечивают гибкость и удобство при регистрации сообщений на уровне TRACE. Они позволяют выбирать между различными стилями регистрации, такими как стандартная регистрация, форматированная регистрация и печать каждого аргумента отдельно.

**Примечание**: Аналогичные макросы доступны для других уровней журнала — **INFO** (`LOG_I`, `LOG_INFO`), **DEBUG** (`LOG_D`, `LOG_DEBUG`), **WARN** (`LOG_W`, `LOG_WARN`), **ERROR** (`LOG_E`, `LOG_ERROR`) и **FATAL** (`LOG_F`, `LOG_FATAL`). Соглашения об именовании одинаковы для всех уровней, вам нужно только заменить букву уровня или слово в имени макроса.

- Пример:

```cpp
LOG_T("Trace message using short macro");
LOG_TF("%.4d", 999);
LOG_T_PRINT("Printing trace message with multiple variables: ", var1, var2);
LOG_TRACE("Trace message (alias for LOG_T)");
LOG_TRACE_PRINTF("Formatted trace: value = %d", value);
```

---

## Конфигурационные макросы

LogIt++ предоставляет несколько макросов, которые позволяют настраивать библиотеку под ваши нужды. Ниже приведены доступные конфигурационные макросы:

- **LOGIT_BASE_PATH**: Определяет базовый путь, используемый для файлов логов. Если `LOGIT_BASE_PATH` не определен или пуст (`{}`), будет использоваться полный путь из переменной `__FILE__`. Вы можете переопределить это, указав собственный базовый путь для логов.

```cpp
#define LOGIT_BASE_PATH "/path/to/your/project"
```

- **LOGIT_DEFAULT_COLOR**: Определяет цвет консоли по умолчанию. Если `LOGIT_DEFAULT_COLOR` не определен, по умолчанию используется `TextColor::LightGray`. Вы можете установить собственный цвет текста для консоли, переопределив этот макрос.

```cpp
#define LOGIT_DEFAULT_COLOR TextColor::Green
```

- **LOGIT_CURRENT_TIMESTAMP_MS**: Макрос для получения текущей временной метки в миллисекундах. По умолчанию используется `std::chrono` для получения метки времени. Вы можете переопределить этот макрос, чтобы использовать собственную функцию получения времени.

```cpp
#define LOGIT_CURRENT_TIMESTAMP_MS() my_custom_timestamp_function()
```

- **LOGIT_CONSOLE_PATTERN**: Определяет шаблон лога для вывода в консоль. Этот шаблон контролирует формат сообщений, отправляемых в консоль, включая временную метку, сообщение и цвет. Если `LOGIT_CONSOLE_PATTERN` не определен, он по умолчанию установлен на `%H:%M:%S.%e | %^%v%$`.

```cpp
#define LOGIT_CONSOLE_PATTERN "%H:%M:%S.%e | %^%v%$"
```

- **LOGIT_FILE_LOGGER_PATH**: Определяет путь к каталогу для логов. Если `LOGIT_FILE_LOGGER_PATH` не определен, по умолчанию используется *"data/logs"*. Вы можете задать этот путь для управления тем, где будут храниться логи.

```cpp
#define LOGIT_FILE_LOGGER_PATH "/custom/log/directory"
```

- **LOGIT_FILE_LOGGER_AUTO_DELETE_DAYS**: Определяет количество дней, по истечении которых старые файлы логов будут удалены. Если `LOGIT_FILE_LOGGER_AUTO_DELETE_DAYS` не определен, по умолчанию используется `30` дней. Вы можете задать это значение для управления политикой хранения логов.

```cpp
#define LOGIT_FILE_LOGGER_AUTO_DELETE_DAYS 60  // Хранить логи 60 дней
```

- **LOGIT_FILE_LOGGER_PATTERN**: Определяет шаблон лога для файловых логгеров. Этот шаблон контролирует формат сообщений, записываемых в файлы логов, включая временную метку, имя файла, номер строки, имя функции и информацию о потоке. Если `LOGIT_FILE_LOGGER_PATTERN` не определен, используется по умолчанию `[%Y-%m-%d %H:%M:%S.%e] [%ffn:%#] [%!] [thread:%t] [%l] %SC%v`.

```cpp
#define LOGIT_FILE_LOGGER_PATTERN "[%Y-%m-%d %H:%M:%S.%e] [%l] %SC%v"
```

- **LOGIT_UNIQUE_FILE_LOGGER_PATH**: Определяет путь по умолчанию для уникальных файлов логов. Если `LOGIT_UNIQUE_FILE_LOGGER_PATH` не определен, используется *"data/logs/unique_logs"*. Вы можете указать собственный путь для уникальных файлов логов.

```cpp
#define LOGIT_UNIQUE_FILE_LOGGER_PATH "/custom/unique/log/directory"
```

- **LOGIT_UNIQUE_FILE_LOGGER_PATTERN**: Определяет шаблон лога для уникальных файлов логов. Если `LOGIT_UNIQUE_FILE_LOGGER_PATTERN` не определен, по умолчанию используется `"%v"`. Вы можете настроить этот шаблон для управления форматом сообщений в уникальных файлах.

```cpp
#define LOGIT_UNIQUE_FILE_LOGGER_PATTERN "%v"
```

- **LOGIT_UNIQUE_FILE_LOGGER_HASH_LENGTH**: Определяет длину хеша, используемого в уникальных именах файлов логов. Если `LOGIT_UNIQUE_FILE_LOGGER_HASH_LENGTH` не определен, по умолчанию используется `8` символов. Это обеспечивает уникальные имена файлов для каждого лога.

```cpp
#define LOGIT_UNIQUE_FILE_LOGGER_HASH_LENGTH 12	 // Set hash length to 12 characters
```

- **LOGIT_SHORT_NAME**: Включает короткие имена для макросов логирования, таких как `LOG_T`, `LOG_D`, `LOG_E` и другие, для более лаконичных записей логов.


---

## Пример пользовательского логгера и форматтера

Для обычного прикладного логирования продолжайте использовать публичные
макросы `LOGIT_*` / `LOG_*`. Низкоуровневый API в этом разделе нужен для
точек расширения: собственных `ILogger` / `ILogFormatter`, регистрации
бэкендов, тестов и другого инфраструктурного кода, который намеренно работает
ниже макро-слоя.

Вы можете расширить возможности LogIt++ с помощью реализации собственных логгеров и форматтеров. Вот как это сделать:

### Пример пользовательского логгера

```cpp
#include <fstream>
#include <mutex>
#include <logit.hpp>

class FileLogger : public logit::ILogger {
public:
	FileLogger(const std::string& file_name) : m_file_name(file_name) {
		m_log_file.open(file_name, std::ios::out | std::ios::app);
	}

	~FileLogger() {
		if (m_log_file.is_open()) {
			m_log_file.close();
		}
	}

	void log(const logit::LogRecord& record, const std::string& message) override {
		std::lock_guard<std::mutex> lock(m_mutex);
		if (m_log_file.is_open()) {
			m_log_file << message << std::endl;
		}
	}

	void wait() override {}

	std::string get_string_param(const logit::LoggerParam& param) const override {
		(void)param;
		return std::string();
	}

	int64_t get_int_param(const logit::LoggerParam& param) const override {
		(void)param;
		return 0;
	}

	double get_float_param(const logit::LoggerParam& param) const override {
		(void)param;
		return 0.0;
	}

	void set_log_level(logit::LogLevel level) override { m_log_level = level; }
	logit::LogLevel get_log_level() const override { return m_log_level; }

private:
	std::string m_file_name;
	std::ofstream m_log_file;
	std::mutex m_mutex;
	logit::LogLevel m_log_level = logit::LogLevel::LOG_LVL_TRACE;
};
```

### Пример пользовательского форматтера

```cpp
#include <logit.hpp>
#include <json/json.h>

class JsonLogFormatter : public logit::ILogFormatter {
public:
	void set_timestamp_offset(int64_t offset_ms) override {
		(void)offset_ms;
	}

	std::string format(const logit::LogRecord& record) const override {
		Json::Value log_entry;
		log_entry["level"] = static_cast<int>(record.log_level);
		log_entry["timestamp_ms"] = record.timestamp_ms;
		log_entry["file"] = record.file;
		log_entry["line"] = record.line;
		log_entry["function"] = record.function;
		log_entry["format"] = record.format;

		Json::StreamWriterBuilder writer;
		return Json::writeString(writer, log_entry);
	}
};
```

---

## Установка

Для проверки [кандидата 1.1.0](CHANGELOG.md) собирайте библиотеку из
проверяемого коммита. [Порт vcpkg](vcpkg-overlay/ports/log-it-cpp) указывает
на последний опубликованный тег. В CI временная копия порта использует
конкретный коммит и контрольную сумму его архива. Публикуемый порт обновляют
после проверки тега выпуска и соответствующего архива.

Сам LogIt++ является header-only библиотекой, но CMake-target может добавить
транзитивные compile/link-зависимости для включённых опциональных функций.
Чтобы интегрировать библиотеку в проект, выполните следующие шаги:

1. Клонируйте репозиторий с его подмодулями:

```bash
git clone --recurse-submodules https://github.com/LimiNode/log-it-cpp.git
```
2. Включите заголовочные файлы LogIt++ в ваш проект:

```cpp
#include <logit.hpp>
```

3. Настройте зависимости.

При CMake-сборке LogIt++ сначала ищет обязательный пакет **TimeShield**, а затем использует вложенный подмодуль `external/time-shield-cpp`, если он есть в этом репозитории. Если вы размещаете зависимости внутри своего проекта, используйте свои install- или vendor-пути; каталог не обязан называться `external`.

Опциональные зависимости нужны только для включённых возможностей: **fmt** для
`LOGIT_WITH_FMT`, **zlib** для `LOGIT_WITH_GZIP`, **zstd** для
`LOGIT_WITH_ZSTD`, **kurlyk** для `LOGIT_WITH_OTLP` и
**mdbx-containers** для `LOGIT_WITH_MDBX`. Их можно установить как пакеты,
подключить из собственной структуры зависимостей или включить
`LOGIT_USE_SUBMODULES=ON` для development-сборки. Для install/export нужны
внешние установленные/imported targets.

### CMake subdirectory или vendored checkout

```cmake
add_subdirectory(external/log-it-cpp)
target_link_libraries(my_app PRIVATE log-it-cpp::log-it-cpp)
```

### Установленный CMake-пакет

```cmake
find_package(log-it-cpp CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE log-it-cpp::log-it-cpp)
```

Сборка и установка:

```bash
cmake -S . -B build -DLOGIT_CPP_BUILD_TESTS=OFF
cmake --build build
cmake --install build --prefix ./install
```

Для consumer-проекта добавьте `-DCMAKE_PREFIX_PATH=/path/to/install`.
`LOGIT_WITH_PROMETHEUS_SERVER=ON` и bundled optional dependencies пока
поддерживаются только в source/build-tree; install намеренно завершается
ошибкой вместо создания неработающего package.

### Потребитель через pkg-config

При установке также создаётся модуль pkg-config `log-it-cpp`. Добавьте
каталоги pkg-config установленной библиотеки в `PKG_CONFIG_PATH` и используйте
флаги модуля при сборке consumer-проекта:

```bash
export PKG_CONFIG_PATH=/path/to/install/share/pkgconfig:/path/to/install/lib/pkgconfig
c++ -std=c++11 $(pkg-config --cflags log-it-cpp) \
    app.cpp $(pkg-config --libs log-it-cpp) -o app
```

Модуль объявляет обязательную зависимость `time-shield`.

4. (Необязательно) Включите макросы fmt:

LogIt++ включает библиотеку *fmt* для форматирования с `{}`. Чтобы использовать макросы `LOGIT_FMT_*` и `LOGIT_SCOPE_FMT_*`, соберите библиотеку с опцией CMake `-DLOGIT_WITH_FMT=ON`.

## Опции CMake

Все параметры сборки перечислены ниже:

- `LOGIT_CPP_BUILD_TESTS` (по умолчанию: ON, если проект собирается на верхнем уровне) — сборка тестов.
- `LOGIT_CPP_BUILD_EXAMPLES` (по умолчанию: OFF) — сборка примеров.
- `LOGIT_BENCH_ENABLE` (по умолчанию: OFF) — сборка бенчмарков; `LOGIT_BENCH_WITH_SPDLOG` (по умолчанию: OFF) добавляет сравнение со spdlog.
- `LOGIT_WITH_GZIP` / `LOGIT_WITH_ZSTD` (по умолчанию: OFF) — поддержка gzip или zstd для ротируемых файлов.
- `LOGIT_WITH_FMT` (по умолчанию: OFF) — подключить макросы в стиле `{}`; `LOGIT_USE_SUBMODULES` (по умолчанию: OFF) разрешает использовать вложенные опциональные зависимости, такие как fmt, zlib и zstd, при отсутствии системных пакетов.
- `LOGIT_WITH_CONTEXT` (по умолчанию: OFF) — включить MDC/NDC и context-токены форматтера.
- `LOGIT_WITH_OTLP` (по умолчанию: OFF, C++17) — OTLP/HTTP через kurlyk; не поддерживается в Emscripten.
- `LOGIT_WITH_PROMETHEUS` (по умолчанию: OFF) — Prometheus text payload; не поддерживается в Emscripten.
- `LOGIT_WITH_PROMETHEUS_SERVER` (по умолчанию: OFF, C++17) — встроенный Prometheus HTTP server; не поддерживается в Emscripten, install сейчас запрещён.
- `LOGIT_WITH_MDBX` (по умолчанию: OFF, C++17) — структурированное MDBX-хранилище через mdbx-containers; не поддерживается в Emscripten и MSVC.
- `LOGIT_WITH_SYSLOG` (по умолчанию: ON на Unix-подобных системах) — сборка бэкенда syslog.
- `LOGIT_WITH_WIN_EVENT_LOG` (по умолчанию: ON в Windows) — сборка бэкенда Windows Event Log.
- `LOGIT_FORCE_ASYNC_OFF` (по умолчанию: OFF) — принудительно отключить асинхронное выполнение даже в многопоточных сборках.
- `LOGIT_USE_MPSC_RING` (по умолчанию: ON) — использовать lock-free очередь вместо варианта на `std::deque`.
- `LOGIT_EMSCRIPTEN` (по умолчанию: ON при сборке Emscripten) — подстройка под однопоточные среды WebAssembly.

## Бенчмарки

Каноническое руководство по бенчмаркам находится в
[`docs/benchmarks.md`](docs/benchmarks.md); там собраны методика,
интерпретация результатов, исторический снимок и заметки о `LatencyRecorder`.

Запустите `./build/bench/logit_bench`, чтобы получить полный набор измерений (sync/async × null/file × количество продюсеров × размер сообщений). Результаты дописываются в `bench/results/latency.csv` по одной строке на каждую библиотеку/комбинацию. При необходимости сократите нагрузку с помощью переменных окружения `LOGIT_BENCH_TOTAL` и `LOGIT_BENCH_WARMUP`.

Для сравнения async/null с одинаковой стоимостью передачи payload со spdlog
соберите и запустите `logit_bench_async_contract`. В этом режиме полное
сообщение проходит через очередь LogIt++ и результат записывается в отдельный
CSV `bench/results/latency-async-contract.csv` (или в путь из
`LOGIT_BENCH_OUTPUT`). Не смешивайте эти строки с обычным async/null режимом,
где LogIt++ передаёт только marker. Сам target запускает только сценарий
`async=1`, `sink=null`.

### Что на самом деле измеряет бенчмарк

Полная методика, ограничения сравнения и правила интерпретации находятся в
[`docs/benchmarks.md`](docs/benchmarks.md).

### Последний снимок

Исторический снимок и полная таблица сравнения находятся в
[`docs/benchmarks.md`](docs/benchmarks.md).

### Как устроен бенч-харнесс

Детали `LatencyRecorder` собраны в [`docs/benchmarks.md`](docs/benchmarks.md).

Для отдельного исследовательского прогона async pipeline используйте target
`logit_bench_pipeline_research` при включённых `LOGIT_BENCH_ENABLE=ON` и
`LOGIT_BENCH_WITH_SPDLOG=ON`. Он сохраняет индивидуальные CSV/JSONL receipts
и aggregate CSV; подробные параметры запуска и определения метрик описаны в
[`docs/benchmarks.md`](docs/benchmarks.md). Режим
`LOGIT_BENCH_RESEARCH_MODE=rate` добавляет одинаковую для обеих библиотек
управляемую target rate. В rate mode дополнительно записываются realized
submission rate и schedule lag; finite producer threads могут отставать от
target из-за blocking admission. Эти результаты являются исследованием
admission, backpressure и benchmark outstanding, а не прямым измерением
внутренней очереди или универсальным рейтингом скорости библиотек. Sink
latency в этом target — отдельная instrumented metric: она использует общий
call-start timestamp, но включает небольшой overhead reservation/telemetry.


## Матрица бэкендов

Поддерживаются консольные, файловые, системные, OTLP, Prometheus и MDBX-
бэкенды. Каноническая [матрица бэкендов](docs/backends.md) содержит стандарты,
feature-specific зависимости и ограничения платформ/packaging.

## Системные бэкенды

LogIt++ может отправлять сообщения в системные журналы.

### Syslog (Unix)

Доступен при `LOGIT_WITH_SYSLOG=ON` на Unix-подобных системах. Соответствие уровней: TRACE/DEBUG → `LOG_DEBUG`, INFO → `LOG_INFO`, WARN → `LOG_WARNING`, ERROR/FATAL → `LOG_ERR`/`LOG_CRIT`.

```cpp
LOGIT_ADD_SYSLOG_DEFAULT();
LOGIT_INFO("Syslog работает");
```

### Windows Event Log

Работает при `LOGIT_WITH_WIN_EVENT_LOG=ON` в Windows. Уровни: TRACE/DEBUG/INFO → `INFORMATION`, WARN → `WARNING`, ERROR/FATAL → `ERROR`.

```cpp
LOGIT_ADD_EVENT_LOG_DEFAULT();
LOGIT_ERROR("Что-то пошло не так");
```

На неподдерживаемых платформах оба логгера компилируются в заглушки.

### Emscripten

При сборке с Emscripten библиотека работает в однопоточном режиме. ConsoleLogger
функционирует как обычно, а файловые логгеры заменены на заглушки, которые
выводят предупреждение при использовании.

---

## Документация

Подробную документацию для LogIt++, включая описание API и примеры использования, можно найти [здесь](https://liminode.github.io/log-it-cpp/).

---

## Лицензия
Эта библиотека распространяется под лицензией MIT. Подробности смотрите в файле [LICENSE](https://github.com/LimiNode/log-it-cpp/blob/main/LICENSE) в репозитории.
