#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

// Tabbed popup: Trajectory | Pathfinder | Macro. Opened from the pause menu.
// Geode 6.1: geode::Popup is a non-template FLAlertLayer. Its init(width, height) is protected,
// and m_mainLayer / m_size come from the base class.
class TjPanel : public geode::Popup {
protected:
    bool init(float width, float height);

    void onTab(cocos2d::CCObject* sender);
    void onOption(cocos2d::CCObject* sender);
    void refresh();

    cocos2d::CCNode* m_pages[3] = {nullptr, nullptr, nullptr};
    cocos2d::CCLabelBMFont* m_labels[7] = {};

public:
    static TjPanel* create();
};
