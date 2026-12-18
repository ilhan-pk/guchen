// GUCHEN - host-side logic, UI and frame-assembly tests (no Android/Vulkan dependencies).
#include "game.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace guchen;

static int gFailures = 0;

#define CHECK(cond)                                                                                 \
    do {                                                                                            \
        if (!(cond)) {                                                                              \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                    \
            ++gFailures;                                                                            \
        }                                                                                           \
    } while (0)

static const UiButton* findButton(const UiCanvas& ui, int id) {
    for (const UiButton& b : ui.buttons) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

static void clickButton(Game& g, UiCanvas& ui, int id, int pointerId = 1) {
    g.buildUi(ui);
    const UiButton* b = findButton(ui, id);
    CHECK(b != nullptr);
    if (!b) return;
    g.touchDown(pointerId, b->rect.x + b->rect.w * 0.5f, b->rect.y + b->rect.h * 0.5f);
    g.touchUp(pointerId, b->rect.x + b->rect.w * 0.5f, b->rect.y + b->rect.h * 0.5f);
    g.buildUi(ui);
}

static void checkFinite(float v) {
    if (!std::isfinite(v)) ++gFailures;
}

int main() {
    const char* path = "/tmp/guchen-host-test-settings.txt";
    std::remove(path);

    // ---- Title / settings / quality cycling --------------------------------------------------
    {
        Game g;
        g.configure(false, path);
        g.setScreenSize(1280, 720);
        UiCanvas ui;
        FrameData fd;
        g.update(0.016f);
        g.buildUi(ui);
        g.buildFrame(fd, 16.0f / 9.0f);
        CHECK(g.mode() == ScreenMode::Title);
        CHECK(ui.buttons.size() == 3);
        CHECK(g.qualitySetting() == kQualityAuto);
        CHECK(g.qualityResolved() == kQualityBalanced);
        CHECK(fd.dynamicVertices != nullptr && !fd.dynamicVertices->empty());
        CHECK(std::strcmp(g.qualityLabel(), "AUTO - BALANCED 288P") == 0);

        clickButton(g, ui, BTN_TITLE_QUALITY);
        CHECK(g.qualitySetting() == kQualityLow);
        CHECK(g.qualityResolved() == kQualityLow);
        CHECK(std::strcmp(g.qualityLabel(), "LOW 192P") == 0);
        clickButton(g, ui, BTN_TITLE_QUALITY);
        CHECK(g.qualitySetting() == kQualityBalanced);
        clickButton(g, ui, BTN_TITLE_QUALITY);
        CHECK(g.qualitySetting() == kQualityDream);
        CHECK(g.qualityResolved() == kQualityDream);
        clickButton(g, ui, BTN_TITLE_QUALITY);
        CHECK(g.qualitySetting() == kQualityAuto);

        const bool before = g.soundOn();
        clickButton(g, ui, BTN_TITLE_SOUND);
        CHECK(g.soundOn() != before);
        clickButton(g, ui, BTN_TITLE_SOUND);
        CHECK(g.soundOn() == before);

        // Title camera is at dusk and looks toward the courtyard.
        CHECK(g.sunHeightNow() > 0.1f && g.sunHeightNow() < 0.35f);

        // Start via the main button.
        clickButton(g, ui, BTN_START);
        CHECK(g.mode() == ScreenMode::Playing);
        CHECK(std::fabs(g.player().health - 100.0f) < 0.01f);
        CHECK(g.player().lanternOn);
        CHECK(std::fabs(g.player().pos.x - kSpawnX) < 0.01f);
        CHECK(std::fabs(g.player().pos.z - kSpawnZ) < 0.01f);
    }

    // ---- Auto quality follows the low-end flag ----------------------------------------------
    {
        std::remove("/tmp/guchen-host-test-settings-2.txt");
        Game g;
        g.configure(true, "/tmp/guchen-host-test-settings-2.txt");
        CHECK(g.qualityResolved() == kQualityLow);
        CHECK(std::strcmp(g.qualityLabel(), "AUTO - LOW 192P") == 0);
    }

    // ---- Movement, look, joystick, lamp -------------------------------------------------------
    {
        std::remove("/tmp/guchen-host-test-settings-3.txt");
        Game g;
        g.configure(false, "/tmp/guchen-host-test-settings-3.txt");
        g.setScreenSize(1280, 720);
        UiCanvas ui;
        FrameData fd;
        g.update(0.016f);
        clickButton(g, ui, BTN_START);

        const float z0 = g.player().pos.z;
        g.keyDown(KEY_W);
        for (int i = 0; i < 240; ++i) {
            g.update(1.0f / 60.0f);
            if (i % 30 == 0) g.buildFrame(fd, 16.0f / 9.0f);
        }
        g.keyUp(KEY_W);
        CHECK(g.player().pos.z < z0 - 10.0f);
        CHECK(g.player().pos.y > 0.5f && g.player().pos.y < 8.0f);
        CHECK(g.player().hunger < 100.0f);
        CHECK(g.player().water < 100.0f);

        // Touch joystick: drag up from the left half moves the player forward.
        const float xBefore = g.player().pos.x, zBefore = g.player().pos.z;
        g.touchDown(7, 220.0f, 480.0f);
        g.touchMove(7, 220.0f, 380.0f);
        for (int i = 0; i < 60; ++i) g.update(1.0f / 60.0f);
        g.touchUp(7, 220.0f, 380.0f);
        const float moved = std::hypot(g.player().pos.x - xBefore, g.player().pos.z - zBefore);
        CHECK(moved > 2.0f);

        // Look drag on the right half changes yaw.
        g.buildFrame(fd, 16.0f / 9.0f);
        const float yaw0 = g.player().yaw;
        g.touchDown(8, 900.0f, 300.0f);
        g.touchMove(8, 1000.0f, 300.0f);
        g.touchUp(8, 1000.0f, 300.0f);
        g.update(1.0f / 60.0f);
        for (int i = 0; i < 3; ++i) g.update(1.0f / 60.0f);
        g.buildFrame(fd, 16.0f / 9.0f);
        CHECK(std::fabs(g.player().yaw - yaw0) > 0.001f);

        // Lamp toggle via HUD button.
        g.buildUi(ui);
        const UiButton* lamp = findButton(ui, BTN_LAMP);
        CHECK(lamp != nullptr);
        if (lamp) {
            g.touchDown(11, lamp->rect.x + lamp->rect.w * 0.5f, lamp->rect.y + lamp->rect.h * 0.5f);
            g.touchUp(11, lamp->rect.x + lamp->rect.w * 0.5f, lamp->rect.y + lamp->rect.h * 0.5f);
        }
        g.update(1.0f / 60.0f);
        CHECK(!g.player().lanternOn);
        g.buildUi(ui);
        if (lamp) {
            const UiButton* lamp2 = findButton(ui, BTN_LAMP);
            CHECK(lamp2 != nullptr);
            if (lamp2) {
                g.touchDown(12, lamp2->rect.x + 2.0f, lamp2->rect.y + 2.0f);
                g.touchUp(12, lamp2->rect.x + 2.0f, lamp2->rect.y + 2.0f);
            }
        }
        g.update(1.0f / 60.0f);
        CHECK(g.player().lanternOn);
    }

    // ---- Pickups -----------------------------------------------------------------------------
    {
        std::remove("/tmp/guchen-host-test-settings-4.txt");
        Game g;
        g.configure(false, "/tmp/guchen-host-test-settings-4.txt");
        g.setScreenSize(1280, 720);
        UiCanvas ui;
        g.update(0.016f);
        clickButton(g, ui, BTN_START);
        CHECK(g.pickupCount() > 10);
        const Pickup p = g.pickups()[0];
        CHECK(p.active);
        g.debugSetStats(100.0f, 40.0f, 50.0f, 50.0f);
        const float qi0 = g.player().qi, hunger0 = g.player().hunger, water0 = g.player().water;
        g.debugSetPlayerXZ(p.pos.x, p.pos.z);
        g.update(1.0f / 60.0f);
        const float gained = (g.player().qi - qi0) + (g.player().hunger - hunger0) + (g.player().water - water0);
        CHECK(gained > 1.0f);
        CHECK(!g.pickups()[0].active);

        // Respawning pickups come back after their timer.
        float t = 0.0f;
        while (t < 45.0f) {
            g.update(0.1f);
            t += 0.1f;
            if (g.mode() != ScreenMode::Playing) break;
            g.debugSetStats(100.0f, 100.0f, 100.0f, 100.0f);
        }
        if (g.mode() == ScreenMode::Playing) CHECK(g.pickups()[0].active);
    }

    // ---- Beacons, hearth lock, ending, pause, death -------------------------------------------
    {
        std::remove("/tmp/guchen-host-test-settings-5.txt");
        Game g;
        g.configure(false, "/tmp/guchen-host-test-settings-5.txt");
        g.setScreenSize(1280, 720);
        UiCanvas ui;
        FrameData fd;
        g.update(0.016f);
        clickButton(g, ui, BTN_START);

        // Hearth stays locked until the other four burn.
        g.debugSetPlayerXZ(-3.4f, 56.8f);
        g.update(1.0f / 60.0f);
        g.debugInteract();
        CHECK(g.litCount() == 0);
        CHECK(g.mode() == ScreenMode::Playing);

        const float bx[4] = {0.0f, 40.0f, -38.0f, -47.2f};
        const float bz[4] = {2.0f, -38.6f, -18.0f, 40.0f};
        for (int i = 0; i < 4; ++i) {
            g.debugSetPlayerXZ(bx[i], bz[i]);
            g.update(1.0f / 60.0f);
            g.buildUi(ui);
            g.buildFrame(fd, 16.0f / 9.0f);
            g.debugInteract();
            CHECK(g.beaconLit(i));
            CHECK(g.litCount() == i + 1);
            if (i < 3) CHECK(g.mode() == ScreenMode::Playing);
            g.update(1.0f / 60.0f);
            g.buildFrame(fd, 16.0f / 9.0f);
        }
        CHECK(g.nonHearthLit() == 4);
        CHECK(g.mode() == ScreenMode::Playing);

        // Now the hearth can be woken, which triggers the ending.
        g.debugSetPlayerXZ(-3.4f, 56.8f);
        g.update(1.0f / 60.0f);
        g.debugInteract();
        CHECK(g.litCount() == 5);
        CHECK(g.beaconLit(4));
        CHECK(g.mode() == ScreenMode::Ending);
        g.update(0.016f);
        g.buildUi(ui);
        g.buildFrame(fd, 16.0f / 9.0f);
        CHECK(ui.buttons.size() == 3);

        const float angleBefore = g.player().yaw;
        clickButton(g, ui, BTN_END_CONTINUE);
        CHECK(g.mode() == ScreenMode::Playing);
        CHECK(g.litCount() == 5);
        (void)angleBefore;

        // Pause with ESC, then resume with the button.
        g.keyDown(KEY_ESCAPE);
        g.keyUp(KEY_ESCAPE);
        CHECK(g.mode() == ScreenMode::Paused);
        g.update(0.016f);
        g.buildUi(ui);
        CHECK(ui.buttons.size() == 5);
        const float rtBefore = 0.0f;
        (void)rtBefore;
        clickButton(g, ui, BTN_P_QUALITY);
        CHECK(g.qualitySetting() == kQualityLow);
        clickButton(g, ui, BTN_RESUME);
        CHECK(g.mode() == ScreenMode::Playing);

        // Pause via HUD button then restart run.
        g.update(0.016f);
        clickButton(g, ui, BTN_PAUSE);
        CHECK(g.mode() == ScreenMode::Paused);
        g.update(0.016f);
        clickButton(g, ui, BTN_P_RESTART);
        CHECK(g.mode() == ScreenMode::Playing);
        CHECK(g.litCount() == 0);
        CHECK(!g.beaconLit(4));

        // Pause -> title -> start new run.
        g.keyDown(KEY_P);
        g.keyUp(KEY_P);
        CHECK(g.mode() == ScreenMode::Paused);
        g.update(0.016f);
        clickButton(g, ui, BTN_P_TITLE);
        CHECK(g.mode() == ScreenMode::Title);
        g.update(0.016f);
        clickButton(g, ui, BTN_START);
        CHECK(g.mode() == ScreenMode::Playing);

        // Back button logic.
        CHECK(g.onBack());   // Playing -> Paused
        CHECK(g.mode() == ScreenMode::Paused);
        CHECK(g.onBack());   // Paused -> Playing
        CHECK(g.mode() == ScreenMode::Playing);

        // Death: hostile night, collapse, then retry.
        g.debugSetPlayerXZ(0.0f, 55.0f);
        g.debugForceNight(true);
        g.debugSetStats(0.6f, 10.0f, 0.0f, 0.0f);
        g.update(0.016f);
        for (int i = 0; i < 600 && g.mode() == ScreenMode::Playing; ++i) g.update(1.0f / 60.0f);
        CHECK(g.mode() == ScreenMode::Dead);
        g.buildUi(ui);
        CHECK(ui.buttons.size() == 2);
        g.buildFrame(fd, 16.0f / 9.0f);
        clickButton(g, ui, BTN_DEAD_RETRY);
        CHECK(g.mode() == ScreenMode::Playing);
        CHECK(std::fabs(g.player().health - 100.0f) < 0.01f);

        // Death -> title via back.
        g.debugSetStats(0.0f, 0.0f, 0.0f, 0.0f);
        g.update(0.016f);
        for (int i = 0; i < 120 && g.mode() == ScreenMode::Playing; ++i) g.update(1.0f / 60.0f);
        CHECK(g.mode() == ScreenMode::Dead);
        CHECK(g.onBack());
        CHECK(g.mode() == ScreenMode::Title);
        CHECK(!g.onBack());  // Title lets the system exit.
    }

    // ---- Frame assembly sanity across modes and aspect ratios --------------------------------
    {
        std::remove("/tmp/guchen-host-test-settings-6.txt");
        Game g;
        g.configure(false, "/tmp/guchen-host-test-settings-6.txt");
        UiCanvas ui;
        FrameData fd;
        const float aspects[] = {16.0f / 9.0f, 20.0f / 9.0f, 4.0f / 3.0f, 1.6f};
        for (float aspect : aspects) {
            const int w = 1280;
            const int h = static_cast<int>(w / aspect);
            g.setScreenSize(w, h);
            g.update(0.016f);
            g.buildUi(ui);
            g.buildFrame(fd, aspect);
            CHECK(fd.aspect == aspect);
            for (int i = 0; i < 16; ++i) checkFinite(fd.viewProj.m[i]);
            for (int i = 0; i < kMaxLights; ++i) {
                checkFinite(fd.lightRadius[i]);
                checkFinite(fd.lightIntensity[i]);
            }
            CHECK(fd.dynamicVertices != nullptr);
            if (fd.dynamicVertices) {
                CHECK(fd.dynamicVertices->size() % 3 == 0);
                CHECK(fd.dynamicVertices->size() < 200000);
                for (const Vertex& v : *fd.dynamicVertices) {
                    checkFinite(v.pos[0]);
                    checkFinite(v.pos[1]);
                    checkFinite(v.pos[2]);
                    CHECK(v.mat <= MAT_FOLIAGE);
                }
            }
            CHECK(ui.verts.size() % 6 == 0);
            for (const UiButton& b : ui.buttons) {
                CHECK(b.rect.x >= 0.0f && b.rect.y >= 0.0f);
                CHECK(b.rect.x + b.rect.w <= static_cast<float>(w) + 0.01f);
                CHECK(b.rect.y + b.rect.h <= static_cast<float>(h) + 0.01f);
            }
            for (const UiVertex& v : ui.verts) {
                checkFinite(v.x); checkFinite(v.y);
                checkFinite(v.u); checkFinite(v.v);
                checkFinite(v.a);
                CHECK(v.x >= -1.001f && v.x <= 1.001f);
                CHECK(v.y >= -1.001f && v.y <= 1.001f);
            }
        }
        // HUD under many resolutions.
        g.setScreenSize(1920, 1080);
        g.update(0.016f);
        clickButton(g, ui, BTN_START);
        const int sizes[][2] = {{640, 360}, {800, 480}, {1280, 720}, {1920, 1080}, {2400, 1080}, {2560, 1440}};
        for (const auto& s : sizes) {
            g.setScreenSize(s[0], s[1]);
            g.update(0.016f);
            g.buildUi(ui);
            CHECK(ui.buttons.size() >= 2);
            CHECK(ui.verts.size() > 100);
            // Every HUD control must be reachable by a real touch inside the screen bounds.
            for (const UiButton& b : ui.buttons) {
                CHECK(b.rect.x >= 0.0f && b.rect.y >= 0.0f);
                CHECK(b.rect.x + b.rect.w <= static_cast<float>(s[0]) + 0.01f);
                CHECK(b.rect.y + b.rect.h <= static_cast<float>(s[1]) + 0.01f);
            }
        }
    }

    // ---- Settings persistence ----------------------------------------------------------------
    {
        const char* p2 = "/tmp/guchen-host-test-settings-7.txt";
        std::remove(p2);
        {
            Game g;
            g.configure(false, p2);
            g.setScreenSize(1280, 720);
            UiCanvas ui;
            g.update(0.016f);
            clickButton(g, ui, BTN_TITLE_QUALITY);
            clickButton(g, ui, BTN_TITLE_SOUND);
        }
        Game again;
        again.configure(false, p2);
        CHECK(again.qualitySetting() == kQualityLow);
        CHECK(again.qualityResolved() == kQualityLow);
        CHECK(!again.soundOn());
        std::remove(p2);
    }

    std::remove(path);
    if (gFailures == 0) {
        std::printf("host_logic_test: ALL CHECKS PASSED\n");
        return 0;
    }
    std::fprintf(stderr, "host_logic_test: %d FAILURES\n", gFailures);
    return 1;
}
