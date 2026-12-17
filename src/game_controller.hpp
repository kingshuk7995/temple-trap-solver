#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "board.hpp"
#include "solver.hpp"

class GameController {
 private:
  Board board;
  State current_state;
  std::optional<std::vector<State>> cached_path;
  std::size_t cache_index = 0;

 public:
  GameController(const input_tile_data_t& input_data, int8_t initial_pawn_pos)
      : board(input_data),
        current_state(State::from_input(initial_pawn_pos, input_data)) {}

  void set_state(const State& state) {
    current_state = state;
    /// @brief If state is on the remaining cached path, advance cursor in O(1)
    ///        for the common next-step case; otherwise invalidate the cache.
    if (cached_path.has_value()) {
      auto begin_it = cached_path->begin() +
                      static_cast<std::ptrdiff_t>(cache_index);
      auto it = std::find(begin_it, cached_path->end(), current_state);
      if (it != cached_path->end()) {
        cache_index =
            static_cast<std::size_t>(it - cached_path->begin());
      } else {
        cached_path = std::nullopt;
        cache_index = 0;
      }
    }
  }

  State get_current_state() const { return current_state; }

  bool is_goal() const { return current_state.is_goal(); }

  std::optional<State> get_hint() {
    if (is_goal()) return std::nullopt;

    if (cached_path.has_value() && cache_index + 1 < cached_path->size()) {
      if ((*cached_path)[cache_index] == current_state) {
        return (*cached_path)[cache_index + 1];
      }
    }

    // Rerun A*
    auto successors = [this](const State& s) { return s.successors(board); };
    auto goal_test = [](const State& s) -> bool { return s.is_goal(); };
    auto heuristics = [this](const State& s) -> int {
      return s.heuristic(board);
    };
    auto cost_between = [](const State&, const State&) -> int { return 1; };

    cached_path =
        astar(current_state, successors, goal_test, heuristics, cost_between);
    cache_index = 0;

    if (cached_path.has_value() && cached_path->size() > 1) {
      return (*cached_path)[1];
    }

    return std::nullopt;
  }

  /// @brief Attempt a tile move to the water position
  bool move_tile(int8_t from_pos) {
    auto successors = current_state.successors(board);
    for (const auto& succ : successors) {
      if (succ.water_pos == from_pos && current_state.water_pos != from_pos) {
        set_state(succ);
        return true;
      }
    }
    return false;
  }

  /// @brief Attempt a pawn move
  bool move_pawn(int8_t to_pos) {
    auto successors = current_state.successors(board);
    for (const auto& succ : successors) {
      if (succ.pawn_pos == to_pos && current_state.pawn_pos != to_pos) {
        set_state(succ);
        return true;
      }
    }
    return false;
  }

  /// @brief Return valid pawn destination positions and valid slidable tile positions
  std::pair<std::vector<int8_t>, std::vector<int8_t>> get_valid_moves() const {
    std::vector<int8_t> pawn_moves;
    std::vector<int8_t> tile_moves;
    auto successors = current_state.successors(board);
    for (const auto& succ : successors) {
      if (succ.pawn_pos != current_state.pawn_pos) {
        pawn_moves.push_back(succ.pawn_pos);
      } else if (succ.water_pos != current_state.water_pos) {
        tile_moves.push_back(succ.water_pos);
      }
    }
    return {std::move(pawn_moves), std::move(tile_moves)};
  }
};
