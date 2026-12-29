# Vulkan: The Quest 🐉

**Three idiots walk into a GPU...**

This is the story of:
1. 🧑‍💻 **Me** - Trying to render a triangle
2. 📚 **The Docs** - 800 pages of "just initialize the VkInstance"
3. 🤖 **An AI** - Confidently suggesting `vkDoTheThing(buffer, magic)`

## 🔨 Сборка через CMake

Нужны: CMake 3.20+, MinGW-w64 (`g++` и `mingw32-make` в `PATH`) и Vulkan SDK с переменной окружения `VULKAN_SDK`.

Windows (MinGW):
```powershell
cmake --preset mingw-debug
cmake --build --preset mingw-debug
cd build
.\vulkan_test.exe
```

Для Release-сборки используйте пресет `mingw-release`.
CMake сам компилирует шейдеры через `glslc`, если тот найден, и копирует `Shaders/` и `textures/` рядом с исполняемым файлом.

Linux:
```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
cd build && ./vulkan_test
```

### Модель и управление

Папка `model/` не хранится в git — положите туда `.obj`-файлы перед сборкой (CMake скопирует все `model/*.obj` в `build/model/`). Модели загружаются в `initVulkan()` вызовами `createModelBuffers("Имя.obj", матрица_положения)`.

- **W / S** (или ↑ / ↓) — вперёд / назад
- **A / D** (или ← / →) — влево / вправо
- **Space / E** — вверх, **Ctrl / Q** — вниз
- **Мышь** — поворот камеры
- **Esc** — выход

## 🎯 Mission Impossible
- Make Vulkan less scary than my morning coffee
- Trick an AI into understanding graphics pipelines
- Document our failures so you can laugh at us

## 🚧 Current Status
`vkCreateResult result = VK_ERROR_INCOMPLETE;`
(Translation: We got the window open! Maybe.)

## 🎪 The Circus
- **Ring 1:** Me vs. Validation Layers
- **Ring 2:** AI hallucinating Vulkan extensions  

## 📈 Progress Bar
[▓▓░░░░░░░░] 10% - Successfully installed the SDK!\
[⚠️⚠️⚠️⚠️⚠️] 90% - Validation layer errors

## 🤝 Join the Madness
Found a new way to segfault the GPU?  
AI suggested something hilariously wrong?  
Actually understand descriptor sets?

**You're our kind of people.** 

---

*When in doubt, `vkCmdBeginDebugUtilsLabelEXT()` your life choices.*
