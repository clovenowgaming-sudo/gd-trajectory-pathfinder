#include "physics.hpp"

namespace tj {

namespace {
constexpr double kEps = 1e-6;
}

void stepCube(CubeState& s, const PhysicsConfig& c, const LevelGeometry& geo, bool press) {
    if (s.dead) return;

    const double dt = 1.0 / c.tickRate;
    const double h = c.halfSize;

    // Jump only from the ground, same as the cube in GD.
    if (press && s.onGround) {
        s.vy = c.jumpVel;
        s.onGround = false;
    }

    const double prevBottom = s.y - h;
    s.vy -= c.gravity * dt;
    s.y += s.vy * dt;
    s.x += c.speedX * dt;

    // Floor plane (optional, default is far below the level).
    bool landed = false;
    double landY = -1.0e18;
    if (s.vy <= 0.0 && s.y - h <= c.floorY) {
        landed = true;
        landY = c.floorY;
    }

    const double left = s.x - h;
    const double right = s.x + h;
    const double bottom = s.y - h;
    const double top = s.y + h;
    const Box box{left, bottom, right, top};

    // Solids: land on top if we were above them, otherwise we hit a side or the underside and die.
    geo.forEachNear(left, right, [&](const Obstacle& o) {
        if (s.dead || !o.box.overlaps(box)) return;
        if (o.deadly) {
            s.dead = true;
            return;
        }
        if (s.vy <= 0.0 && prevBottom >= o.box.y1 - kEps) {
            if (!landed || o.box.y1 > landY) landY = o.box.y1;
            landed = true;
        } else {
            s.dead = true;
        }
    });
    if (s.dead) return;

    if (landed) {
        s.y = landY + h;
        s.vy = 0.0;
        s.onGround = true;
    } else {
        s.onGround = false;
    }

    // Hazards are checked again against the final (possibly landed) position.
    const Box finalBox{s.x - h, s.y - h, s.x + h, s.y + h};
    geo.forEachNear(finalBox.x0, finalBox.x1, [&](const Obstacle& o) {
        if (!s.dead && o.deadly && o.box.overlaps(finalBox)) s.dead = true;
    });
}

Trace simulateTrace(CubeState start, const PhysicsConfig& cfg, const LevelGeometry& geo,
                    const std::vector<uint32_t>& clickTicks, uint32_t maxTicks, uint32_t sampleEvery) {
    Trace out;
    if (sampleEvery == 0) sampleEvery = 1;
    out.points.reserve(maxTicks / sampleEvery + 2);
    out.points.push_back({start.x, start.y});

    CubeState s = start;
    size_t nextClick = 0;
    for (uint32_t t = 0; t < maxTicks && !s.dead; ++t) {
        bool press = false;
        while (nextClick < clickTicks.size() && clickTicks[nextClick] < t) ++nextClick;
        if (nextClick < clickTicks.size() && clickTicks[nextClick] == t) {
            press = true;
            ++nextClick;
        }
        stepCube(s, cfg, geo, press);
        out.ticks = t + 1;
        if ((t + 1) % sampleEvery == 0 || s.dead) out.points.push_back({s.x, s.y});
    }
    out.died = s.dead;
    return out;
}

}  // namespace tj
