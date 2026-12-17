#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <array>
#include <cstdint>
#include <optional>
#include <unordered_set>

#include "game_controller.hpp"

using emscripten::val;

class WasmGameController {
 public:
  WasmGameController(const val& tiles_js, int pawn_pos)
      : controller_(parse_tiles(tiles_js, orientations_),
                    static_cast<std::int8_t>(pawn_pos)) {}

  val get_state() const {
    const State st = controller_.get_current_state();
    val result = val::object();
    result.set("pawnPos", static_cast<int>(st.pawn_pos));
    result.set("waterPos", static_cast<int>(st.water_pos));
    result.set("isGoal", controller_.is_goal());

    val tiles = val::array();
    unsigned idx = 0;
    for (int pos = 1; pos <= 9; ++pos) {
      const TileNames t = st.tiles[static_cast<std::size_t>(pos)];
      if (t != TileNames::Water) {
        const auto tid = static_cast<std::size_t>(t);
        val entry = val::object();
        entry.set("id", static_cast<int>(tid));
        entry.set("pos", pos);
        entry.set("orientation", orientations_[tid]);
        tiles.set(idx++, entry);
      }
    }
    result.set("tiles", tiles);
    return result;
  }

  bool is_goal() const { return controller_.is_goal(); }

  bool move_tile(int from_pos) {
    return controller_.move_tile(static_cast<std::int8_t>(from_pos));
  }

  bool move_pawn(int to_pos) {
    return controller_.move_pawn(static_cast<std::int8_t>(to_pos));
  }

  bool apply_hint() {
    auto hint = controller_.get_hint();
    if (!hint.has_value()) return false;
    controller_.set_state(*hint);
    return true;
  }

  bool is_solvable() {
    if (controller_.is_goal()) return true;
    return controller_.get_hint().has_value();
  }

  val get_valid_moves() const {
    auto [pawn_moves, tile_moves] = controller_.get_valid_moves();
    val res = val::object();
    val pm = val::array();
    for (unsigned i = 0; i < pawn_moves.size(); ++i) {
      pm.set(i, static_cast<int>(pawn_moves[i]));
    }
    val tm = val::array();
    for (unsigned i = 0; i < tile_moves.size(); ++i) {
      tm.set(i, static_cast<int>(tile_moves[i]));
    }
    res.set("pawnMoves", pm);
    res.set("tileMoves", tm);
    return res;
  }

 private:
  static input_tile_data_t parse_tiles(
      const val& tiles_js,
      std::array<int, static_cast<std::size_t>(TileNames::End)>& orientations) {
    input_tile_data_t data{};
    orientations.fill(0);
    const unsigned len = tiles_js["length"].as<unsigned>();
    const unsigned count =
        std::min<unsigned>(len, static_cast<unsigned>(TileNames::End));
    for (unsigned i = 0; i < count; ++i) {
      const val pair = tiles_js[i];
      const int pos = pair[0].as<int>();
      const int orient = pair[1].as<int>();
      data[i] = {static_cast<std::int8_t>(pos),
                 static_cast<std::int8_t>(orient)};
      orientations[i] = orient;
    }
    return data;
  }

  std::array<int, static_cast<std::size_t>(TileNames::End)> orientations_{};
  GameController controller_;
};

EMSCRIPTEN_BINDINGS(temple_trap_wasm) {
  emscripten::class_<WasmGameController>("GameController")
      .constructor<val, int>()
      .function("getState", &WasmGameController::get_state)
      .function("isGoal", &WasmGameController::is_goal)
      .function("moveTile", &WasmGameController::move_tile)
      .function("movePawn", &WasmGameController::move_pawn)
      .function("applyHint", &WasmGameController::apply_hint)
      .function("isSolvable", &WasmGameController::is_solvable)
      .function("getValidMoves", &WasmGameController::get_valid_moves);
}
