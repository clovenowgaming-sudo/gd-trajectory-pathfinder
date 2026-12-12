#include "panel.hpp"

#include "state.hpp"

using namespace geode::prelude;

namespace {

// Option ids, used as the menu item tag.
enum OptionId : int {
    kTrajOn = 1,
    kSpeed,
    kInterval,
    kPreview,
    kPathOn,
    kBudget,
    kRecord,
    kPlay,
};

constexpr float kSpeeds[] = {0.7f, 1.0f, 1.4f};
constexpr uint32_t kIntervals[] = {2u, 4u, 8u};
constexpr float kPreviews[] = {0.8f, 1.2f, 2.0f};
constexpr float kBudgets[] = {0.2f, 0.4f, 0.8f};

template <size_t N, class T>
size_t indexOf(const T (&arr)[N], T value) {
    for (size_t i = 0; i < N; ++i) {
        if (static_cast<float>(arr[i]) == static_cast<float>(value)) return i;
    }
    return 0;
}

CCMenuItemSpriteExtra* makeButton(const char* text, CCObject* target, SEL_MenuHandler cb, int tag, CCLabelBMFont** out) {
    auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
    label->setScale(0.42f);
    if (out) *out = label;
    auto* item = CCMenuItemSpriteExtra::create(label, target, cb);
    item->setTag(tag);
    return item;
}

}  // namespace

TjPanel* TjPanel::create() {
    auto* ret = new TjPanel();
    if (ret && ret->init(360.f, 230.f)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool TjPanel::init(float width, float height) {
    if (!Popup::init(width, height)) return false;

    setTitle("Trajectory & Pathfinder");
    const auto size = m_size;

    // Tab bar
    auto* tabs = CCMenu::create();
    tabs->setPosition(ccp(size.width * 0.5f, size.height - 52.f));
    const char* tabNames[3] = {"Trajectory", "Pathfinder", "Macro"};
    for (int i = 0; i < 3; ++i) {
        auto* item = makeButton(tabNames[i], this, menu_selector(TjPanel::onTab), i, nullptr);
        item->setPosition(ccp((i - 1) * 110.f, 0.f));
        tabs->addChild(item);
    }
    m_mainLayer->addChild(tabs);

    // Page 0: trajectory
    auto* p0 = CCMenu::create();
    p0->setPosition(ccp(size.width * 0.5f, size.height * 0.5f - 20.f));
    p0->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kTrajOn, &m_labels[0]));
    p0->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kSpeed, &m_labels[1]));
    p0->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kInterval, &m_labels[2]));
    p0->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kPreview, &m_labels[3]));
    p0->alignItemsVerticallyWithPadding(8.f);
    m_pages[0] = p0;

    // Page 1: pathfinder
    auto* p1 = CCMenu::create();
    p1->setPosition(ccp(size.width * 0.5f, size.height * 0.5f - 20.f));
    p1->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kPathOn, &m_labels[4]));
    p1->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kBudget, &m_labels[5]));
    p1->alignItemsVerticallyWithPadding(8.f);
    m_pages[1] = p1;

    // Page 2: macro
    auto* p2 = CCMenu::create();
    p2->setPosition(ccp(size.width * 0.5f, size.height * 0.5f - 20.f));
    p2->addChild(makeButton("", this, menu_selector(TjPanel::onOption), kRecord, &m_labels[6]));
    p2->addChild(makeButton("Putar macro level ini", this, menu_selector(TjPanel::onOption), kPlay, nullptr));
    p2->alignItemsVerticallyWithPadding(8.f);
    m_pages[2] = p2;

    for (auto* page : m_pages) m_mainLayer->addChild(page);
    onTab(nullptr);
    refresh();
    return true;
}

void TjPanel::onTab(CCObject* sender) {
    const int active = sender ? static_cast<CCNode*>(sender)->getTag() : 0;
    for (int i = 0; i < 3; ++i) {
        if (m_pages[i]) m_pages[i]->setVisible(i == active);
    }
}

void TjPanel::onOption(CCObject* sender) {
    auto& s = tjmod::global().settings;
    switch (static_cast<CCNode*>(sender)->getTag()) {
        case kTrajOn:
            s.trajectory = !s.trajectory;
            break;
        case kSpeed:
            s.speedMul = kSpeeds[(indexOf(kSpeeds, static_cast<float>(s.speedMul)) + 1) % 3];
            break;
        case kInterval:
            s.interval = kIntervals[(indexOf(kIntervals, s.interval) + 1) % 3];
            break;
        case kPreview:
            s.previewSeconds = kPreviews[(indexOf(kPreviews, static_cast<float>(s.previewSeconds)) + 1) % 3];
            break;
        case kPathOn:
            s.pathfinder = !s.pathfinder;
            break;
        case kBudget:
            s.budgetMs = kBudgets[(indexOf(kBudgets, static_cast<float>(s.budgetMs)) + 1) % 3];
            break;
        case kRecord:
            s.recordMacro = !s.recordMacro;
            break;
        case kPlay:
            // Playback starts on the next level init (see TjPlayLayer::init).
            tjmod::global().playRequested = true;
            Notification::create("Macro diputar saat level dibuka ulang", NotificationIcon::Info)->show();
            break;
        default:
            return;
    }
    tjmod::saveSettings();
    refresh();
}

void TjPanel::refresh() {
    const auto& s = tjmod::global().settings;
    auto text = [](const char* label, bool on) { return std::string(label) + (on ? ": ON" : ": OFF"); };

    m_labels[0]->setString(text("Trajectory", s.trajectory).c_str());
    m_labels[1]->setString(("Speed x" + std::to_string(s.speedMul).substr(0, 3)).c_str());
    m_labels[2]->setString(("Redraw tiap " + std::to_string(s.interval) + " frame").c_str());
    m_labels[3]->setString(("Preview " + std::to_string(s.previewSeconds).substr(0, 3) + " s").c_str());
    m_labels[4]->setString(text("Pathfinder", s.pathfinder).c_str());
    m_labels[5]->setString(("Budget " + std::to_string(s.budgetMs).substr(0, 3) + " ms/frame").c_str());
    m_labels[6]->setString(text("Rekam macro", s.recordMacro).c_str());
}
