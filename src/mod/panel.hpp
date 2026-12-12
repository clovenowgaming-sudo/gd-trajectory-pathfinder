#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

// Tabbed popup: Trajectory | Pathfinder | Macro. Opened from the pause menu.
class TjPanel : public geode::Popup<> {
protected:
    bool setup() override;

    void onTab(CCObject* sender);
    void onOption(CCObject* sender);
    void refresh();

    CCNode* m_pages[3] = {nullptr, nullptr, nullptr};
    CCLabelBMFont* m_labels[7] = {};

public:
    static TjPanel* create();
};
