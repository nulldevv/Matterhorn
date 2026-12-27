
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
