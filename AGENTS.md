# Repository Guidelines

## Project Structure & Module Organization

This repository builds the `yuri-music` C++23 desktop application. YUC generates
`generated/cppm/main.cpp` from `src/app.vue`. Under `src/`, Vue screens live in `pages/`,
reusable components in `components/` and CSS in `assets/styles/`. C++ modules live in
`stores/`, `models/`, `services/` and `utils/`. Native windows, widgets, detail rendering
and platform integrations live in `native/`. Shared bindings are in `libs/`, while
`libs/qq-music-api` is a Git submodule. SVG icons belong in `resources/svg/`; CMake copies
the complete `resources/` tree beside the executable. Platform dependency setup belongs in
`cmake/`.

## Build, Test, and Development Commands

If `libs/yuri-ui` is a local junction to a shared checkout, initialize only
`libs/qq-music-api` and skip the recursive update below. For a fresh clone, initialize both dependencies.

```bash
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
./build/yuri-music
```

CMake 4.0+, Ninja, and a compiler with C++23 module support are required (Clang 19+ on
Linux; MSVC 19.38+ or GCC 15+ where supported). The build also expects the external
`yuri_lib` target and 64-bit BASS libraries described by `cmake/bass.cmake`. Platform and
renderer dependencies come with `libs/yuri-ui` (Vulkan SDK, FreeType, Fontconfig,
libpng, libjpeg-turbo, expat, waylandpp and xkbcommon on Linux; Direct3D 11 and DXGI from the
Windows SDK). Use `cmake --build build --clean-first` after module dependency changes.

The framework's own tests are built and registered by the `libs/yuri-ui` subdirectory; run
them with `ctest --test-dir build/libs/yuri-ui --output-on-failure` (`mouse_dispatch_test`
needs no display, `graphics_test` needs a GPU). `vbox_stretch_yields_height` and
`property_thread_hop` have failed independently of this app. The Windows offline suite uses
`scripts/check.ps1` and replaces the generated entry with `tests/verify.cpp` when
`YURI_MUSIC_VERIFY=ON`. At minimum, contributors
must complete a clean build and manually exercise the affected page, playback control, or
login flow. If tests are added through CTest, run them with
`ctest --test-dir build --output-on-failure` and name test files after the feature under test.

## Coding Style & Naming Conventions

Before editing code, read `docs/style.md`; it is the authoritative project style
guide. Also run `clang-format -i <changed-file>` before committing. `.clang-format` specifies
two-space indentation, a 100-column limit, no tabs, right-aligned pointers, and ungrouped
parameters.

Keep files and module partitions in `snake_case` (`song_item.cppm`,
`components:song_item`). Use `PascalCase` for classes, `camelCase` for functions,
`snake_case` for variables and data members, and `kPascalCase` for constants. Preserve the
project's Chinese comments and user-facing copy where appropriate.

## Commit & Pull Request Guidelines

Recent history follows Conventional Commit prefixes, often with a scope, for example
`feat(yuri-music): 新增用户资料卡` or `fix(yuri-music): 修正歌曲列表布局`. Use a concise
imperative summary and keep unrelated changes separate. Pull requests should explain the
behavioral change, list build/manual verification, link relevant issues, and include
screenshots or a short recording for visible UI changes. Call out submodule updates and any
new runtime assets or platform dependencies explicitly.
