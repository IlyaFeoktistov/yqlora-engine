# Yqlora Engine

[English version](README.md)

![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![Platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-lightgrey.svg)

3D игровой движок с редактором на C++20.

> **Статус:** ранняя разработка.

## Планы

MVP: всё, что нужно для небольшого прототипа игры.

- [x] Дерево сцены, компоненты, трансформы, файлы сцен
- [x] Основа рендера: меши, сетка редактора, контур выбранного объекта
- [x] Редактор: менеджер проектов, дерево сцены, инспектор, файлы, манипуляторы
- [x] Play / Stop в редакторе
- [x] Скрипты на C++ на узлах ([первый скрипт](docs/guide/first-script.ru.md))
- [x] Сборка скриптов из редактора, горячая перезагрузка
- [x] Меши из файлов (glTF) и текстуры ([импорт модели](docs/guide/import-model.ru.md))
- [x] Материалы, свои шейдеры, свет, небо, солнце и тени ([свой шейдер, материал и небо](docs/guide/shader-material-sky.ru.md))
- [x] Префабы с переопределениями, вложенностью и вариантами, создание объектов в игре и пул ([префабы](docs/guide/prefabs.ru.md))
- [x] Доступ к сцене из кода, ссылки в инспекторе, события, таймеры, открытие кода в своём редакторе ([первый скрипт](docs/guide/first-script.ru.md))
- [x] Физика: тела, коллайдеры, триггеры, запросы, контроллер персонажа, скрепления, цепи тел ([физика](docs/guide/physics.ru.md))
- [x] Камеры: от третьего и первого лица, полёт, следование, ракурсы с переходами, захват курсора ([камеры](docs/guide/cameras.ru.md))
- [x] Готовые компоненты игры: ходьба, движение по пути, здоровье и возрождение, взаимодействие, контексты ввода ([готовые компоненты игры](docs/guide/gameplay.ru.md))
- [x] Блокаут: фигуры, которые рисуют и тянут в окне сцены, материалы-сетки, сохранение моделью ([блокаут](docs/guide/blockout.ru.md))
- [x] Частицы: эффекты из модулей с кривыми и градиентами, картинка или материал, частицы со сложением и освещённые, столкновения, вложенные эмиттеры, предпросмотр в окне сцены ([огонь и дым](docs/guide/fire-and-smoke.ru.md))
- [x] Звук: источники в пространстве с объёмным звуком в наушниках (HRTF), шины с эффектами, стены, которые глушат, отзвук по геометрии и по зонам, обход препятствий, зоны фона, запечённые пробы, удары и шаги по поверхности, громкости игрока ([звук и музыка](docs/guide/audio.ru.md))
- [x] Интерфейс игрока: холсты, раскладка, текст, кнопки и поля, меню и пауза, темы, 2D-вид в редакторе, настройки игрока (экран, графика с AMD FSR 1, переназначение клавиш, язык), переводы игры, готовые главное меню, меню паузы и настроек ([интерфейс игрока и меню](docs/guide/ui.ru.md))
- [x] Запуск игры без редактора: собранная папка с проигрывателем и пакетом, смена сцен и загрузка в фоне, сохранения, окно игры, заставка, экспорт и импорт проектов и сцен ([сборка игры](docs/guide/build.ru.md))
- [x] Анимация: любое свойство узлов и компонентов на шкале времени, ключи с кривыми, запись, предпросмотр в сцене, события, проигрывание из кода и по шкале времени; скелеты и меши со скином из glTF с их анимациями, плавные переходы, слои с масками костей, добавочные позы, готовый аниматор персонажа; IK конечностей, взгляда, прицела, цепочек и ног по земле, рэгдоллы с мышцами ([анимируем дверь](docs/guide/animation.ru.md), [персонаж, который ходит по лестнице](docs/guide/character-ik.ru.md))
- [x] Навигация: карты, запечённые из уровня в фоне, пути, персонажи, которые обходят друг друга, дорогие области, лестницы и прыжки, подвижные препятствия, ходьба по щелчку, гизмо карт и путей ([персонажи, которые обходят препятствия](docs/guide/navigation.ru.md))
- [x] ИИ персонажей: деревья поведения с доской и панелью дерева, которая в Play показывает выполняющуюся ветку, готовые листья (идти, убегать, ждать, смотреть, анимация, метод компонента) и листья игры, зрение лучами, слух сквозь стены, память, фракции ([враг, который патрулирует и преследует](docs/guide/enemy-ai.ru.md))
- [x] Постобработка: автоэкспозиция, свечение, TAA и FXAA, затенение окружением, объёмный туман с лучами света и объёмами тумана, объёмные облака с их тенями, живое глобальное освещение, глубина резкости, размытие в движении, блики и грязь объектива, цветокоррекция с таблицами .cube, контуры, мультяшные материалы, полосы цвета и крупные пиксели, объёмы, которые смешиваются по месту и весу, свои эффекты игры материалами ([постобработка](docs/guide/post-processing.ru.md))
- [x] Декали: картинки на поверхностях до освещения (цвет, неровности, блеск, свечение), свои шейдеры декалей, пул следов пуль и крови с пределом и угасанием, следы от ударов частиц, создание на поверхность под взглядом ([следы пуль и грязь](docs/guide/decals.ru.md))
- [x] Сплайны: гладкие кривые с креном и ровным ходом, предметы и камеры по ним, дороги и трубы вдоль них, расстановка префабов, правка точек и касательных в окне сцены ([дорога и поезд](docs/guide/splines.ru.md))
- [x] Ландшафт: карты высот с уровнями детализации без швов, слои грунта со смешиванием по высоте, дыры под пещеры, кисти лепки, террасы, осыпи и размыв водой, краска по правилам склона и высоты, карты высот и весов из других программ, столкновения с материалом слоя, правки из кода ([долина с пещерой](docs/guide/terrain.ru.md))
- [ ] Документация: публичный API, внутреннее устройство движка, руководство по редактору

После MVP: фотореалистичная картинка по умолчанию
([постобработка и фотореализм](docs/architecture/rendering.ru.md#фотореализм-по-умолчанию-planned-after-the-mvp)),
скрипты на Luau, затем 2D, затем визуальный скриптинг (блоки и связи
вместо кода, вешается на узел как любой другой скрипт).

Архитектура: [обзор и документы по подсистемам](docs/architecture/README.ru.md).

## Сборка

Нужны CMake 3.26+, компилятор C++20 (GCC 13+, MinGW-w64 или Visual Studio 2022) и Ninja.
Библиотеки CMake скачивает сам при конфигурации.

### Linux / WSL

```bash
sudo apt install build-essential cmake ninja-build libx11-dev libxext-dev libxrandr-dev \
  libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev libwayland-dev \
  libxkbcommon-dev libegl-dev libdecor-0-dev

make run    # собрать и запустить
make test   # собрать и прогнать тесты
```

### Windows

```powershell
cmake --preset debug          # MinGW-w64 + Ninja; с Visual Studio пресет vs2022
cmake --build --preset debug
.\build\debug\bin\yqlora.exe
```

Программа запускается без консоли и пишет в лог только предупреждения и ошибки;
`yqlora.exe --debug` пишет всё и показывает лог в консоли.

## Сторонние компоненты

| Компонент | Лицензия |
|---|---|
| [SDL3](https://github.com/libsdl-org/SDL) | zlib |
| [glm](https://github.com/g-truc/glm) | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | MIT |
| [cgltf](https://github.com/jkuhlmann/cgltf) | MIT |
| [stb_image](https://github.com/nothings/stb) | MIT или общественное достояние |
| [MikkTSpace](https://github.com/mmikk/MikkTSpace) | zlib |
| [bc7enc_rdo](https://github.com/richgel999/bc7enc_rdo) | MIT или общественное достояние |
| [xxHash](https://github.com/Cyan4973/xxHash) | BSD-2-Clause |
| [glslang](https://github.com/KhronosGroup/glslang) | BSD-3-Clause и другие (см. его LICENSE.txt) |
| [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) | Apache-2.0 |
| [AMD FidelityFX FSR 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) | MIT |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | MIT |
| [miniaudio](https://miniaud.io), с её отзвуком verblib | общественное достояние или MIT-0 |
| [stb_vorbis](https://github.com/nothings/stb) | MIT или общественное достояние |
| [Steam Audio](https://github.com/ValveSoftware/steam-audio) | Apache-2.0; библиотеки внутри неё перечислены в её THIRDPARTY.md |
| [FreeType](https://freetype.org) | FreeType License (FTL) |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | MIT ("Old MIT") |
| [msdfgen](https://github.com/Chlumsky/msdfgen) | MIT |
| [doctest](https://github.com/doctest/doctest) | MIT |
| [glad](https://github.com/Dav1dde/glad) (сгенерированный загрузчик) | CC0-1.0 или WTFPL; части Khronos - Apache-2.0 |
| Шрифт [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) | [SIL OFL 1.1](assets/fonts/OFL.txt) |
| Иконки [Lucide](https://lucide.dev) | [ISC](assets/fonts/Lucide-LICENSE.txt) |

## Лицензия

[MIT](LICENSE)
