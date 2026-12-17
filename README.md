# 🏯 Temple Trap Solver

A native C++23 & Qt6/QML graphical solver for the **Temple Trap** puzzle game.

**Game Link:** [Temple Trap – SmartGames](https://www.smartgames.eu/uk/one-player-games/temple-trap-0)

---

## ⚙️ Compilation

### 🧩 Prerequisites
- A C++ compiler supporting **C++23** (GCC, Clang, or MSVC)
- **CMake** (≥ 3.21) & **Ninja**
- **vcpkg** with `VCPKG_ROOT` set in your environment (`unordered-dense` is managed via `vcpkg.json`)
- **Qt6** is auto-fetched as prebuilt binaries via `aqtinstall` (`aqt` or `uvx`) during CMake configure if not already installed on the system

---

### 🏗️ Build & Run (Desktop Qt6)

```bash
export VCPKG_ROOT=/path/to/vcpkg
cmake --workflow --preset linux-release
./build/linux-release/temple_trap
```

### 🌐 Build & Run (WebAssembly / Emscripten)

```bash
source /path/to/emsdk/emsdk_env.sh
cmake --workflow --preset wasm-release
python3 -m http.server 8080 -d build/wasm-release
# Open http://localhost:8080 in your browser
```

---

## 🧠 Approach

- The solver uses an **A\*** search algorithm with an admissible Manhattan + exit-tile heuristic.
- Uses a compact 12-byte `State`, 44-bit packed SplitMix64 hashing, stack-allocated successor generation, `ankerl::unordered_dense::map`, and a Dial bucket queue.
- UI is rendered natively with **Qt6 / QML** (`qml/`), backed directly by the C++ `GameModel` (`src/game_model.hpp`).

---

## 🧩 Implementation Details

| File | Description |
|------|--------------|
| [`src/solver.hpp`](src/solver.hpp) | Generic A\* implementation using `ankerl::unordered_dense::map` and a bucket queue. |
| [`src/board.hpp`](src/board.hpp) | `Board` precomputed move masks, `State`, zero-allocation successors, and admissible heuristic. |
| [`src/game_controller.hpp`](src/game_controller.hpp) | Game state controller with O(1) hint path caching. |
| [`src/game_model.hpp`](src/game_model.hpp) | Qt6 `QObject` model bridging `GameController` and `levels.json` to QML. |
| [`src/main.cpp`](src/main.cpp) | Application entry point loading `qml/Main.qml`. |
| [`vcpkg.json`](vcpkg.json) | vcpkg manifest (`unordered-dense`, `qtbase`, `qtdeclarative`). |
