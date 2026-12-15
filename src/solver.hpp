#pragma once

#include <algorithm>
#include <ankerl/unordered_dense.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <ranges>
#include <type_traits>
#include <vector>

/**
 * Concepts for Successor Function type for A*
 */
template <typename F, typename StateType>
concept SuccessorFunc = requires(F f, const StateType& s) {
  requires std::ranges::input_range<decltype(f(s))>;
  requires std::same_as<std::ranges::range_value_t<decltype(f(s))>, StateType>;
};

/**
 * Concepts for GoalTest Function type for A*
 */
template <typename F, typename StateType>
concept GoalTestFunc = requires(F f, const StateType& s) {
  { f(s) } -> std::same_as<bool>;
};

/**
 * Concepts for Heuristic Function type for A*
 */
template <typename F, typename StateType>
concept HeuristicFunc = requires(F f, const StateType& s) {
  { f(s) } -> std::convertible_to<int>;
};

/**
 * Concepts for Cost Function type for A*
 */
template <typename F, typename StateType>
concept CostFunc = requires(F f, const StateType& a, const StateType& b) {
  { f(a, b) } -> std::convertible_to<int>;
};

/**
 * Concepts for copyability of state needed for A*
 */
template <typename StateType>
concept AStarState = std::copyable<StateType>;

/**
 * @brief Generic A* (A-star) pathfinding algorithm.
 *
 * Uses a single contiguous `ankerl::unordered_dense::map` (storing each visited
 * state once alongside its g-score and parent index) and a bucket queue
 * (Dial's algorithm) for O(1) amortized open-set operations on integer f-costs.
 */
template <AStarState StateType, SuccessorFunc<StateType> Succ,
          GoalTestFunc<StateType> Goal, HeuristicFunc<StateType> Heur,
          CostFunc<StateType> Cost, typename Hash = std::hash<StateType>,
          typename Eq = std::equal_to<StateType>>
std::optional<std::vector<StateType>> astar(const StateType& start,
                                            Succ&& get_successors,
                                            Goal&& is_goal, Heur&& heuristic,
                                            Cost&& cost_between,
                                            Hash hash = Hash{}, Eq eq = Eq{}) {
  if (is_goal(start)) return std::vector<StateType>{start};

  constexpr std::uint32_t kNoParent = std::numeric_limits<std::uint32_t>::max();

  struct NodeMeta {
    int g;
    std::uint32_t parent;
  };

  // Single dense hash map: elements are stored contiguously in `values()`,
  // and without erase(), insertion indices remain stable across rehashes.
  ankerl::unordered_dense::map<StateType, NodeMeta, Hash, Eq> visited(
      1024, hash, eq);

  struct OpenEntry {
    int g;
    std::uint32_t id;
  };

  // Bucket queue indexed by f-score (O(1) amortized push/pop, LIFO tie-breaking)
  std::vector<std::vector<OpenEntry>> buckets(128);
  std::size_t open_count = 0;
  std::size_t min_f = 0;

  auto push_open = [&](int f, int g, std::uint32_t id) {
    const std::size_t idx = (f > 0) ? static_cast<std::size_t>(f) : 0;
    if (idx >= buckets.size()) {
      buckets.resize(idx + 32);
    }
    buckets[idx].push_back(OpenEntry{g, id});
    if (open_count == 0 || idx < min_f) {
      min_f = idx;
    }
    ++open_count;
  };

  visited.emplace(start, NodeMeta{0, kNoParent});
  push_open(heuristic(start), 0, 0);

  while (open_count > 0) {
    while (buckets[min_f].empty()) {
      ++min_f;
    }
    const OpenEntry top = buckets[min_f].back();
    buckets[min_f].pop_back();
    --open_count;

    const auto& cur_kv = visited.values()[top.id];
    if (top.g > cur_kv.second.g) continue;

    // Copy state before expanding (insertions into `visited` may reallocate)
    const StateType current = cur_kv.first;
    const int g_current = top.g;

    if (is_goal(current)) {
      std::vector<StateType> path;
      std::uint32_t idx = top.id;
      while (idx != kNoParent) {
        const auto& kv = visited.values()[idx];
        path.push_back(kv.first);
        idx = kv.second.parent;
      }
      std::reverse(path.begin(), path.end());
      return path;
    }

    for (const StateType& nb : get_successors(current)) {
      const int tentative_g = g_current + cost_between(current, nb);
      auto [it, inserted] =
          visited.try_emplace(nb, NodeMeta{tentative_g, top.id});
      if (inserted) {
        const auto nb_id = static_cast<std::uint32_t>(it - visited.begin());
        const int nb_f = tentative_g + heuristic(nb);
        push_open(nb_f, tentative_g, nb_id);
      } else if (tentative_g < it->second.g) {
        it->second.g = tentative_g;
        it->second.parent = top.id;
        const auto nb_id = static_cast<std::uint32_t>(it - visited.begin());
        const int nb_f = tentative_g + heuristic(nb);
        push_open(nb_f, tentative_g, nb_id);
      }
    }
  }

  return std::nullopt;  // No path
}
