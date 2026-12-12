// Core cube physics + level geometry. No Geode dependency, so it can be unit tested anywhere.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace tj {

struct Vec2 {
    double x = 0.0;
    double y = 0.0;
};

struct Box {
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
    [[nodiscard]] bool overlaps(const Box& o) const {
        return x0 < o.x1 && x1 > o.x0 && y0 < o.y1 && y1 > o.y0;
    }
};

struct Obstacle {
    Box box;
    bool deadly = false;  // spikes / saws. Non-deadly = solid (block or platform).
};

// Units: pixels and seconds. Values are GD's per-frame cube constants at 60 fps, converted to per second.
// They are estimates. If the preview arc drifts from the real arc, tune them in the settings.
struct PhysicsConfig {
    double tickRate = 240.0;   // GD physics ticks per second
    double speedX = 311.58;    // px/s at 1x speed
    double gravity = 3450.0;   // px/s^2
    double jumpVel = 670.8;    // px/s, applied when jump is pressed on the ground
    double halfSize = 9.0;     // half of the cube hitbox
    double floorY = -1.0e9;    // no implicit floor, level blocks define the ground
};

struct CubeState {
    double x = 0.0;
    double y = 0.0;   // center of the cube
    double vy = 0.0;
    bool onGround = true;
    bool dead = false;
};

class LevelGeometry {
public:
    void clear() {
        m_obstacles.clear();
        m_maxWidth = 0.0;
    }

    void add(const Obstacle& o) {
        m_obstacles.push_back(o);
        m_maxWidth = std::max(m_maxWidth, o.box.x1 - o.box.x0);
    }

    // Must be called after the last add(). Sorts obstacles by left edge for fast range queries.
    void finalize() {
        std::sort(m_obstacles.begin(), m_obstacles.end(),
                  [](const Obstacle& a, const Obstacle& b) { return a.box.x0 < b.box.x0; });
    }

    [[nodiscard]] size_t size() const { return m_obstacles.size(); }

    // Calls fn(const Obstacle&) for every obstacle whose x range may overlap [x0, x1].
    template <class F>
    void forEachNear(double x0, double x1, F&& fn) const {
        auto it = std::lower_bound(m_obstacles.begin(), m_obstacles.end(), x0 - m_maxWidth,
                                   [](const Obstacle& o, double v) { return o.box.x0 < v; });
        for (; it != m_obstacles.end() && it->box.x0 <= x1; ++it) {
            if (it->box.x1 >= x0) fn(*it);
        }
    }

private:
    std::vector<Obstacle> m_obstacles;
    double m_maxWidth = 0.0;
};

// Advances the cube by one physics tick. `press` = jump input is down this tick.
void stepCube(CubeState& s, const PhysicsConfig& cfg, const LevelGeometry& geo, bool press);

struct Trace {
    std::vector<Vec2> points;  // sampled cube centers, starts at the start state
    bool died = false;
    uint32_t ticks = 0;
};

// Simulates forward. clickTicks = sorted tick offsets (0 = first tick) where jump is pressed.
Trace simulateTrace(CubeState start, const PhysicsConfig& cfg, const LevelGeometry& geo,
                    const std::vector<uint32_t>& clickTicks, uint32_t maxTicks, uint32_t sampleEvery);

}  // namespace tj
