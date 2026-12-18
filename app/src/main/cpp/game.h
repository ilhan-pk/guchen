// GUCHEN - survival logic, day/night cycle, touch input, HUD and frame assembly.
#pragma once

#include "render_data.h"
#include "ui.h"
#include "world.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace guchen {

enum class ScreenMode { Title, Playing, Paused, Ending, Dead };

enum GameKey {
    KEY_W = 0, KEY_A, KEY_S, KEY_D,
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_SPACE, KEY_ENTER, KEY_ESCAPE, KEY_P, KEY_BACK,
    KEY_COUNT
};

enum SoundBit : uint32_t {
    SND_UI = 1u << 0,
    SND_LIGHT = 1u << 1,
    SND_PICKUP = 1u << 2,
    SND_DUSK = 1u << 3,
    SND_DAWN = 1u << 4,
    SND_HURT = 1u << 5,
    SND_WIN = 1u << 6,
    SND_DEATH = 1u << 7,
};

enum ButtonId {
    BTN_NONE = 0,
    BTN_START = 1,
    BTN_TITLE_QUALITY,
    BTN_TITLE_SOUND,
    BTN_PAUSE,
    BTN_LAMP,
    BTN_INTERACT,
    BTN_RESUME,
    BTN_P_QUALITY,
    BTN_P_SOUND,
    BTN_P_RESTART,
    BTN_P_TITLE,
    BTN_DEAD_RETRY,
    BTN_DEAD_TITLE,
    BTN_END_CONTINUE,
    BTN_END_NEW,
    BTN_END_TITLE,
};

struct PlayerState {
    Vec3 pos;
    float yaw = 0.0f;
    float pitch = -0.03f;
    float health = 100.0f;
    float qi = 100.0f;
    float hunger = 100.0f;
    float water = 100.0f;
    bool lanternOn = true;
    float bobPhase = 0.0f;
    float moveBlend = 0.0f;
    float invuln = 0.0f;
    float hurtFlash = 0.0f;
    float walked = 0.0f;
};

struct Pickup {
    Vec3 pos;
    int type = 0;  // 0 grain (hunger), 1 dew (water), 2 spirit mote (qi)
    bool active = true;
    float respawn = 0.0f;
    float phase = 0.0f;
};

struct Shade {
    Vec3 pos;
    Vec3 home;
    float phase = 0.0f;
    float speed = 2.35f;
};

struct Toast {
    std::string text;
    float ttl = 0.0f;
    float total = 1.0f;
};

class Game {
public:
    Game();

    // Call once after the renderer has classified the GPU. Loads/saves a tiny settings file.
    void configure(bool lowEndDevice, const std::string& settingsPath);

    void setScreenSize(int width, int height);
    void update(float dt);
    void buildUi(UiCanvas& ui);
    void buildFrame(FrameData& out, float aspect);

    // Input (pixel coordinates, origin top-left).
    void touchDown(int pointerId, float x, float y);
    void touchMove(int pointerId, float x, float y);
    void touchUp(int pointerId, float x, float y);
    void touchCancel();
    void keyDown(GameKey key);
    void keyUp(GameKey key);
    bool onBack();
    void pauseBySystem();

    ScreenMode mode() const { return mode_; }
    bool isPaused() const { return mode_ == ScreenMode::Paused; }
    int qualityResolved() const { return resolvedQuality_; }
    int qualitySetting() const { return qualitySetting_; }
    const char* qualityLabel() const;
    bool soundOn() const { return soundOn_; }
    const World& world() const { return world_; }
    bool sanctuaryNow() const { return inSanctuary(); }
    uint32_t takeSoundEvents() const;

    // Read-only query helpers (also used by the host-side logic tests).
    int litCount() const { return litCount_; }
    bool beaconLit(int i) const { return beaconsLit_[i]; }
    int nonHearthLit() const;
    float sunHeightNow() const;
    int dayNumber() const;
    const PlayerState& player() const { return player_; }
    const std::vector<Pickup>& pickups() const { return pickups_; }
    size_t pickupCount() const { return pickups_.size(); }

    // Small test hooks; not exposed in the UI.
    void debugSetPlayerXZ(float x, float z);
    void debugSetStats(float health, float qi, float hunger, float water);
    void debugForceNight(bool night);
    void debugInteract();

private:
    // --- Configuration / save -----------------------------------------------------------
    void resolveQuality();
    void loadSettings();
    void saveSettings();
    void cycleQuality();
    void toggleSound();

    // --- Run lifecycle ------------------------------------------------------------------
    void startRun();
    void restartRun();
    void goTitle();
    void continueWandering();
    void togglePause();
    void releasePointers();
    void initPickups();
    void addPickup(float x, float z, int type);
    void resetShades();

    // --- Simulation ---------------------------------------------------------------------
    void updatePlaying(float dt);
    void updateShades(float dt);
    void updatePickups(float dt);
    void updateToasts(float dt);
    void updateCamera();
    void tryMovePlayer(float dx, float dz);
    void attemptInteract();
    int nearestBeaconIndex() const;
    bool inSanctuary() const;
    bool playerInWaterAt(float x, float z) const;
    void updateNearestBeacon();
    void showToast(const std::string& text, float ttl = 2.8f);
    void refreshResolvedFromSettings();

    // --- Presentation -------------------------------------------------------------------
    void computeSun(float cyclePhase, float sunFrac, Vec3& sunDirOut, float& sunHeightOut) const;
    void computeEnvironment(float aspect, FrameData& out) const;
    void buildDynamicMesh(float time, float nightFactor) const;
    void activateButton(int id);
    int findButtonAt(float x, float y) const;

    // --- UI helpers (game_ui.cpp) -------------------------------------------------------
    void drawTitleUi(UiCanvas& ui);
    void drawHudUi(UiCanvas& ui);
    void drawPauseUi(UiCanvas& ui);
    void drawEndingUi(UiCanvas& ui);
    void drawDeadUi(UiCanvas& ui);
    void drawToasts(UiCanvas& ui, float centerY);
    bool drawButton(UiCanvas& ui, int id, float centerX, float y, const char* label, int fontScale,
                    bool primary, float minWidth = 0.0f);
    float drawParagraph(UiCanvas& ui, float centerX, float y, float maxWidth, const std::string& text,
                        Color c, int fontScale, float lineGap = 1.6f);
    std::string formatRunTime(float seconds) const;
    std::string timeOfDayLabel() const;
    std::string objectiveLine() const;

    // --- Data ---------------------------------------------------------------------------
    World world_;
    bool configured_ = false;
    bool lowEndDevice_ = false;
    std::string settingsPath_;

    ScreenMode mode_ = ScreenMode::Title;
    int qualitySetting_ = kQualityAuto;
    int resolvedQuality_ = kQualityLow;
    bool soundOn_ = true;
    bool victory_ = false;

    float sceneTime_ = 0.0f;
    float runTime_ = 0.0f;
    float endRunTime_ = 0.0f;
    int dayNumberLast_ = 1;

    // Screen / UI geometry.
    int screenW_ = 1920;
    int screenH_ = 1080;
    float unit_ = 3.0f;
    int uiScale_ = 3;
    float joystickRadius_ = 45.0f;
    float lookSensitivity_ = 2.4f / 1080.0f;
    std::vector<UiButton> buttons_;

    // Pointer handling.
    int joyPointer_ = -1;
    int lookPointer_ = -1;
    float joyOriginX_ = 0.0f, joyOriginY_ = 0.0f;
    float joyMoveX_ = 0.0f, joyMoveY_ = 0.0f;  // strafe (+right), forward (+up)
    float lookAccumX_ = 0.0f, lookAccumY_ = 0.0f;
    float lastLookX_ = 0.0f, lastLookY_ = 0.0f;
    bool keys_[KEY_COUNT] = {false};

    // Player + world state.
    PlayerState player_;
    int litCount_ = 0;
    bool beaconsLit_[kBeaconCount] = {false};
    float beaconLitTime_[kBeaconCount] = {0.0f};
    int nearestBeacon_ = -1;
    bool nearBeaconLocked_ = false;
    bool shadesActive_ = false;
    bool wasNight_ = false;
    std::array<Shade, 8> shades_;
    std::vector<Pickup> pickups_;
    std::vector<Toast> toasts_;
    float pickupPulse_ = 0.0f;
    Vec3 beaconOrbPos_[kBeaconCount];

    // Camera (recomputed every update / frame).
    Vec3 camPos_;
    Vec3 camFwd_{0.0f, 0.0f, -1.0f};
    Vec3 camRight_{1.0f, 0.0f, 0.0f};
    Vec3 camUp_{0.0f, 1.0f, 0.0f};
    float camYaw_ = 0.0f;
    float camPitch_ = 0.0f;
    float camFov_ = 1.22f;

    // Dynamic geometry for the renderer.
    mutable std::vector<Vertex> dynamicVerts_;

    mutable uint32_t soundEvents_ = 0;
};

}  // namespace guchen
