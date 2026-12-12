// Geode hooks: pause button, PlayLayer overlay + macro record/playback, GJBaseGameLayer input.
// All heavy math lives in src/core and is covered by tests/smoke_test.cpp.
//
// API points that need a check on the first real build are marked with VERIFY.
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <vector>

#include "core/budget.hpp"
#include "core/macro.hpp"
#include "core/pathfinder.hpp"
#include "core/physics.hpp"
#include "panel.hpp"
#include "state.hpp"

using namespace geode::prelude;

namespace {

using Clock = std::chrono::steady_clock;

constexpr double kPxPerSecondFromGd = 60.0;  // GD keeps yVelocity per 60 fps frame, we work in px/s
constexpr double kHazardShrink = 0.25;       // spike hitboxes are smaller than their sprite
constexpr double kSpeedX = 311.58;           // px/s at 1x
constexpr uint32_t kTicksPerSecond = 240;    // GD physics ticks per second

// Returns 0 = ignore, 1 = solid, 2 = hazard. One place to fix if the object-type API differs.
int classify(GameObject* obj) {
    // VERIFY: GameObject::m_objectType and the GameObjectType enum names on Geode 6.1.
    switch (obj->m_objectType) {
        case GameObjectType::Solid:
            return 1;
        case GameObjectType::Hazard:
            return 2;
        default:
            return 0;
    }
}

void buildGeometry(CCArray* objects, tj::LevelGeometry& geo) {
    geo.clear();
    if (!objects) return;
    for (auto* obj : CCArrayExt<GameObject*>(objects)) {
        const int kind = classify(obj);
        if (kind == 0) continue;
        const double w = obj->getContentSize().width * obj->getScaleX();
        const double h = obj->getContentSize().height * obj->getScaleY();
        const double cx = obj->getPositionX();
        const double cy = obj->getPositionY();
        tj::Box box{cx - w * 0.5, cy - h * 0.5, cx + w * 0.5, cy + h * 0.5};
        if (kind == 2) {
            const double padX = (box.x1 - box.x0) * kHazardShrink;
            const double padY = (box.y1 - box.y0) * kHazardShrink;
            box = {box.x0 + padX, box.y0 + padY, box.x1 - padX, box.y1 - padY};
        }
        geo.add({box, kind == 2});
    }
    geo.finalize();
}

tj::CubeState stateFromPlayer(PlayerObject* p) {
    tj::CubeState s;
    s.x = p->getPositionX();
    s.y = p->getPositionY();
    s.vy = p->m_yVelocity * kPxPerSecondFromGd;  // VERIFY: field unit on 2.2091
    s.onGround = p->m_isOnGround;                // VERIFY: field name on 2.2091
    return s;
}

tj::PlayerSnapshot snapshotOf(PlayerObject* p) {
    tj::PlayerSnapshot snap;
    snap.x = p->m_position.x;
    snap.y = p->m_position.y;
    snap.rotation = p->getRotation();
    snap.yVelocity = p->m_yVelocity;
    return snap;
}

void drawPolyline(CCDrawNode* node, const std::vector<tj::Vec2>& pts, ccColor4F color) {
    for (size_t i = 1; i < pts.size(); ++i) {
        node->drawSegment(ccp(static_cast<float>(pts[i - 1].x), static_cast<float>(pts[i - 1].y)),
                          ccp(static_cast<float>(pts[i].x), static_cast<float>(pts[i].y)), 1.0f, color);
    }
}

void drawDot(CCDrawNode* node, const tj::Vec2& p, ccColor4F color) {
    node->drawDot(ccp(static_cast<float>(p.x), static_cast<float>(p.y)), 3.0f, color);
}

std::filesystem::path macroFilePath(uint32_t levelId) {
    // Geode 6 returns asp::fs::Path, so go through a string.
    return std::filesystem::path((Mod::get()->getSaveDir() / tjmod::macroFileName(levelId)).string());
}

void saveCurrentMacro(uint32_t levelId) {
    auto& g = tjmod::global();
    if (!g.recording || !g.recorder.active()) return;
    const auto path = macroFilePath(levelId);
    if (!g.recorder.save(path)) {
        Notification::create("Gagal menyimpan macro", NotificationIcon::Error)->show();
    }
}

}  // namespace

// ---------------------------------------------------------------- pause button

class $modify(TjPauseLayer, PauseLayer) {
    public:
    struct Fields {
        CCLabelBMFont* toggleLabel = nullptr;
    };

    void customSetup() {
        PauseLayer::customSetup();
        auto& g = tjmod::global();
        const auto win = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setPosition(ccp(win.width - 46.f, win.height * 0.5f));

        m_fields->toggleLabel = CCLabelBMFont::create(g.settings.enabled ? "TJ ON" : "TJ OFF", "bigFont.fnt");
        m_fields->toggleLabel->setScale(0.45f);
        m_fields->toggleLabel->setColor(g.settings.enabled ? ccc3(120, 255, 140) : ccc3(170, 170, 170));
        auto toggle = CCMenuItemSpriteExtra::create(m_fields->toggleLabel, this,
                                                    menu_selector(TjPauseLayer::onTjToggle));
        menu->addChild(toggle);

        auto openLabel = CCLabelBMFont::create("MENU", "bigFont.fnt");
        openLabel->setScale(0.45f);
        auto open = CCMenuItemSpriteExtra::create(openLabel, this, menu_selector(TjPauseLayer::onTjMenu));
        open->setPositionY(-22.f);
        menu->addChild(open);

        auto contLabel = CCLabelBMFont::create("LANJUT", "bigFont.fnt");
        contLabel->setScale(0.45f);
        auto cont = CCMenuItemSpriteExtra::create(contLabel, this, menu_selector(TjPauseLayer::onTjContinue));
        cont->setPositionY(-44.f);
        menu->addChild(cont);

        addChild(menu, 100);
    }

    void onTjToggle(CCObject*) {
        auto& g = tjmod::global();
        g.settings.enabled = !g.settings.enabled;
        tjmod::saveSettings();
        if (m_fields->toggleLabel) {
            m_fields->toggleLabel->setString(g.settings.enabled ? "TJ ON" : "TJ OFF");
            m_fields->toggleLabel->setColor(g.settings.enabled ? ccc3(120, 255, 140) : ccc3(170, 170, 170));
        }
    }

    void onTjContinue(CCObject*) {
        auto& g = tjmod::global();
        if (!g.playing) {
            Notification::create("Putar macro dulu, lalu pilih LANJUT", NotificationIcon::Warning)->show();
            return;
        }
        g.continueRequested = true;
        Notification::create("Lanjut rekam aktif: resume game untuk mulai merekam dari titik ini", NotificationIcon::Info)->show();
    }

    void onTjMenu(CCObject*) {
        if (auto* panel = TjPanel::create()) panel->show();
    }
};

// ---------------------------------------------------------------- level overlay + macro

class $modify(TjPlayLayer, PlayLayer) {
    public:
    struct Fields {
        // geo is declared before search, so search is destroyed first (it keeps a reference to geo).
        tj::LevelGeometry geo;
        bool geoReady = false;
        CCDrawNode* draw = nullptr;
        uint32_t frame = 0;
        uint32_t budget = 64;
        std::unique_ptr<tj::PathSearch> search;
        bool hasPath = false;
        bool pathFound = false;
        tj::CubeState pathStart{};
        std::vector<uint32_t> pathClicks;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto& g = tjmod::global();
        g.inPlayLayer = true;
        g.levelId = static_cast<uint32_t>(level->m_levelID.value());  // VERIFY: m_levelID accessor
        g.levelName = level->m_levelName;

        if (g.playRequested) {
            g.playRequested = false;
            const auto path = macroFilePath(g.levelId);
            const auto err = g.player.load(path);
            if (err.empty()) {
                g.playing = true;
                g.player.resetTo(0);
            } else {
                Notification::create("Tidak ada macro untuk level ini", NotificationIcon::Warning)->show();
            }
        }

        g.recording = g.settings.recordMacro && !g.playing;
        if (g.recording) g.recorder.begin(GEODE_COMP_GD_VERSION, g.levelId, g.levelName);

        m_fields->geoReady = false;
        return true;
    }

    void onExit() {
        auto& g = tjmod::global();
        if (g.recording) saveCurrentMacro(g.levelId);
        g.recording = false;
        g.playing = false;
        g.inPlayLayer = false;
        PlayLayer::onExit();
    }

    void levelComplete() {
        auto& g = tjmod::global();
        if (g.recording) saveCurrentMacro(g.levelId);
        PlayLayer::levelComplete();
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        auto& g = tjmod::global();
        if (g.recording && player == m_player1) {
            g.recorder.onDeath(static_cast<uint64_t>(m_gameState.m_currentProgress));
        }
        m_fields->search.reset();
        m_fields->hasPath = false;
        PlayLayer::destroyPlayer(player, obj);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& g = tjmod::global();
        const auto tick = static_cast<uint64_t>(m_gameState.m_currentProgress);
        if (g.recording) g.recorder.onReset(tick);
        if (g.playing) g.player.resetTo(tick);
        m_fields->search.reset();
        m_fields->hasPath = false;
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto& g = tjmod::global();
        const auto& s = g.settings;

        if (!s.enabled || !m_player1 || (!s.trajectory && !s.pathfinder)) {
            if (m_fields->draw) m_fields->draw->clear();
            return;
        }

        if (!m_fields->geoReady && m_objects && m_objects->count() > 0) {
            buildGeometry(m_objects, m_fields->geo);
            m_fields->geoReady = true;
        }
        if (!m_fields->geoReady) return;

        if (!m_fields->draw) {
            m_fields->draw = CCDrawNode::create();
            m_objectLayer->addChild(m_fields->draw, 1000);
        }

        tj::PhysicsConfig cfg;
        cfg.speedX = kSpeedX * s.speedMul;
        const tj::CubeState live = stateFromPlayer(m_player1);

        // Pathfinder: one resumable slice per frame, capped by the adaptive budget.
        if (s.pathfinder) {
            if (!m_fields->search) {
                tj::SearchConfig sc;
                sc.lookaheadX = 600.0;
                m_fields->search = std::make_unique<tj::PathSearch>(live, cfg, m_fields->geo, sc);
            }
            const auto t0 = Clock::now();
            const uint32_t before = m_fields->search->expansions();
            const auto status = m_fields->search->run(m_fields->budget);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            m_fields->budget = tj::adaptBudget(m_fields->budget, m_fields->search->expansions() - before, ms, s.budgetMs);

            if (status != tj::SearchStatus::Running) {
                m_fields->hasPath = true;
                m_fields->pathFound = status == tj::SearchStatus::Found;
                m_fields->pathStart = m_fields->search->startState();
                m_fields->pathClicks = m_fields->search->clickTicks();
                m_fields->search.reset();  // next frame starts a fresh search from the live state
            }
        }

        // Redraw only every N frames. This is the main low-end saving.
        if (++m_fields->frame % std::max<uint32_t>(1, s.interval) != 0) return;
        m_fields->draw->clear();

        const auto previewTicks = static_cast<uint32_t>(s.previewSeconds * kTicksPerSecond);

        if (s.trajectory) {
            std::vector<uint32_t> clicks;
            if (live.onGround) clicks.push_back(0);
            const auto trace = tj::simulateTrace(live, cfg, m_fields->geo, clicks, previewTicks, 4);
            drawPolyline(m_fields->draw, trace.points, trace.died ? ccc4f(1.f, 0.3f, 0.3f, 0.9f) : ccc4f(1.f, 1.f, 1.f, 0.85f));
        }

        if (s.pathfinder && m_fields->hasPath && m_fields->pathFound) {
            const auto trace = tj::simulateTrace(m_fields->pathStart, cfg, m_fields->geo, m_fields->pathClicks, previewTicks * 2, 4);
            drawPolyline(m_fields->draw, trace.points, ccc4f(0.3f, 1.f, 0.4f, 0.95f));
            for (uint32_t c : m_fields->pathClicks) {
                const auto p = trace.points[std::min<size_t>(c / 4, trace.points.size() - 1)];
                drawDot(m_fields->draw, p, ccc4f(1.f, 0.9f, 0.2f, 1.f));
            }
        }
    }
};

// ---------------------------------------------------------------- input record + playback

class $modify(TjBaseGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto& g = tjmod::global();
        // Snapshot BEFORE the base handler runs, so playback restores the state the input was made in.
        if (g.inPlayLayer && g.recording && !g.playing) {
            PlayerObject* p = isPlayer1 ? m_player1 : m_player2;
            if (p) {
                g.recorder.onInput(static_cast<uint64_t>(m_gameState.m_currentProgress),
                                   static_cast<uint8_t>(button), !isPlayer1, down, snapshotOf(p));
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& g = tjmod::global();
        if (g.inPlayLayer) {
            const auto tick = static_cast<uint64_t>(m_gameState.m_currentProgress);

            if (g.playing) {
                // Restore the recorded player state, then press. The base handler is called directly,
                // so playback is never recorded again.
                g.player.drain(tick, [this](const tj::MacroInput& in) {
                    PlayerObject* p = in.player2 ? m_player2 : m_player1;
                    if (p) {
                        p->m_position.x = in.xPosition;
                        p->m_position.y = in.yPosition;
                        p->setRotation(in.rotation);
                        p->m_yVelocity = in.yVelocity;
                    }
                    GJBaseGameLayer::handleButton(in.down, in.button, !in.player2);
                });
            }

            if (g.continueRequested) {
                g.continueRequested = false;
                if (g.playing) {
                    // Keep inputs up to this tick, drop the rest, and record from here.
                    g.recorder.continueFrom(g.player.replay(), tick);
                    g.playing = false;
                    g.recording = true;
                    Notification::create("Rekam dilanjutkan dari titik ini", NotificationIcon::Success)->show();
                }
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};
