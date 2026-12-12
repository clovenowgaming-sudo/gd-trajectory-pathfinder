// Resumable DFS pathfinder for the cube. Work is split into small expansion budgets
// so it can run a little every frame instead of freezing the game.
#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

#include "physics.hpp"

namespace tj {

struct SearchConfig {
    double lookaheadX = 600.0;    // how far ahead (px) the path must survive
    uint32_t decisionStride = 4;  // ticks between decisions (4 ticks = 60 decisions/s)
    uint32_t maxExpansions = 200000;  // hard cap so a hopeless search always ends
};

enum class SearchStatus { Running, Found, NotFound };

class PathSearch {
public:
    PathSearch(CubeState start, PhysicsConfig cfg, const LevelGeometry& geo, SearchConfig sc);

    // Does up to `maxExpansions` child simulations, then returns. Call again to resume.
    SearchStatus run(uint32_t maxExpansions);

    // Valid when Found: tick offsets (from the start state) where jump is pressed.
    [[nodiscard]] const std::vector<uint32_t>& clickTicks() const { return m_clicks; }
    [[nodiscard]] uint32_t expansions() const { return m_expansions; }
    [[nodiscard]] double progress() const;  // 0..1, rough, for UI
    [[nodiscard]] const CubeState& startState() const { return m_start; }

private:
    struct Frame {
        CubeState state;
        uint32_t depth;
        uint8_t nextChild;  // 0 = no click, 1 = click, 2 = exhausted
    };

    static uint64_t keyOf(uint32_t depth, const CubeState& s);

    CubeState m_start;
    PhysicsConfig m_cfg;
    const LevelGeometry& m_geo;
    SearchConfig m_sc;
    uint32_t m_goalDepth = 0;
    uint32_t m_expansions = 0;
    uint32_t m_bestDepth = 0;
    SearchStatus m_status = SearchStatus::Running;
    std::vector<Frame> m_stack;
    std::vector<uint8_t> m_decisions;
    std::vector<uint32_t> m_clicks;
    std::unordered_set<uint64_t> m_visited;
};

}  // namespace tj
