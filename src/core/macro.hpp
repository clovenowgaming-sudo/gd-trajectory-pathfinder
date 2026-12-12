// Macro record/playback on top of GDReplayFormat (GDR2). Header only, no Geode dependency.
//
// Each input stores the player's position, rotation and y-velocity at the moment it happened
// (GDR's PhysicsInput extension). That is the same idea as uvBot's accuracy fix: playback
// restores the player state before each input, so small float drift does not accumulate.
// Deaths are stored as GDR death frames.
#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "gdr/gdr.hpp"
#include "gdr/physics_extension.hpp"

namespace tj {

using MacroInput = PhysicsInput;  // frame, button, player2, down + xPosition, yPosition, rotation, xVelocity, yVelocity

struct PlayerSnapshot {
    float x = 0.0f;
    float y = 0.0f;
    float rotation = 0.0f;
    double yVelocity = 0.0;
};

struct MacroReplay : gdr::Replay<MacroReplay, MacroInput> {
    MacroReplay() : Replay("Trajectory", 1) {}
    bool shouldParseExtension() const override { return true; }
};

class MacroRecorder {
public:
    void begin(int gameVersion, uint32_t levelId, const std::string& levelName) {
        m_replay = MacroReplay();
        m_replay.gameVersion = gameVersion;
        m_replay.levelInfo.id = levelId;
        m_replay.levelInfo.name = levelName;
        m_replay.framerate = 240.0;  // GD physics ticks per second
        m_replay.seed = 0;           // keep non-negative, negative ints do not round-trip in GDR
        m_active = true;
    }

    void stop() { m_active = false; }
    [[nodiscard]] bool active() const { return m_active; }

    void onInput(uint64_t tick, uint8_t button, bool player2, bool down, const PlayerSnapshot& s = {}) {
        if (!m_active) return;
        m_replay.inputs.emplace_back(tick, button, player2, down, s.x, s.y, s.rotation, 0.0, s.yVelocity);
    }

    void onDeath(uint64_t tick) {
        if (!m_active) return;
        m_replay.deaths.push_back(tick);
    }

    // A reset to `tick` (retry from start or from a checkpoint) drops every input at or after that tick.
    // Death markers are kept, because those attempts really happened.
    void onReset(uint64_t tick) {
        if (!m_active) return;
        std::erase_if(m_replay.inputs, [tick](const MacroInput& i) { return i.frame >= tick; });
    }

    // "Lanjut rekam": take the macro, keep everything up to and including `tick`, and record from there.
    // Used while playback is running: the game state at `tick` already matches the kept inputs.
    void continueFrom(const MacroReplay& src, uint64_t tick) {
        m_replay = src;
        std::erase_if(m_replay.inputs, [tick](const MacroInput& i) { return i.frame > tick; });
        std::erase_if(m_replay.deaths, [tick](uint64_t d) { return d > tick; });
        m_active = true;
    }

    [[nodiscard]] const MacroReplay& replay() const { return m_replay; }
    [[nodiscard]] size_t deathCount() const { return m_replay.deaths.size(); }

    // Sorts the data (GDR needs sorted frames) and writes a .gdr2 file.
    bool save(const std::filesystem::path& path) {
        std::sort(m_replay.deaths.begin(), m_replay.deaths.end());
        m_replay.sortInputs();
        auto res = m_replay.exportData(path);
        return res.isOk();
    }

private:
    MacroReplay m_replay;
    bool m_active = false;
};

class MacroPlayer {
public:
    // Returns an error string on failure, or empty on success.
    std::string load(const std::filesystem::path& path) {
        auto res = MacroReplay::importData(path);
        if (res.isErr()) return res.unwrapErr();
        m_replay = std::move(res.unwrap());
        std::sort(m_replay.deaths.begin(), m_replay.deaths.end());
        m_replay.sortInputs();
        m_next = 0;
        m_loaded = true;
        return {};
    }

    [[nodiscard]] bool loaded() const { return m_loaded; }
    [[nodiscard]] const MacroReplay& replay() const { return m_replay; }

    void resetTo(uint64_t tick) {
        const auto& in = m_replay.inputs;
        m_next = static_cast<size_t>(std::lower_bound(in.begin(), in.end(), tick,
                                                      [](const MacroInput& i, uint64_t t) { return i.frame < t; }) -
                                     in.begin());
    }

    // Calls fn(const MacroInput&) for each input due at or before `tick`, exactly once.
    template <class F>
    void drain(uint64_t tick, F&& fn) {
        const auto& in = m_replay.inputs;
        while (m_next < in.size() && in[m_next].frame <= tick) {
            fn(in[m_next]);
            ++m_next;
        }
    }

private:
    MacroReplay m_replay;
    size_t m_next = 0;
    bool m_loaded = false;
};

}  // namespace tj
