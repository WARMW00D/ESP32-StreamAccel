# ESP32-StreamAccel 0.2.3 — справочник API

[English](API.md) · [README](../README_RU.md) · [Результаты измерений](benchmark_v048.md)

Совместная разработка **WARMW00D и ChatGPT (OpenAI)**. Apache-2.0. Существующие алгоритмы не изменились относительно 0.2.1; в 0.2.3 добавлены самостоятельные функции.

## 1. Подключение и выбор функции

Установите каталог библиотеки в Arduino IDE (Sketch → Include Library → Add .ZIP Library либо вручную в libraries скетчбука). Откройте File → Examples → ESP32-StreamAccel. Все примеры выводят результат в Serial Monitor, 115200 baud. Для ESP-IDF или обычного C++11 добавьте src в include path и компилируйте его .cpp.

```cpp
#include <ESP32StreamAccel.h>
using namespace streamaccel;
// Для адаптера FreeRTOS дополнительно:
// #include <StreamAccelEsp32.h>
```

| Задача | API |
|---|---|
| Передать/сохранить блок без потерь | encode_block, decode_block |
| Смешать две картинки RGB565 в пропорции 50/50 | blend565_half_update |
| Найти изменившиеся области кадра | dirty_map_bytes, scan_dirty_tiles |
| Объединить изменённые тайлы | coalesce_dirty_tiles |
| Смешать большой массив на двух ядрах | blend565_half_parallel, Esp32PairWorker |
| Экспериментальная обработка через SRAM | blend565_half_staged, scan_dirty_tiles_staged |
| Сравнить скалярный и packed алгоритмы | blend565_half_scalar, blend565_half_packed |
| Заполнить буфер RGB565 | fill565 |
| Потоковый CRC32 | crc32_ieee, crc32_prepare |

Все функции находятся в namespace streamaccel. version — строка "0.2.3". Переносимое ядро не выделяет память, не управляет дисплеем и не запускает фоновые задачи. Память выделяет вызывающий код. Буферы должны быть непересекающимися, действительными и достаточного размера. PSRAM допустима для обычных буферов; staging scratch должен находиться во внутренней RAM. Не меняйте входные данные конкурентно во время вызова.

### Новые функции 0.2.3

```cpp
void fill565(uint16_t* dst, uint16_t color, size_t n);
struct Crc32Table { uint32_t words[4][256]; };
void crc32_prepare(Crc32Table& table);
uint32_t crc32_ieee(const void* data, size_t n, uint32_t previous = 0,
                    const Crc32Table* table = nullptr);
```

- `fill565`: записывает n пикселей RGB565 в естественно выровненный массив uint16_t (включая смещение 2 байта); порядок байтов нативный, все пиксели записываются, ChangedSpan не вычисляется. При n=0 ничего не делает, nullptr допустим только при n=0. Локальный -O2 в GCC, на других компиляторах обычные флаги сборки.
- `crc32_ieee`: n байтов с произвольным выравниванием, nullptr только при n=0. CRC-32/ISO-HDLC, reflected polynomial 0xedb88320, начальное/финальное XOR 0xffffffff, проверка `123456789` = `0xcbf43926`. Начать с previous=0; для следующего фрагмента передать предыдущий финальный CRC. Пустой фрагмент возвращает previous. Не является аутентификацией.
- По умолчанию константная таблица 4096 Б (обычно mapped Flash на ESP32). Для SRAM выделить естественно выровненный `Crc32Table` (4096 Б), один раз вызвать `crc32_prepare`, передавать указатель на подготовленную таблицу. Не изменять её во время вычисления. Встроенная таблица остаётся в статической памяти даже при использовании копии. Не размещать 4 КиБ на маленьком стеке задачи.
- Формат пакетов не меняется. Нет скрытой проверки CRC, кеш-синхронизации, DMA или зависимости от LVGL. Буферы и передачей управляет вызывающая сторона. Для проверки на плате — пример `CrcAndFill`.

## 2. Сжатие блоков (StreamAccelCodec.h)

```cpp
size_t encode_block(const uint8_t* current, const uint8_t* prev, size_t n,
                    uint8_t* packet, size_t capacity,
                    uint8_t* scratch, size_t scratch_capacity,
                    Policy policy = Policy::Fast,
                    const Lz4Backend* lz4 = nullptr);
bool decode_block(const uint8_t* packet, size_t length, const uint8_t* prev,
                  uint8_t* out, size_t n,
                  const Lz4Backend* lz4 = nullptr);
```

| Аргумент | Назначение |
|---|---|
| current | Исходные n байт |
| prev | Предыдущий блок из n байт или nullptr для независимого блока |
| n | Исходный/восстановленный размер, 1..max_block_bytes (65535) |
| packet | Выходной пакет при encode; входной пакет при decode |
| capacity | Ёмкость packet в байтах; не менее n + packet_header_bytes (3), даже для SAME |
| scratch, scratch_capacity | nullptr, 0 для встроенных методов; для внешнего LZ4 — отдельные n байт |
| policy | Raw, Fast или Smallest |
| length | Фактический размер пакета, возвращённый encode |
| out | Выход декодирования, не менее n байт |
| lz4 | Необязательные callbacks внешнего LZ4 |

**encode:** возвращает полный размер пакета (заголовок + payload), 0 при ошибке. Размер не превышает n+3. **decode:** true при успешном восстановлении n байт; false при недопустимом пакете/аргументах. При false выход может быть частично изменён. Функции не проверяют реальную выделенную ёмкость входных/выходных указателей и не проверяют целостность CRC.

| ID (packet[0]) | Method | Значение |
|---:|---|---|
| 0 | RAW | Несжатый блок |
| 1 | DELTA | Замена изменённых участков предыдущего блока |
| 2 | LZ4 | Внешний raw-block LZ4 |
| 3 | SAME | Полностью совпадает с prev, пустой payload |
| 4 | RLE8 | Серии одинаковых байт |
| 5 | RLE16 | Серии двухбайтовых элементов (n чётное) |

Отдельного метода XOR нет. Заголовок: ID, младший и старший байты длины payload (LE16). Исходный размер n в пакет не входит. DELTA и SAME требуют одинаковый prev на обеих сторонах.

- Policy::Raw — всегда RAW.
- Policy::Fast — выбор по выборке входа; первый подходящий компактный встроенный метод, иначе RAW; возможна проба внешнего LZ4.
- Policy::Smallest — сравнивает применимые встроенные кандидаты и внешний LZ4, если задан; не гарантирует оптимум среди всех возможных алгоритмов сжатия. При равном размере сохраняется выбранный ранее метод. Если дать n байт scratch, кандидаты могут кодироваться в него вместо двухпроходного подсчёта.

### Пример: сжатие и восстановление

```cpp
uint8_t prev[512] = {}, current[512] = {}, restored[512];
uint8_t packet[512 + packet_header_bytes];
current[42] = 123;
size_t z = encode_block(current, prev, 512, packet, sizeof(packet),
                        nullptr, 0, Policy::Smallest);
bool ok = z && decode_block(packet, z, prev, restored, 512);
```

Результат: z=6, ID=1, payload длиной 3 байта, restored[42]=123, остальные байты нулевые. Для Raw размер 515 байт, для совпадающих current и prev с Fast — 3 байта. Полный пример проверяет memcmp: [CodecPolicies](../examples/CodecPolicies/CodecPolicies.ino), [CodecRoundTrip](../examples/CodecRoundTrip/CodecRoundTrip.ino).

В реальном потоке сначала передайте независимый блок (prev=nullptr); перед обновлением prev проверьте длину, последовательность, целостность и успешность декодирования. При потере пакета отправьте новый независимый блок. StreamAccel не является сетевым или PCL-протоколом; принтер или дисплей не декодирует эти пакеты сам.

### Подключение LZ4

```cpp
struct Lz4Backend {
    size_t (*encode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    bool (*decode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    void* context;
};
```

encode(context, source, source_bytes, destination, max_bytes) возвращает размер payload или 0, не записывает больше max_bytes. decode(context, source, compressed_bytes, destination, expected_bytes) возвращает true только если восстановил ровно expected_bytes. context передаётся обеим функциям. Создайте Lz4Backend из двух своих callbacks и context, передайте &backend в encode/decode и выделите отдельный scratch из n байт при encode. Raw и ранний SAME не требуют scratch. Оба callback необходимы для выбора LZ4. Декодер пакета LZ4 требует decode. В комплекте нет реализации LZ4.

## 3. RGB565 (StreamAccelGraphics.h)

```cpp
struct ChangedSpan { size_t first, end, count; };
ChangedSpan blend565_half_update(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
ChangedSpan blend565_half_scalar(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
ChangedSpan blend565_half_packed(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
```

dst, a, b — раздельные массивы по n элементов uint16_t (n — число пикселей, не байт). dst должен содержать прежние инициализированные пиксели. Для каждого канала R5/G6/B5 вычисляется floor((a+b)/2). Записываются только изменившиеся пиксели. Формат — числовой RGB565, без перестановки байтов для SPI. Произвольная alpha не поддерживается.

Возврат: first — индекс первого изменённого пикселя; end — индекс после последнего; count — число реально изменившихся пикселей. При отсутствии изменений first=end=n, count=0. Внутри интервала могут быть неизменённые пиксели. При n=0 результат {0,0,0}. Для n>0 указатели должны быть действительными; проверки статуса нет.

```cpp
uint16_t a[] = {0xf800, 0xffff, 0x07e0, 0x001f};
uint16_t b[] = {0x001f, 0xffff, 0x07e0, 0xf800};
uint16_t dst[] = {0, 0xffff, 0x07e0, 0};
ChangedSpan s = blend565_half_update(dst, a, b, 4);
// dst: 780F FFFF 07E0 780F; s={0,4,2}
```

Повторный вызов с теми же данными: {4,4,0}. update и scalar эквивалентны; packed — экспериментальный SWAR с тем же результатом, на протестированных платах медленнее. Используйте update по умолчанию. [RGB565Blend](../examples/RGB565Blend/RGB565Blend.ino).

## 4. Изменённые тайлы (StreamAccelRegions.h)

```cpp
struct TileLayout {
    size_t width, height, stride, pixel_bytes, tile_width, tile_height;
};
struct DirtyStats { size_t tiles, changed_tiles, changed_bytes; };
struct Rect { size_t x, y, width, height; };
size_t dirty_map_bytes(const TileLayout& layout);
bool scan_dirty_tiles(const uint8_t* current, const uint8_t* prev,
                      size_t image_capacity, const TileLayout& layout,
                      uint8_t* map, size_t map_capacity, DirtyStats& stats);
bool coalesce_dirty_tiles(const TileLayout& layout, const uint8_t* map,
                          size_t map_capacity, Rect* rects,
                          size_t rect_capacity, size_t& count);
```

width, height и размеры тайла — в пикселях; stride — шаг строки в байтах, pixel_bytes — байт/пиксель (2 для RGB565). stride >= width*pixel_bytes; размеры ненулевые. image_capacity — доступный размер **каждого** изображения: минимум (height-1)*stride+width*pixel_bytes. Padding строк игнорируется.

tx=ceil(width/tile_width), ty=ceil(height/tile_height). dirty_map_bytes возвращает ceil(tx*ty/8) либо 0 для недопустимой геометрии. Карта: бит k=y*tx+x, младший бит первым (map[k/8] & (1u << (k%8))). scan возвращает true при успехе и заполняет map и stats. stats.tiles — число всех тайлов, changed_tiles — число изменённых, changed_bytes — объём **полных** изменённых тайлов без padding (не число отличающихся байт). Краевые тайлы обрезаются до кадра.

coalesce возвращает true и count — число прямоугольников, без перекрытий; сначала объединяет горизонтальные серии, затем одинаковые серии по вертикали. Это точное покрытие изменённых тайлов, не обязательно минимальное число прямоугольников. rect_capacity измеряется в элементах Rect; tx*ty — безопасный максимум. Если map полностью чистая, допустим nullptr и нулевая ёмкость rects, count=0. При false count=0, содержимое rects недействительно. При false scan не используйте map.

```cpp
uint16_t prev[32] = {}, cur[32] = {};
cur[1] = cur[6] = 0xffff;
TileLayout l = {8, 4, 16, 2, 4, 2};
uint8_t map[1];
Rect rects[4];
DirtyStats stats;
size_t count = 0;
bool ok = scan_dirty_tiles(reinterpret_cast<const uint8_t*>(cur),
    reinterpret_cast<const uint8_t*>(prev), sizeof(cur), l,
    map, sizeof(map), stats)
    && coalesce_dirty_tiles(l, map, sizeof(map), rects, 4, count);
```

Результат: map=0x03, tiles=4, changed_tiles=2, changed_bytes=32, count=1, rects[0]={0,0,8,2}. На дисплей передавайте 8 пикселей из каждой из двух строк по адресу cur+(rect.y+row)*8+rect.x. Для общего кадра используют stride, а не width. При изменении области prev обновляйте только после успешной передачи. Если предыдущий кадр неизвестен, нужен первоначальный полный вывод. Не используйте &rects[0] при count=0. [DirtyRectangles](../examples/DirtyRectangles/DirtyRectangles.ino).

## 5. Параллельное смешивание (StreamAccelParallel.h, StreamAccelEsp32.h)

```cpp
using Job = void(*)(void*);
using PairExecutor = void(*)(Job, void*, Job, void*, void*);
ChangedSpan blend565_half_parallel(uint16_t* dst, const uint16_t* a,
    const uint16_t* b, size_t n, PairExecutor executor,
    void* context = nullptr);
```

Возвращает тот же ChangedSpan, что update. Делит массив на две независимые части. executor(a,x,b,y,context) должен вызвать a(x) и b(y) ровно по одному разу и дождаться обоих до возврата (иначе возможен доступ к уже уничтоженным локальным данным). nullptr или n<2 — последовательный путь.

Адаптер ESP32 доступен при ESP_PLATFORM, отдельный include StreamAccelEsp32.h. Esp32PairWorker::begin() создаёт задачу на другом ядре и два семафора, true при успехе; на одноядерной конфигурации false. active() сообщает, создан ли worker. execute — статический PairExecutor; если context отсутствует или worker неактивен, выполняет последовательно. end() завершает задачу и освобождает семафоры. Деструктор вызывает end(); копирование запрещено. Все begin/execute/end — из единственной задачи-владельца, без конкурентных вызовов. Создавайте worker один раз, переиспользуйте; на маленьких блоках выигрыш не гарантируется.

```cpp
#include <StreamAccelEsp32.h>
// Внутри функции задачи-владельца; a/b/dst уже выделены.
Esp32PairWorker worker;
bool dual = worker.begin();
ChangedSpan s = blend565_half_parallel(dst, a, b, n,
    dual ? Esp32PairWorker::execute : nullptr, &worker);
worker.end();
```

[ParallelBlend](../examples/ParallelBlend/ParallelBlend.ino) сравнивает результат с последовательным эталоном: count=4096, pixel=780F, OK; на одноядерной плате — Scalar fallback.

## 6. Staging для PSRAM (StreamAccelMemory.h)

```cpp
bool blend565_half_staged(uint16_t* dst, const uint16_t* a,
    const uint16_t* b, size_t n, uint16_t* scratch,
    size_t scratch_elements, ChangedSpan& result);
bool scan_dirty_tiles_staged(const uint8_t* current, const uint8_t* prev,
    size_t image_capacity, const TileLayout& layout, uint8_t* map,
    size_t map_capacity, DirtyStats& stats, uint8_t* scratch,
    size_t scratch_bytes);
```

blend использует внутренний scratch на три массива по k пикселей: scratch_elements=3*k **элементов uint16_t** (6*k байт), k>=1. result совпадает с обычным смешиванием; записывается диапазон изменений каждого чанка, в том числе неизменённые пиксели внутри него. true — успех, false — недопустимые аргументы/scratch. n=0 даёт true без обращения к буферам.

scan требует внутренний scratch: 2*width*pixel_bytes*min(height,tile_height) + ceil(tx/8) **байт** (две плотные полосы и карта одной полосы). Остальные параметры и результат совпадают с scan_dirty_tiles. При false не используйте карту или статистику.

```cpp
uint16_t scratch[3 * 128];
ChangedSpan s;
bool ok = blend565_half_staged(dst, a, b, n, scratch, 3 * 128, s);
// Для l={8,4,16,2,4,2}: scratch сканирования = 65 байт.
```

[StagedMemory](../examples/StagedMemory/StagedMemory.ino) выделяет PSRAM через heap_caps_malloc, проверяет наличие памяти, освобождает буферы. Ожидается changed=1024, pixel=780F; map=0F, dirty=4, bytes=64. Без PSRAM пример пропускается. Staging в 0.2.1 опционален: повторное копирование в большинстве тестов замедляло обработку; измеряйте на реальных данных.

## 7. Практические ограничения

- Политика Raw не сжимает. Zero scratch означает отсутствие временного блока у встроенного кодировщика, а не отсутствие packet/out/prev.
- Буферы с RGB565 можно передавать кодеку как байты, соблюдая согласованный порядок байтов.
- Для LVGL используйте уже имеющийся flush callback и не нарушайте владение draw buffer до завершения DMA. Библиотека не заменяет LVGL invalidation.
- Для устройств с ограниченной RAM используйте блоки/полосы и выделяйте буферы заранее. Сначала измеряйте прямой путь; подключайте parallel/staging по результатам.
- Скорость из benchmark не равна FPS дисплея или скорости сети. Это экспериментальная версия API, без реализованного аппаратного SIMD.
