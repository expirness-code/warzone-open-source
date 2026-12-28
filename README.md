# warzone-open-source

Экспериментальный нативный 3D-движок на C++20 с OpenGL и Vulkan бэкендами.

## Возможности

- математика, камера и матрицы проекции для OpenGL и Vulkan;
- меши, сцена и модельные матрицы;
- frustum culling;
- OpenGL 3.3 бэкенд с VAO/VBO/EBO;
- Vulkan бэкенд с swapchain, depth buffer и push constants;
- демо с цветным кубом;
- unit-тесты независимого ядра.

Физика пока не реализована. Окно демо имеет фиксированный размер.

## Зависимости

- CMake 3.20 или новее;
- компилятор с поддержкой C++20;
- GLFW3;
- OpenGL и Vulkan development files для соответствующих бэкендов;
- `glslangValidator` для автоматической компиляции Vulkan шейдеров.

Бэкенды автоматически отключаются, если их SDK не найдены. Ядро и тесты собираются без графических зависимостей.

## Сборка и тесты

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Запуск демо

```bash
./build/wz_demo opengl
./build/wz_demo vulkan
```

Для Vulkan демо нужны `cube_vert.spv` и `cube_frag.spv`. CMake компилирует их в папку сборки, если найден `glslangValidator`.
