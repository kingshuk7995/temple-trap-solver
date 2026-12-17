# 🏯 Temple Trap 3D Solver

A **C++23 / WebAssembly** A\* solver with an interactive **Three.js + Vite** 3D web frontend and watertight **Sculta** 3D models for the **Temple Trap** puzzle game.

**Game Link:** [Temple Trap – SmartGames](https://www.smartgames.eu/uk/one-player-games/temple-trap-0)

---

## ⚙️ Prerequisites
- **Emscripten (`emsdk`)** + **CMake** (≥ 3.21) + **Ninja** (to compile the C++23 WASM solver)
- **Node.js / npm** (for Vite & Three.js, and optional `npx sculta-3d` to regenerate `.glb` models)

---

## 🏗️ Build & Run

```bash
# 1. Build the C++23 WebAssembly solver (syncs into web/public/)
source /path/to/emsdk/emsdk_env.sh
cmake --workflow --preset wasm-release

# 2. Install web dependencies & start Vite dev server
cd web
npm install
npm run dev
```

Open `http://localhost:5173` in your browser.

To build a production static bundle (for GitHub Pages, Netlify, etc.):
```bash
cd web && npm run build   # outputs to web/dist/
```

To regenerate the 3D `.glb` models from the Sculta-Pipe sources:
```bash
./assets/generate_models.sh
```

---

## 🧠 Architecture

- **Solver (`src/`):** C++23 A\* search with an admissible Manhattan + exit-tile heuristic, compact 12-byte `State`, 44-bit packed SplitMix64 hashing, stack-allocated successor generation, `ankerl::unordered_dense::map`, and a Dial bucket queue — compiled to a **27 KB** `.wasm` module via `embind`.
- **3D Assets (`assets/sculta/` → `web/public/models/`):** Pure-Rust **Sculta** (`sculta-3d`) declarative `.sculta` scripts generating watertight PBR `.glb` models of every Temple Trap piece, the stone board frame, water basin, and explorer pawn.
- **Web Frontend (`web/`):** Vite + Three.js interactive 3D board with `OrbitControls`, soft shadows, smooth tile sliding & floor-aware pawn movement, Smart / Move Pawn / Slide Tile modes, Auto-Solve, and a Custom Level Builder.

---

## 🧩 Project Layout

| Path | Description |
|------|--------------|
| [`src/solver.hpp`](src/solver.hpp) | Generic A\* implementation using `ankerl::unordered_dense::map` and a bucket queue. |
| [`src/board.hpp`](src/board.hpp) | `Board` precomputed move masks, `State`, zero-allocation successors, and admissible heuristic. |
| [`src/game_controller.hpp`](src/game_controller.hpp) | Game state controller with O(1) hint path caching and valid-move queries. |
| [`src/wasm_bindings.cpp`](src/wasm_bindings.cpp) | Emscripten `embind` bridge exposing `GameController` to JavaScript. |
| [`assets/sculta/`](assets/sculta/) | Sculta-Pipe `.sculta` 3D model sources + regeneration script. |
| [`web/`](web/) | Vite + Three.js 3D web app (`index.html`, `style.css`, `app.js`, `public/models/*.glb`). |
