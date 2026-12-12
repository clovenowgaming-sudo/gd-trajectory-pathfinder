#include "state.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace tjmod {

Global& global() {
    static Global g;
    return g;
}

void loadSettings() {
    auto* mod = Mod::get();
    auto& s = global().settings;
    s.enabled = mod->getSavedValue<bool>("enabled", true);
    s.trajectory = mod->getSavedValue<bool>("trajectory", true);
    s.pathfinder = mod->getSavedValue<bool>("pathfinder", true);
    s.recordMacro = mod->getSavedValue<bool>("recordMacro", false);
    s.speedMul = mod->getSavedValue<double>("speedMul", 1.0);
    s.interval = mod->getSavedValue<uint32_t>("interval", 4u);
    s.budgetMs = mod->getSavedValue<double>("budgetMs", 0.4);
    s.previewSeconds = mod->getSavedValue<double>("previewSeconds", 1.2);
}

void saveSettings() {
    auto* mod = Mod::get();
    const auto& s = global().settings;
    mod->setSavedValue<bool>("enabled", s.enabled);
    mod->setSavedValue<bool>("trajectory", s.trajectory);
    mod->setSavedValue<bool>("pathfinder", s.pathfinder);
    mod->setSavedValue<bool>("recordMacro", s.recordMacro);
    mod->setSavedValue<double>("speedMul", s.speedMul);
    mod->setSavedValue<uint32_t>("interval", s.interval);
    mod->setSavedValue<double>("budgetMs", s.budgetMs);
    mod->setSavedValue<double>("previewSeconds", s.previewSeconds);
}

std::string macroFileName(uint32_t levelId) {
    return "macro_" + std::to_string(levelId) + ".gdr2";
}

}  // namespace tjmod
