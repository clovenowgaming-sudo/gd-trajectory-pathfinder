// Compile-only stubs for Geode / cocos2d / GD types used by the mod glue. Not real behaviour.
#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <type_traits>

#define GEODE_COMP_GD_VERSION 22091
#define CC_SAFE_DELETE(p) do { delete (p); (p) = nullptr; } while (0)
#define menu_selector(f) (static_cast<void (cocos2d_stub::CCObject::*)(cocos2d_stub::CCObject*)>(reinterpret_cast<void (cocos2d_stub::CCObject::*)(cocos2d_stub::CCObject*)>(&f)))

namespace cocos2d_stub {
struct CCObject { virtual ~CCObject() = default; void autorelease() {} };
struct CCPoint { float x = 0, y = 0; };
struct CCSize { float width = 0, height = 0; };
struct ccColor3B { unsigned char r = 0, g = 0, b = 0; };
struct ccColor4F { float r = 0, g = 0, b = 0, a = 0; };
inline CCPoint ccp(float x, float y) { return {x, y}; }
inline ccColor4F ccc4f(float r, float g, float b, float a) { return {r, g, b, a}; }
inline ccColor3B ccc3(unsigned char r, unsigned char g, unsigned char b) { return {r, g, b}; }
using SEL_MenuHandler = void (CCObject::*)(CCObject*);

struct CCNode : CCObject {
    int m_tag = 0; bool m_visible = true; float m_x = 0, m_y = 0; float m_sx = 1, m_sy = 1;
    static CCNode* create() { return new CCNode(); }
    int getTag() const { return m_tag; }
    void setTag(int t) { m_tag = t; }
    void setVisible(bool v) { m_visible = v; }
    void setPosition(CCPoint p) { m_x = p.x; m_y = p.y; }
    void setPositionY(float y) { m_y = y; }
    float getPositionX() const { return m_x; }
    float getPositionY() const { return m_y; }
    void setScale(float s) { m_sx = m_sy = s; }
    float getScaleX() const { return m_sx; }
    float getScaleY() const { return m_sy; }
    CCSize getContentSize() const { return {}; }
    void addChild(CCNode*, int = 0) {}
    void setColor(ccColor3B) {}
    virtual ~CCNode() = default;
};
struct CCLabelBMFont : CCNode {
    static CCLabelBMFont* create(const char*, const char*) { return new CCLabelBMFont(); }
    void setString(const char*, bool = true) {}
};
struct CCMenuItemSpriteExtra : CCNode {
    static CCMenuItemSpriteExtra* create(CCNode*, CCObject*, SEL_MenuHandler) { return new CCMenuItemSpriteExtra(); }
};
struct CCMenu : CCNode {
    static CCMenu* create() { return new CCMenu(); }
    void alignItemsVerticallyWithPadding(float) {}
};
struct CCDrawNode : CCNode {
    static CCDrawNode* create() { return new CCDrawNode(); }
    void clear() {}
    void drawSegment(CCPoint, CCPoint, float, ccColor4F) {}
    void drawDot(CCPoint, float, ccColor4F) {}
};
struct CCArray : CCObject { unsigned count() const { return 0; } };
template <class T> struct CCArrayExt {
    explicit CCArrayExt(CCArray*) {}
    struct It { T operator*() const { return nullptr; } It& operator++() { return *this; } bool operator!=(const It&) const { return false; } };
    It begin() const { return {}; }
    It end() const { return {}; }
};
struct CCDirector { static CCDirector* sharedDirector() { static CCDirector d; return &d; } CCSize getWinSize() const { return {}; } };
}  // namespace cocos2d_stub

namespace geode {
namespace prelude {
using namespace cocos2d_stub;
enum class NotificationIcon { Error, Warning, Info };
struct Notification : CCObject {
    static Notification* create(std::string, NotificationIcon) { return new Notification(); }
    void show() {}
};
struct Mod {
    static Mod* get() { static Mod m; return &m; }
    std::filesystem::path getSaveDir() const { return "."; }
    template <class T> T getSavedValue(const std::string&, T def) const { return def; }
    template <class T> void setSavedValue(const std::string&, T) {}
};
}  // namespace prelude
template <class... T> struct Popup : cocos2d_stub::CCNode {
    cocos2d_stub::CCNode* m_mainLayer = new cocos2d_stub::CCNode();
    bool initAnchored(float, float) { return true; }
    void setTitle(std::string) {}
    void show() {}
    virtual bool setup() = 0;
};
}  // namespace geode
namespace geode::prelude { using geode::Popup; }

// Field<T> stand-in for GD's Field members
template <class T> struct Field { T v{}; T value() const { return v; } };

// ----- GD classes -----
enum class GameObjectType { Solid, Hazard, Decoration };
struct GameObject : cocos2d_stub::CCNode { GameObjectType m_objectType = GameObjectType::Decoration; };
struct PlayerObject : cocos2d_stub::CCNode { double m_yVelocity = 0; bool m_isOnGround = true; };
struct GJGameLevel : cocos2d_stub::CCObject { Field<int> m_levelID; std::string m_levelName; };
struct GJBaseGameLayer : cocos2d_stub::CCNode {
    cocos2d_stub::CCArray* m_objects = nullptr;
    cocos2d_stub::CCNode* m_objectLayer = nullptr;
    PlayerObject* m_player1 = nullptr;
    struct GameState { unsigned int m_currentProgress = 0; } m_gameState;
    virtual void handleButton(bool, int, bool) {}
    virtual void processCommands(float, bool, bool) {}
};
struct PlayLayer : GJBaseGameLayer {
    virtual bool init(GJGameLevel*, bool, bool) { return true; }
    virtual void update(float) {}
    virtual void resetLevel() {}
    virtual void destroyPlayer(PlayerObject*, GameObject*) {}
    virtual void levelComplete() {}
    virtual void onExit() {}
};
struct PauseLayer : cocos2d_stub::CCNode { virtual void customSetup() {} };

// Geode's $modify: class $modify(Name, Base) { ... } becomes Name : public Base plus an m_fields member.
template <class Derived> struct StubFieldsHolder {
    auto operator->() {
        static std::unique_ptr<typename Derived::Fields> p;
        if (!p) p.reset(new typename Derived::Fields());
        return p.get();
    }
};
template <class Derived> struct StubFieldsBase { StubFieldsHolder<Derived> m_fields; };
#define $modify(Name, Base) Name : public Base, public StubFieldsBase<Name>

using namespace cocos2d_stub;
