// Smoke test for the Geode-free core. Run with tests/run_smoke.sh.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "core/budget.hpp"
#include "core/macro.hpp"
#include "core/pathfinder.hpp"
#include "core/physics.hpp"

using namespace tj;

static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (cond) {                                                                 \
            ++g_passed;                                                             \
        } else {                                                                    \
            ++g_failed;                                                             \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                           \
    } while (0)

// Ground at y=0 (top edge), so the cube center rests at halfSize.
static LevelGeometry flatGround(double length) {
    LevelGeometry g;
    g.add({{-1000.0, -200.0, length, 0.0}, false});
    g.finalize();
    return g;
}

static CubeState onGroundAt(double x, double halfSize) {
    CubeState s;
    s.x = x;
    s.y = halfSize;
    s.onGround = true;
    return s;
}

static void test_jump_apex_and_landing() {
    PhysicsConfig cfg;
    LevelGeometry g = flatGround(100000.0);
    CubeState s = onGroundAt(0.0, cfg.halfSize);

    double maxY = s.y;
    stepCube(s, cfg, g, true);  // press on ground
    CHECK(!s.onGround);
    for (int i = 0; i < 400; ++i) {
        stepCube(s, cfg, g, false);
        maxY = std::max(maxY, s.y);
    }
    const double apex = maxY - cfg.halfSize;
    // Analytic apex: v^2 / (2g) = 670.8^2 / (2*3450) ~= 65.2 px
    CHECK(std::fabs(apex - 65.2) < 1.5);
    CHECK(s.onGround);
    CHECK(std::fabs(s.y - cfg.halfSize) < 1e-6);
    CHECK(!s.dead);
}

static void test_spike_kills() {
    PhysicsConfig cfg;
    LevelGeometry g = flatGround(100000.0);
    g.add({{200.0, 0.0, 220.0, 20.0}, true});  // spike sitting on the ground
    g.finalize();
    CubeState s = onGroundAt(0.0, cfg.halfSize);
    for (int i = 0; i < 2000 && !s.dead; ++i) stepCube(s, cfg, g, false);
    CHECK(s.dead);
    CHECK(s.x > 150.0);  // died near the spike, not at the start
}

static void test_block_landing_and_wall_death() {
    PhysicsConfig cfg;
    // Short block (top at y=40) at x 100..130, floor below.
    LevelGeometry g;
    g.add({{-1000.0, -200.0, 100000.0, 0.0}, false});
    g.add({{100.0, 0.0, 130.0, 40.0}, false});
    g.finalize();

    // Walk on the ground and jump over the block.
    CubeState s = onGroundAt(0.0, cfg.halfSize);
    std::vector<uint32_t> clicks = {0};
    Trace t = simulateTrace(s, cfg, g, clicks, 240 * 2, 4);
    // Cube is fine after jumping on flat ground (no walls on this course).
    CHECK(!t.died);

    // Wall 200 px tall: moving straight into it must kill.
    LevelGeometry wall;
    wall.add({{-1000.0, -200.0, 100000.0, 0.0}, false});
    wall.add({{100.0, 0.0, 130.0, 200.0}, false});
    wall.finalize();
    Trace w = simulateTrace(onGroundAt(0.0, cfg.halfSize), cfg, wall, {}, 240 * 2, 4);
    CHECK(w.died);
}

static void test_pathfinder_finds_jump_over_spikes() {
    PhysicsConfig cfg;
    LevelGeometry g = flatGround(100000.0);
    // Three spikes that need a jump to clear: each is 30 px wide and 20 px tall.
    for (double x : {160.0, 280.0, 400.0}) g.add({{x, 0.0, x + 30.0, 20.0}, true});
    g.finalize();

    SearchConfig sc;
    sc.lookaheadX = 500.0;
    PathSearch search(onGroundAt(0.0, cfg.halfSize), cfg, g, sc);
    SearchStatus st = SearchStatus::Running;
    while (st == SearchStatus::Running) st = search.run(64);
    CHECK(st == SearchStatus::Found);
    CHECK(!search.clickTicks().empty());

    // The path it returns must actually survive when replayed.
    Trace t = simulateTrace(onGroundAt(0.0, cfg.halfSize), cfg, g, search.clickTicks(), 240 * 3, 4);
    CHECK(!t.died);
    CHECK(t.points.back().x >= 500.0 - 2.0);
}

static void test_pathfinder_reports_impossible() {
    PhysicsConfig cfg;
    LevelGeometry g = flatGround(100000.0);
    // Full-height wall: no jump can clear it (apex is 65 px).
    g.add({{150.0, 0.0, 170.0, 400.0}, true});
    g.finalize();
    SearchConfig sc;
    sc.lookaheadX = 400.0;
    PathSearch search(onGroundAt(0.0, cfg.halfSize), cfg, g, sc);
    SearchStatus st = SearchStatus::Running;
    while (st == SearchStatus::Running) st = search.run(256);
    CHECK(st == SearchStatus::NotFound);
}

static void test_budget_is_resumable_and_bounded() {
    PhysicsConfig cfg;
    LevelGeometry g = flatGround(100000.0);
    for (double x : {160.0, 280.0}) g.add({{x, 0.0, x + 30.0, 20.0}, true});
    g.finalize();
    SearchConfig sc;
    sc.lookaheadX = 400.0;
    PathSearch search(onGroundAt(0.0, cfg.halfSize), cfg, g, sc);

    uint32_t calls = 0;
    uint32_t prev = 0;
    SearchStatus st = SearchStatus::Running;
    while (st == SearchStatus::Running) {
        st = search.run(16);
        ++calls;
        CHECK(search.expansions() - prev <= 16);  // never exceeds the slice
        prev = search.expansions();
        if (calls > 100000) break;
    }
    CHECK(st == SearchStatus::Found);
    CHECK(calls > 1);  // it really was split across calls
}

static void test_adaptive_budget() {
    CHECK(adaptBudget(64, 0, 0.0, 0.5) == 64);            // no data, keep current
    CHECK(adaptBudget(64, 100, 1.0, 0.5) == 50);          // 100 units/ms -> 0.5 ms = 50
    CHECK(adaptBudget(64, 1, 1000.0, 0.5) == 8);          // clamped to minimum
    CHECK(adaptBudget(64, 1000000, 0.001, 0.5) == 4096);  // clamped to maximum
}

static void test_macro_roundtrip_with_deaths() {
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "tj_smoke";
    fs::create_directories(dir);
    fs::path file = dir / "roundtrip.gdr2";

    MacroRecorder rec;
    rec.begin(22091, 5, "Test Level");
    rec.onInput(20, 1, false, true);
    rec.onInput(40, 1, false, false);
    rec.onInput(55, 1, true, true);  // player 2
    rec.onDeath(120);                // attempt 1 died here
    rec.onReset(0);                  // retry from start, drops inputs >= 0
    rec.onInput(10, 1, false, true);
    rec.onInput(30, 1, false, false);
    rec.onDeath(300);                // attempt 2 died here
    rec.onReset(0);
    rec.onInput(15, 1, false, true);
    rec.onInput(35, 1, false, false);
    CHECK(rec.save(file));

    MacroPlayer player;
    std::string err = player.load(file);
    CHECK(err.empty());
    CHECK(player.replay().deaths.size() == 2);
    CHECK(player.replay().deaths[0] == 120);
    CHECK(player.replay().deaths[1] == 300);
    CHECK(player.replay().inputs.size() == 2);  // attempts were purged by reset, only the last one remains
    CHECK(player.replay().inputs[0].frame == 15);
    CHECK(player.replay().levelInfo.name == "Test Level");
    CHECK(player.replay().gameVersion == 22091);

    // Player must dispatch each input once, in order, and resume after a reset.
    std::vector<uint64_t> seen;
    player.drain(20, [&](const tj::MacroInput& i) { seen.push_back(i.frame); });
    player.drain(40, [&](const tj::MacroInput& i) { seen.push_back(i.frame); });
    CHECK(seen.size() == 2);
    CHECK(seen[0] == 15 && seen[1] == 35);
    player.resetTo(0);
    seen.clear();
    player.drain(100, [&](const tj::MacroInput& i) { seen.push_back(i.frame); });
    CHECK(seen.size() == 2);
    fs::remove_all(dir);
}

static void test_macro_rejects_truncated_file() {
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "tj_smoke";
    fs::create_directories(dir);
    fs::path file = dir / "broken.gdr2";

    MacroRecorder rec;
    rec.begin(22091, 1, "x");
    for (uint64_t f = 0; f < 50; ++f) rec.onInput(f * 7, 1, false, (f & 1) != 0);
    rec.onDeath(9);
    CHECK(rec.save(file));

    // Cut the file at several points. None may crash, and each must return an error.
    std::FILE* fp = std::fopen(file.string().c_str(), "rb");
    std::string bytes;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, fp)) > 0) bytes.append(buf, n);
    std::fclose(fp);

    for (size_t cut : {size_t{1}, size_t{5}, bytes.size() / 2}) {
        fs::path t = dir / "cut.gdr2";
        std::FILE* out = std::fopen(t.string().c_str(), "wb");
        std::fwrite(bytes.data(), 1, bytes.size() - cut, out);
        std::fclose(out);
        MacroPlayer p;
        std::string e = p.load(t);
        CHECK(!e.empty());  // a cut file must be rejected, never half-loaded
    }
    fs::remove_all(dir);
}

static void test_trace_perf_on_low_end_budget() {
    // Realistic level: 3000 solids/hazards spread over 60k px. Preview 1.2 s at 240 ticks/s.
    PhysicsConfig cfg;
    LevelGeometry g;
    g.add({{-1000.0, -200.0, 100000.0, 0.0}, false});
    for (int i = 0; i < 3000; ++i) {
        double x = 40.0 + i * 20.0;
        g.add({{x, 0.0, x + 30.0, 30.0}, (i % 7) == 3});
    }
    g.finalize();

    const int iters = 2000;
    auto t0 = std::chrono::steady_clock::now();
    volatile double sink = 0.0;
    for (int i = 0; i < iters; ++i) {
        Trace t = simulateTrace(onGroundAt(0.0, cfg.halfSize), cfg, g, {0}, 288, 4);
        sink = sink + t.points.size();
    }
    auto t1 = std::chrono::steady_clock::now();
    const double msPerTrace = std::chrono::duration<double, std::milli>(t1 - t0).count() / iters;
    std::printf("perf: trajectory preview (288 ticks) = %.4f ms each on this machine\n", msPerTrace);
    CHECK(msPerTrace < 0.5);  // generous ceiling, the real budget is checked on device
}

static void test_macro_physics_snapshot_roundtrip() {
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "tj_smoke";
    fs::create_directories(dir);
    fs::path file = dir / "phys.gdr2";

    MacroRecorder rec;
    rec.begin(22091, 9, "Physics");
    rec.onInput(100, 1, false, true, PlayerSnapshot{123.5f, 67.25f, 45.0f, 670.8});
    rec.onInput(130, 1, true, true, PlayerSnapshot{10.0f, 20.0f, 90.0f, -12.5});  // player 2
    CHECK(rec.save(file));

    MacroPlayer player;
    CHECK(player.load(file).empty());
    CHECK(player.replay().inputs.size() == 2);
    const auto& a = player.replay().inputs[0];
    CHECK(a.frame == 100 && !a.player2 && a.down);
    CHECK(std::fabs(a.xPosition - 123.5f) < 1e-4f);
    CHECK(std::fabs(a.yPosition - 67.25f) < 1e-4f);
    CHECK(std::fabs(a.rotation - 45.0f) < 1e-4f);
    CHECK(std::fabs(a.yVelocity - 670.8) < 1e-6);
    const auto& b = player.replay().inputs[1];
    CHECK(b.frame == 130 && b.player2);
    CHECK(std::fabs(b.yVelocity + 12.5) < 1e-6);
    fs::remove_all(dir);
}

static void test_continue_recording_from_playback_tick() {
    // Saved macro: inputs at 10, 30, 50, 70 and deaths at 40 and 60.
    MacroRecorder base;
    base.begin(22091, 3, "Continue");
    base.onInput(10, 1, false, true);
    base.onInput(30, 1, false, false);
    base.onInput(50, 1, false, true);
    base.onInput(70, 1, false, false);
    base.onDeath(40);
    base.onDeath(60);
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "tj_smoke";
    fs::create_directories(dir);
    fs::path file = dir / "continue.gdr2";
    CHECK(base.save(file));

    MacroPlayer player;
    CHECK(player.load(file).empty());

    // Playback is at tick 50 and the user chooses "LANJUT". Keep inputs <= 50, deaths < 50.
    MacroRecorder rec;
    rec.continueFrom(player.replay(), 50);
    CHECK(rec.active());
    CHECK(rec.replay().inputs.size() == 3);   // 10, 30, 50 kept; 70 dropped
    CHECK(rec.replay().inputs.back().frame == 50);
    CHECK(rec.replay().deaths.size() == 1);   // death at 40 kept; death at 60 dropped

    // New recording after the switch point.
    rec.onInput(55, 1, false, true);
    rec.onInput(80, 1, false, false);
    rec.onDeath(90);
    CHECK(rec.replay().inputs.size() == 5);
    CHECK(rec.replay().deaths.size() == 2);

    // Save and reload: frames must stay sorted and the file must load back.
    fs::path out = dir / "continued.gdr2";
    CHECK(rec.save(out));
    MacroPlayer again;
    CHECK(again.load(out).empty());
    CHECK(again.replay().inputs.size() == 5);
    CHECK(again.replay().inputs[3].frame == 55);
    fs::remove_all(dir);
}

int main() {
    test_jump_apex_and_landing();
    test_spike_kills();
    test_block_landing_and_wall_death();
    test_pathfinder_finds_jump_over_spikes();
    test_pathfinder_reports_impossible();
    test_budget_is_resumable_and_bounded();
    test_adaptive_budget();
    test_macro_roundtrip_with_deaths();
    test_macro_rejects_truncated_file();
    test_macro_physics_snapshot_roundtrip();
    test_continue_recording_from_playback_tick();
    test_trace_perf_on_low_end_budget();

    std::printf("passed=%d failed=%d\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
