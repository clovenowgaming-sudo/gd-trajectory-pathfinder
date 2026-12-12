// Macro record/playback on top of GDReplayFormat (GDR2). Header only, no Geode dependency.
// Deaths are stored as GDR death frames, so a replay shows where each attempt died.
#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "gdr/gdr.hpp"

namespace tj {

struct MacroReplay : gdr::Replay<MacroReplay, gdr::Input<>> {
    MacroReplay() : Replay("Trajectory", 1) {}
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

    void onInput(uint64_t tick, uint8_t button, bool player2, bool down) {
        if (!m_active) return;
        m_replay.inputs.emplace_back(tick, button, player2, down);
    }

    void onDeath(uint64_t tick) {
        if (!m_active) return;
        m_replay.deaths.push_back(tick);
    }

    // A reset to `tick` (retry from start or from a checkpoint) drops every input at or after that tick.
    // Death markers are kept, because those attempts really happened.
    void onReset(uint64_t tick) {
        if (!m_active) return;
        std::erase_if(m_replay.inputs, [tick](const gdr::Input<>& i) { return i.frame >= tick; });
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
                                                      [](const gdr::Input<>& i, uint64_t t) { return i.frame < t; }) -
                                     in.begin());
    }

    // Calls fn(const gdr::Input<>&) for each input due at or before `tick`, exactly once.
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
