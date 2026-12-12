#include "pathfinder.hpp"

#include <cmath>

namespace tj {

PathSearch::PathSearch(CubeState start, PhysicsConfig cfg, const LevelGeometry& geo, SearchConfig sc)
    : m_start(start), m_cfg(cfg), m_geo(geo), m_sc(sc) {
    const double px_per_decision = m_cfg.speedX * m_sc.decisionStride / m_cfg.tickRate;
    m_goalDepth = px_per_decision > 0.0
                      ? static_cast<uint32_t>(std::ceil(m_sc.lookaheadX / px_per_decision))
                      : 1u;
    if (m_goalDepth == 0) m_goalDepth = 1;
    m_decisions.assign(m_goalDepth, 0);

    if (start.dead) {
        m_status = SearchStatus::NotFound;
        return;
    }
    m_stack.push_back(Frame{start, 0, 0});
    m_visited.insert(keyOf(0, start));
}

uint64_t PathSearch::keyOf(uint32_t depth, const CubeState& s) {
    // Quantize: 0.5 px on y, 2 px/s on vy. Close states are merged, which is what keeps the DFS finite.
    const auto qy = static_cast<int64_t>(std::llround(s.y * 2.0));
    const auto qv = static_cast<int64_t>(std::llround(s.vy / 2.0));
    uint64_t k = static_cast<uint64_t>(depth) * 0x9E3779B97F4A7C15ull;
    k ^= static_cast<uint64_t>(qy) * 0xC2B2AE3D27D4EB4Full;
    k ^= static_cast<uint64_t>(qv) * 0x165667B19E3779F9ull;
    k ^= s.onGround ? 0x27D4EB2F165667C5ull : 0ull;
    return k;
}

double PathSearch::progress() const {
    return m_goalDepth == 0 ? 1.0 : std::min(1.0, static_cast<double>(m_bestDepth) / m_goalDepth);
}

SearchStatus PathSearch::run(uint32_t maxExpansions) {
    if (m_status != SearchStatus::Running) return m_status;

    uint32_t budget = maxExpansions;
    while (!m_stack.empty()) {
        if (m_expansions >= m_sc.maxExpansions) {
            m_status = SearchStatus::NotFound;
            return m_status;
        }
        if (budget == 0) return SearchStatus::Running;

        const size_t top = m_stack.size() - 1;
        if (m_stack[top].depth == m_goalDepth) {
            // Goal reached. Build the click list from the decisions on the current stack.
            m_clicks.clear();
            for (uint32_t d = 0; d < m_goalDepth; ++d) {
                if (m_decisions[d]) m_clicks.push_back(d * m_sc.decisionStride);
            }
            m_status = SearchStatus::Found;
            return m_status;
        }
        if (m_stack[top].nextChild >= 2) {
            m_stack.pop_back();
            continue;
        }

        const uint8_t child = m_stack[top].nextChild++;
        const bool click = child == 1;
        const uint32_t depth = m_stack[top].depth;

        CubeState s = m_stack[top].state;
        for (uint32_t t = 0; t < m_sc.decisionStride && !s.dead; ++t) {
            stepCube(s, m_cfg, m_geo, click && t == 0);
        }
        ++m_expansions;
        --budget;

        if (s.dead) continue;
        if (!m_visited.insert(keyOf(depth + 1, s)).second) continue;

        m_decisions[depth] = click ? 1 : 0;
        m_bestDepth = std::max(m_bestDepth, depth + 1);
        m_stack.push_back(Frame{s, depth + 1, 0});
    }

    m_status = SearchStatus::NotFound;
    return m_status;
}

}  // namespace tj
