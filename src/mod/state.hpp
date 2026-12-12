// Shared mod state. Kept tiny so both the hooks and the panel can read it.
#pragma once

#include <cstdint>
#include <string>

#include "core/macro.hpp"

namespace tjmod {

struct Settings {
    bool enabled = true;        // master switch (pause button)
    bool trajectory = true;     // show predicted arc
    bool pathfinder = true;     // search for a surviving click schedule
    bool recordMacro = false;   // record inputs + deaths while playing
    double speedMul = 1.0;      // level speed multiplier used by the preview
    uint32_t interval = 4;      // redraw every N frames (low-end friendly)
    double budgetMs = 0.4;      // max CPU time per frame for pathfinding
    double previewSeconds = 1.2;
};

struct Global {
    Settings settings;
    bool inPlayLayer = false;
    bool recording = false;          // macro record on (only while in a level)
    bool playing = false;            // macro playback active
    bool playRequested = false;      // set by the panel, consumed on the next level init
    bool continueRequested = false;  // "LANJUT": switch playback to recording at the current tick
    uint32_t levelId = 0;
    std::string levelName;
    tj::MacroRecorder recorder;
    tj::MacroPlayer player;
};

Global& global();

// Persist and restore settings with Mod::getSavedValue / setSavedValue.
void loadSettings();
void saveSettings();

// Per-level macro file. Lives in the mod save dir, one file per level id.
std::string macroFileName(uint32_t levelId);

}  // namespace tjmod
