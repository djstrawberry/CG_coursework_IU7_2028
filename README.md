# Интерактивный конструктор планетных систем

Курсовая работа по компьютерной графике, МГТУ им. Н. Э. Баумана, ИУ7.

Приложение на C++20 и Qt 6 для создания, редактирования и трёхмерной визуализации планетных систем с моделированием орбитального движения и освещения.

## Структура

- `src/` — исходный код приложения и тесты (`src/tests/`).
- `report/` — исходники РПЗ на LaTeX, иллюстрации и материалы исследования.
- `release/main.pdf` — пояснительная записка.
- `slides/` — презентация к защите и UML-диаграмма.

## Сборка

Требуются CMake ≥ 3.16, компилятор C++20 и Qt 6 (Core, Gui, Widgets, OpenGLWidgets).

```bash
cmake -S src -B src/build
cmake --build src/build
ctest --test-dir src/build --output-on-failure
./src/build/PlanetSystemDesigner
```

РПЗ: XeLaTeX, Biber, класс BMSTU-IU8 и установленные шрифты Times New Roman и Courier New.
