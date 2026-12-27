# Matterhorn

Matterhorn — движок веб-контента на C++20. Он загружает ресурсы по сети, разбирает HTML, XML, CSS и JavaScript, выполняет layout и формирует растровые тайлы или сцену слоёв для платформенного UI.

Репозиторий содержит движок, iOS-обвязку и исходники необходимых сторонних библиотек. Готового standalone-браузера и командной строки для запуска страниц в репозитории нет. Основной host API — `app/engine_host.h`.

> Перед использованием прочитайте [LICENSE](LICENSE). Текущая лицензия содержит ограничения на встраивание, распространение и другие способы использования исходного кода.

## Возможности

- DOM и загрузка HTML, XML, текстовых документов и изображений.
- CSS-токенизация, селекторы, computed styles, блочная, flex, grid, table и inline-разметка.
- JavaScript на QuickJS, WebAssembly, Web Crypto, Web Audio, `fetch`, WebSocket, Web Storage и IndexedDB.
- HTTP/1.1, HTTP/2, TLS, cookies, HSTS, CORS, HTTP-кэш и data/blob URL.
- Растрирование JPEG, PNG, GIF, WebP и SVG.
- HLS и MPEG-TS, а также платформенный backend для медиа на Apple и Android.
- Touch-события, прокрутка, pinch-to-zoom, текстовый ввод, диалоги и внешняя навигация.
- Инкрементальная отрисовка с damage-регионами, tile cache и композицией слоёв.

Поддержка конкретных Web API определяется встроенной реализацией и платформенным backend. Для нового приложения проверяйте нужный API в `engine/script`, `engine/media`, `engine/audio`, `engine/crypto` и `engine/wasm`.

## Архитектура

Поток обработки страницы выглядит так:

```text
NetworkContext
      ↓
Page / Content
      ↓
DOM → StyleResolver → LayoutEngine → DisplayList
                                      ↓
                         Compositor или Rasterizer
                                      ↓
                    HostMessage → платформенный UI
```

`EngineHost` владеет сетевым контекстом, JavaScript runtime, шрифтами, страницей, очередью команд и raster worker. Работа движка выполняется в фоновых потоках. Платформенный слой получает уведомление через `HostListener::hostHasMessages()`, забирает сообщения методом `takeMessages()` и обновляет свой UI.

## Структура проекта

| Каталог | Назначение |
| --- | --- |
| `engine/base` | Базовые типы, память, строки, контейнеры, hash и UTF-8 |
| `engine/net` | URL, DNS, HTTP, HTTP/2, TLS, cookies, HSTS, cache и WebSocket |
| `engine/dom` | DOM и XML |
| `engine/css` | Токенизация, разбор CSS, селекторы и значения |
| `engine/style` | Каскад и вычисление стилей |
| `engine/layout` | Layout и box model |
| `engine/paint` | Display list, композиция, hit testing и rasterization |
| `engine/page` | Browsing context, навигация, viewport, touch и текстовый ввод |
| `engine/script` | QuickJS runtime, Web API, workers и IndexedDB |
| `engine/image` | Декодирование и кодирование изображений |
| `engine/media`, `engine/audio` | Медиа, HLS, MSE и Web Audio |
| `engine/text` | Шрифты, HarfBuzz, FreeType, bidi и перенос строк |
| `engine/wasm` | WebAssembly VM |
| `app` | `EngineHost` и пример iOS UI-слоя на UIKit/Core Animation |
| `tools` | Генерация встроенных JavaScript builtins |
| `third_party` | Исходники сторонних библиотек и списки файлов сборки |

## Сборка

Сборка рассчитана на macOS с iPhoneOS SDK и Apple cross-toolchain. Makefile использует `clang`, `clang++` и `ld` из каталога, переданного в `TOOLCHAIN`.

```sh
export SDK="$(xcrun --sdk iphoneos --show-sdk-path)"
export TOOLCHAIN="$(dirname "$(xcrun --find clang)")/.."

make \
  SDK="$SDK" \
  TOOLCHAIN="$TOOLCHAIN" \
  ARCH=arm64 \
  DEPLOYMENT=12.0
```

Результат находится в `build/Matterhorn.o`. Каталог сборки можно изменить параметром `BUILD_DIR`:

```sh
make BUILD_DIR=build-arm64 SDK="$SDK" TOOLCHAIN="$TOOLCHAIN" ARCH=arm64 DEPLOYMENT=12.0
```

Цели и параметры Makefile:

- `all` собирает объектный файл Matterhorn и по умолчанию является целью по умолчанию.
- `builtins` отдельно генерирует `build/generated/builtins.inc` через host-компилятор.
- `SDK` должен указывать на iPhoneOS SDK.
- `TOOLCHAIN` должен указывать на каталог, в котором находятся `bin/clang`, `bin/clang++` и `bin/ld`.
- По умолчанию Makefile задаёт `ARCH=armv7` и `DEPLOYMENT=4.3`. Для современных Xcode и устройств обычно требуется явно задать актуальные значения, как в примере выше.

`Matterhorn.o` — relocatable object, а не готовое приложение. Подключите его к iOS target вместе с системными фреймворками и настройками, необходимыми вашему приложению.

## Работа через `EngineHost`

Минимальный каркас интеграции на C++ выглядит так:

```cpp
#include "engine_host.h"

class Listener final : public mh::app::HostListener {
public:
    void hostHasMessages() override
    {
        // Сигнализировать UI/event loop. Здесь не нужно выполнять UIKit-код.
    }
};

Listener listener;
mh::app::EngineHost host(listener, true, true);
mh::page::Screen screen {
    .width = 390,
    .height = 844,
    .pixelRatio = 3,
    .darkColorScheme = false,
};

if (!host.start(dataDirectory, cacheDirectory,
                "MyApp/1.0", "ru-RU,en;q=0.9", screen)) {
    // Не удалось инициализировать event loop, transport или worker.
}

host.loadInput("https://example.com");
```

`dataDirectory` используется для постоянных данных движка, включая cookies и HSTS. `cacheDirectory` используется для HTTP-кэша и кэша bytecode JavaScript. Передавайте существующие директории приложения и создавайте их до вызова `start()`.

После `start()` движок запускает свои worker threads. Перед уничтожением `EngineHost` вызовите `shutdown()`. `shutdown()` дожидается завершения потоков, поэтому его удобно выполнять на фоне, если UI-поток не должен блокироваться.

## Команды движка

Наиболее часто используемые методы `EngineHost`:

| Метод | Назначение |
| --- | --- |
| `loadInput(input)` | Загружает URL, host-like ввод или выполняет поиск по тексту |
| `launchMiniApp(url)` | Запускает доверенный HTTPS mini app-контекст |
| `goBack()`, `goForward()`, `reload()`, `stopLoading()` | Управляют навигацией |
| `resetPage()` | Закрывает текущий browsing context и очищает history |
| `setScreen(screen)` | Обновляет размер viewport, pixel ratio и цветовую схему |
| `setVisible()`, `suspend()`, `resume()` | Управляют видимостью и фоновой работой |
| `tap()`, `touch()` | Передают pointer/touch input |
| `setScrollPosition()` | Устанавливает scroll position документа или nested scroller |
| `dialogKey()`, `answerDialog()` | Обрабатывают keyboard/dialog UI |
| `editTextInput()` | Передаёт состояние нативного текстового поля обратно в страницу |
| `requestTiles()` | Запрашивает raster tiles для видимой области |
| `sendMiniAppEvent()` | Передаёт JSON-событие в mini app |
| `purgeMemory()`, `persist()` | Освобождают кэши и сохраняют persistent state |

`loadInput()` принимает полный URL. Строка вида `example.com` преобразуется в HTTPS URL. Остальной текст отправляется в HTML-версию DuckDuckGo, которая задана в `engine/page/page.cpp`.

## Очередь сообщений и отрисовка

`HostListener::hostHasMessages()` сообщает, что в очереди есть новые `HostMessage`. Типы сообщений:

- `State` — URL, title, размеры контента, viewport scale, history flags, damage и, в режиме композиции, `Scene` и `TouchMap`.
- `Scroll`, `Pan`, `PanMoved`, `Zoom` — изменения прокрутки, pan-жеста и масштаба.
- `Tile` — готовый растровый тайл.
- `External` — URL, который нужно открыть средствами платформы.
- `Dialog` — `alert`, `confirm`, `prompt` и clipboard-запросы.
- `TextInput` — описание нативного поля ввода.
- `MiniAppEvent` — имя и JSON-данные события mini app.

Типичный цикл обработки выглядит так:

```cpp
mh::Vector<mh::app::HostMessage> messages;
host.takeMessages(messages);

for (auto& message : messages) {
    switch (message.type) {
    case mh::app::MessageType::Tile:
        // Передать message.tile в CALayer/другой surface.
        mh::app::EngineHost::releaseTile(message.tile);
        break;
    case mh::app::MessageType::State:
        // Сохранить state и обновить viewport/UI.
        break;
    default:
        // Обработать остальные типы сообщений.
        break;
    }
}
```

Каждый `Tile` передаёт владение буфером пикселей получателю. После использования обязательно вызовите `EngineHost::releaseTile()`. Для сценария с Core Animation можно использовать `app/MHLayerTree.h`, `MHCreateTileImage()` и режим `EngineHost(listener, true, true)`.

Параметр `compositeFixed` включает отдельный fixed plane. Параметр `compositeLayers` включает передачу сцены слоёв, nested scrolling bindings и touch map для layer-based rendering. Если UI полностью растеризует страницу сам, используйте raster tiles и не включайте композицию слоёв без необходимости.

## Сторонние компоненты

В `third_party` включены исходники QuickJS, mbedTLS, nghttp2, Lexbor, zlib, Brotli, FreeType, HarfBuzz, libjpeg-turbo, libwebp, libgif, libspng, NanoSVG и web-streams polyfill. Их лицензии и notices находятся рядом с исходниками. Условия для самого Matterhorn указаны в [LICENSE](LICENSE).

## Лицензия

Исходный код Matterhorn распространяется по проприетарной лицензии из [LICENSE](LICENSE). Сторонние компоненты остаются под своими отдельными лицензиями.

