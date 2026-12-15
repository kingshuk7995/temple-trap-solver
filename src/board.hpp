#pragma once

/**
 * @file board.hpp
 * @brief Core data structures for board configuration and game state.
 *
 * Defines the Board and State classes used for tile layout,
 * movement rules, and interaction logic for the puzzle game.
 */

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <utility>
#include <vector>

#include "types.hpp"

/// @brief Directions for named direction
enum class Directions : std::int8_t {
  Up = 0,
  Down = 1,
  Left = 2,
  Right = 3,
};

/// @brief urility for getting opposite direction
/// @param dir a direction
/// @return opposite direction of dir
inline Directions opposite_dir(Directions dir) {
  switch (dir) {
    case Directions::Up:
      return Directions::Down;
    case Directions::Left:
      return Directions::Right;
    case Directions::Right:
      return Directions::Left;
    case Directions::Down:
      return Directions::Up;
    default:
      assert(0 && "unexpected path");
      return {};
  }
}

/// @brief a type for named floor
enum class Floor : std::int8_t {
  Top,
  Floor,
  Water,
};

/// @brief a type for tiletype
enum class TileTypes : int8_t {
  Water,
  Goal,
  Lane,
  L_Shape_Top,
  L_Shape_Bottom,
  Stairs,
};

/// @brief a type for each grid position inside the board
struct GridElement {
  std::array<std::pair<Directions, Floor>, 2> openings;
  Floor floor;
};

/**
 * @brief Board configuration
 * @paragraph
 * this is a class to store the general board configuration of the tile's
 * orientation and this is unique for a single game and common to all states
 */
class Board {
 public:
  Board(const input_tile_data_t& input_data) {
    for (int8_t i = 0; i < static_cast<int8_t>(TileNames::End); i++) {
      auto tile = static_cast<TileNames>(i);
      auto type = get_tiletype(tile);
      switch (type) {
        case TileTypes::Stairs:
          this->grid_info[i].floor = Floor::Floor;
          this->grid_info[i].openings =
              generate_opens_stairs(input_data[i].second);
          break;
        case TileTypes::L_Shape_Bottom:
          this->grid_info[i].floor = Floor::Floor;
          this->grid_info[i].openings =
              generate_from_L(input_data[i].second, Floor::Floor);
          break;
        case TileTypes::L_Shape_Top:
          this->grid_info[i].floor = Floor::Top;
          this->grid_info[i].openings =
              generate_from_L(input_data[i].second, Floor::Top);
          break;
        case TileTypes::Lane:
          this->grid_info[i].floor = Floor::Top;
          this->grid_info[i].openings =
              generate_opens_stairs(input_data[i].second);
          this->grid_info[i].openings[0].second = Floor::Top;
          this->grid_info[i].openings[1].second = Floor::Top;
          break;
        default:
          break;
      }
    }
    constexpr auto water_idx = static_cast<std::size_t>(TileNames::Water);
    constexpr auto goal_idx = static_cast<std::size_t>(TileNames::Goal);
    this->grid_info[water_idx].floor = Floor::Water;
    this->grid_info[water_idx].openings = {
        {{Directions::Up, Floor::Water}, {Directions::Up, Floor::Water}}};
    this->grid_info[goal_idx].floor = Floor::Top;
    this->grid_info[goal_idx].openings = {
        {{Directions::Right, Floor::Top}, {Directions::Right, Floor::Top}}};

    // Precompute compact direction lists, exit flags, and pawn-move bitmasks
    constexpr std::size_t kNumTiles = static_cast<std::size_t>(TileNames::End);
    for (std::size_t t1 = 0; t1 < kNumTiles; ++t1) {
      if (t1 == water_idx) {
        open_dir_count[t1] = 0;
        can_exit_goal[t1] = false;
        continue;
      }
      if (t1 == goal_idx) {
        open_dirs[t1][0] = Directions::Right;
        open_dir_count[t1] = 1;
        can_exit_goal[t1] = false;
      } else {
        open_dirs[t1][0] = grid_info[t1].openings[0].first;
        open_dirs[t1][1] = grid_info[t1].openings[1].first;
        open_dir_count[t1] = 2;
        bool exits = false;
        for (const auto& [d, f] : grid_info[t1].openings) {
          if (d == Directions::Left && f == Floor::Top) {
            exits = true;
          }
        }
        can_exit_goal[t1] = exits;
      }

      for (std::uint8_t k = 0; k < open_dir_count[t1]; ++k) {
        const auto [d1, f1] = grid_info[t1].openings[k];
        const Directions opp = opposite_dir(d1);
        std::uint16_t mask = 0;
        for (std::size_t t2 = 0; t2 < kNumTiles; ++t2) {
          if (t2 == water_idx) continue;
          for (const auto& [d2, f2] : grid_info[t2].openings) {
            if (d2 == opp && f2 == f1) {
              mask |= static_cast<std::uint16_t>(1u << t2);
              break;
            }
          }
        }
        can_move_mask[t1][static_cast<std::size_t>(d1)] = mask;
      }
    }
  }

  inline Floor get_floor(const TileNames name) const noexcept {
    return grid_info[static_cast<std::size_t>(name)].floor;
  }

  inline const std::array<std::pair<Directions, Floor>, 2>& get_openings(
      const TileNames name) const noexcept {
    return grid_info[static_cast<std::size_t>(name)].openings;
  }

  inline bool can_pawn_move(const TileNames from, const Directions dir,
                            const TileNames to) const noexcept {
    return (can_move_mask[static_cast<std::size_t>(from)]
                         [static_cast<std::size_t>(dir)] &
            (1u << static_cast<std::size_t>(to))) != 0;
  }

  inline std::uint8_t get_open_dir_count(const TileNames name) const noexcept {
    return open_dir_count[static_cast<std::size_t>(name)];
  }

  inline Directions get_open_dir(const TileNames name,
                                 const std::uint8_t idx) const noexcept {
    return open_dirs[static_cast<std::size_t>(name)][idx];
  }

  inline bool tile_can_exit(const TileNames name) const noexcept {
    return can_exit_goal[static_cast<std::size_t>(name)];
  }

 private:
  static constexpr std::size_t kNumTiles =
      static_cast<std::size_t>(TileNames::End);
  std::array<GridElement, kNumTiles> grid_info{};
  std::array<std::array<std::uint16_t, 4>, kNumTiles> can_move_mask{};
  std::array<std::array<Directions, 2>, kNumTiles> open_dirs{};
  std::array<std::uint8_t, kNumTiles> open_dir_count{};
  std::array<bool, kNumTiles> can_exit_goal{};
  TileTypes get_tiletype(TileNames name) {
    switch (name) {
      case TileNames::A:
      case TileNames::B:
        return TileTypes::L_Shape_Top;
      case TileNames::C:
        return TileTypes::Lane;
      case TileNames::D:
      case TileNames::E:
        return TileTypes::Stairs;
      case TileNames::F:
      case TileNames::G:
      case TileNames::H:
        return TileTypes::L_Shape_Bottom;
      case TileNames::Goal:
        return TileTypes::Goal;
      case TileNames::Water:
        return TileTypes::Water;
      default:
        assert(
            false &&
            std::format("wrong tile type: {}", static_cast<int>(name)).c_str());
        return TileTypes::Water;
    }
  }
  std::array<std::pair<Directions, Floor>, 2> generate_opens_stairs(
      int8_t orientation) {
    switch (orientation) {
      case 1:
        return {
            {{Directions::Up, Floor::Top}, {Directions::Down, Floor::Floor}}};
      case 2:
        return {{{Directions::Right, Floor::Top},
                 {Directions::Left, Floor::Floor}}};
      case 3:
        return {{{Directions::Left, Floor::Top},
                 {Directions::Right, Floor::Floor}}};
      case 4:
        return {
            {{Directions::Up, Floor::Floor}, {Directions::Down, Floor::Top}}};
      default:
        assert(0 &&
               std::format("invalid orientation: {}", orientation).c_str());
        return {};
    }
  }
  std::array<std::pair<Directions, Floor>, 2> generate_from_L(
      int8_t orientation, Floor tilefloor) {
    switch (orientation) {
      case 1:
        return {
            {{Directions::Right, tilefloor}, {Directions::Down, tilefloor}}};
      case 2:
        return {{{Directions::Left, tilefloor}, {Directions::Down, tilefloor}}};
      case 3:
        return {{{Directions::Right, tilefloor}, {Directions::Up, tilefloor}}};
      case 4:
        return {{{Directions::Left, tilefloor}, {Directions::Up, tilefloor}}};
      default:
        assert(0 &&
               std::format("invalid orientation: {}", orientation).c_str());
        return {};
    }
  }
};

/**
 * @brief A class for state
 * @paragraph
 * State is used to store the board tile positions in each state and the pawn's
 * position in that place. This unique for each state in the game.
 */
struct SuccessorList;

class State {
 public:
  std::array<TileNames, static_cast<int>(TileNames::End)> tiles;
  std::int8_t pawn_pos;
  std::int8_t water_pos;

  static State from_input(std::int8_t pawn_pos,
                          const input_tile_data_t& data) {
    State st;
    st.pawn_pos = pawn_pos;
    for (int i = 0; i < static_cast<int>(TileNames::End); i++) {
      if (TileNames::Water == static_cast<TileNames>(i)) {
        st.water_pos = data[i].first;
      }
      st.tiles[data[i].first] = static_cast<TileNames>(i);
    }
    return st;
  }

  inline std::uint64_t pack() const noexcept {
    std::uint64_t k = 0;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[1]));
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[2])) << 4;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[3])) << 8;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[4])) << 12;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[5])) << 16;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[6])) << 20;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[7])) << 24;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[8])) << 28;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(tiles[9])) << 32;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(pawn_pos)) << 36;
    k |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(water_pos)) << 40;
    return k;
  }

  inline bool is_goal() const noexcept { return (this->pawn_pos == 0); }

  inline bool operator==(const State& other) const noexcept {
    return this->pawn_pos == other.pawn_pos &&
           this->water_pos == other.water_pos &&
           this->tiles == other.tiles;
  }

  inline SuccessorList successors(const Board& board) const noexcept;

  inline int heuristic(const Board& b) const noexcept {
    if (this->pawn_pos == 0) return 0;

    // 1-indexed 3x3 grid Manhattan distance to Goal (pos 0, left of pos 1)
    static constexpr std::array<int, 10> kDistToGoal = {0, 1, 2, 3, 2,
                                                        3, 4, 3, 4, 5};
    // Manhattan distance from pos p (1..9) to pos 1
    static constexpr std::array<int, 10> kDistToPos1 = {0, 0, 1, 2, 1,
                                                        2, 3, 2, 3, 4};

    int cost = kDistToGoal[static_cast<std::size_t>(this->pawn_pos)];
    if (!b.tile_can_exit(this->tiles[1])) {
      int min_d = 99;
      for (std::size_t p = 2; p <= 9; ++p) {
        if (b.tile_can_exit(this->tiles[p])) {
          const int d = kDistToPos1[p];
          if (d < min_d) min_d = d;
        }
      }
      if (min_d < 99) {
        cost += min_d;
        if (this->tiles[1] != TileNames::Water) {
          cost += 1;  // disjoint slide to vacate position 1
        }
        if (this->pawn_pos == 1) {
          cost += 2;  // pawn must leave position 1 and return before exiting
        }
      }
    }
    return cost;
  }

  std::string get_action(const State& to) const {
    static std::string_view tilenames_to_char[] = {
        "Goal", "A", "B", "C", "D", "E", "F", "G", "H", "Water", "End"};

    if (this->pawn_pos != to.pawn_pos) {
      if (State::to_dir(this->pawn_pos, Directions::Up) == to.pawn_pos) {
        return "pawn: up";
      } else if (State::to_dir(this->pawn_pos, Directions::Down) ==
                 to.pawn_pos) {
        return "pawn: down";
      } else if (State::to_dir(this->pawn_pos, Directions::Left) ==
                 to.pawn_pos) {
        return "pawn: left";
      } else if (State::to_dir(this->pawn_pos, Directions::Right) ==
                 to.pawn_pos) {
        return "pawn: right";
      } else {
        std::cerr << "error: not reachable state in path\n";
        assert(false && "error: not reachable state in path\n");
        return "";
      }
    } else if (this->water_pos != to.water_pos) {
      if (State::to_dir(this->water_pos, Directions::Up) == to.water_pos) {
        return std::format("{}: down",
                           tilenames_to_char[static_cast<std::size_t>(
                               this->tiles[to.water_pos])]);
      } else if (State::to_dir(this->water_pos, Directions::Down) ==
                 to.water_pos) {
        return std::format("{}: up", tilenames_to_char[static_cast<std::size_t>(
                                         this->tiles[to.water_pos])]);
      } else if (State::to_dir(this->water_pos, Directions::Left) ==
                 to.water_pos) {
        return std::format("{}: right",
                           tilenames_to_char[static_cast<std::size_t>(
                               this->tiles[to.water_pos])]);
      } else if (State::to_dir(this->water_pos, Directions::Right) ==
                 to.water_pos) {
        return std::format("{}: left",
                           tilenames_to_char[static_cast<std::size_t>(
                               this->tiles[to.water_pos])]);
      } else {
        std::cerr << "error: not reachable state in path\n";
        assert(false && "error: not reachable state in path\n");
        return "";
      }
    } else {
      std::cerr << "repeating state\n";
      assert(false &&
             "error: same water and pawn pos in adjascent path states\n");
      return "";
    }
  }

 private:
  inline static int8_t to_dir(const int8_t before, const Directions dir) {
    static const std::array<std::array<int8_t, 4>, 10> adj = {
        //       top down left right
        {/* 0 */ {{-1, -1, -1, 1}},
         /* 1 */ {{-1, 4, 0, 2}},
         /* 2 */ {{-1, 5, 1, 3}},
         /* 3 */ {{-1, 6, 2, -1}},
         /* 4 */ {{1, 7, -1, 5}},
         /* 5 */ {{2, 8, 4, 6}},
         /* 6 */ {{3, 9, 5, -1}},
         /* 7 */ {{4, -1, -1, 8}},
         /* 8 */ {{5, -1, 7, 9}},
         /* 9 */ {{6, -1, 8, -1}}}};

    if (before < 0 || before > 9) return -1;
    return adj[before][static_cast<std::size_t>(dir)];
  }
};

struct SuccessorList {
  std::array<State, 6> items;
  std::uint8_t count = 0;

  inline void push_back(const State& s) noexcept { items[count++] = s; }
  inline const State* begin() const noexcept { return items.data(); }
  inline const State* end() const noexcept { return items.data() + count; }
  inline std::size_t size() const noexcept { return count; }
  inline bool empty() const noexcept { return count == 0; }
};

inline SuccessorList State::successors(const Board& board) const noexcept {
  SuccessorList result;

  const TileNames cur_tile = this->tiles[this->pawn_pos];
  const Floor cur_pawn_floor = board.get_floor(cur_tile);

  // pawn movements (at most 2)
  const std::uint8_t dir_count = board.get_open_dir_count(cur_tile);
  for (std::uint8_t i = 0; i < dir_count; ++i) {
    const Directions opendir = board.get_open_dir(cur_tile, i);
    const int8_t next_pawn_pos = to_dir(this->pawn_pos, opendir);
    if (next_pawn_pos == -1 || next_pawn_pos == this->water_pos) {
      continue;
    }
    if (board.can_pawn_move(cur_tile, opendir, this->tiles[next_pawn_pos])) {
      State next = *this;
      next.pawn_pos = next_pawn_pos;
      result.push_back(next);
    }
  }

  if (cur_pawn_floor == Floor::Top) {
    return result;
  }

  // tile movements (at most 4)
  static constexpr Directions dir_array[4] = {
      Directions::Up, Directions::Down, Directions::Left, Directions::Right};
  for (const Directions dir : dir_array) {
    const int8_t next_water_pos = to_dir(this->water_pos, dir);
    if (next_water_pos == -1 || next_water_pos == this->pawn_pos) {
      continue;
    }
    State next = *this;
    std::swap(next.tiles[water_pos], next.tiles[next_water_pos]);
    next.water_pos = next_water_pos;
    result.push_back(next);
  }
  return result;
}

/**
 * @brief extension of std::hash and std::equal_to for template specialization
 * to type State required for the generic A* implementation
 */
namespace std {
template <>
struct hash<State> {
  using is_avalanching = void;

  std::size_t operator()(const State& s) const noexcept {
    std::uint64_t x = s.pack();
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return static_cast<std::size_t>(x);
  }
};

template <>
struct equal_to<State> {
  bool operator()(State const& a, State const& b) const noexcept {
    return a.pawn_pos == b.pawn_pos && a.water_pos == b.water_pos &&
           a.tiles == b.tiles;
  }
};
}  // namespace std
