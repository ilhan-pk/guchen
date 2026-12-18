#include "game.h"

#include "world_builder.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace guchen {

namespace {

const Vec3 kShadeHomes[8] = {
    {-60.0f, 0.0f, -22.0f}, {58.0f, 0.0f, -28.0f}, {18.0f, 0.0f, -64.0f}, {-22.0f, 0.0f, -48.0f},
    {62.0f, 0.0f, 34.0f},   {24.0f, 0.0f, 70.0f},  {-66.0f, 0.0f, 30.0f},  {-16.0f, 0.0f, 72.0f},
};

inline Vec3 v3hex(uint32_t hex) { const Color c = rgb(hex); return {c.r, c.g, c.b}; }

void cycleFromRunTime(float runTime, float& cyclePhase, float& sunFrac) {
    const float cycle = std::fmod(runTime + 24.0f, 360.0f);
    cyclePhase = cycle / 360.0f;
    if (cycle < 216.0f) sunFrac = (cycle / 216.0f) * 0.5f;
    else sunFrac = 0.5f + ((cycle - 216.0f) / 144.0f) * 0.5f;
}

}  // namespace

Game::Game() {
    world_.colliders.clear();
}

void Game::configure(bool lowEndDevice, const std::string& settingsPath) {
    lowEndDevice_ = lowEndDevice;
    settingsPath_ = settingsPath;
    world_.build();
    loadSettings();
    resolveQuality();
    initPickups();
    resetShades();
    player_ = PlayerState{};
    player_.pos = {kSpawnX, walkHeight(kSpawnX, kSpawnZ), kSpawnZ};
    mode_ = ScreenMode::Title;
    configured_ = true;
    updateCamera();
}

void Game::resolveQuality() {
    switch (qualitySetting_) {
        case kQualityLow: resolvedQuality_ = kQualityLow; break;
        case kQualityBalanced: resolvedQuality_ = kQualityBalanced; break;
        case kQualityDream: resolvedQuality_ = kQualityDream; break;
        default: resolvedQuality_ = lowEndDevice_ ? kQualityLow : kQualityBalanced; break;
    }
}

const char* Game::qualityLabel() const {
    switch (qualitySetting_) {
        case kQualityLow: return "LOW 192P";
        case kQualityBalanced: return "BALANCED 288P";
        case kQualityDream: return "DREAM 384P";
        default: return lowEndDevice_ ? "AUTO - LOW 192P" : "AUTO - BALANCED 288P";
    }
}

void Game::loadSettings() {
    if (settingsPath_.empty()) return;
    FILE* f = std::fopen(settingsPath_.c_str(), "r");
    if (!f) return;
    char line[128];
    int q = kQualityAuto, s = 1;
    while (std::fgets(line, sizeof(line), f)) {
        int v = 0;
        if (std::sscanf(line, "quality %d", &v) == 1) q = v;
        else if (std::sscanf(line, "sound %d", &v) == 1) s = v;
    }
    std::fclose(f);
    qualitySetting_ = std::max(0, std::min(3, q));
    soundOn_ = (s != 0);
    resolveQuality();
}

void Game::saveSettings() {
    if (settingsPath_.empty()) return;
    FILE* f = std::fopen(settingsPath_.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "guchen-settings 1\nquality %d\nsound %d\n", qualitySetting_, soundOn_ ? 1 : 0);
    std::fclose(f);
}

void Game::cycleQuality() {
    qualitySetting_ = (qualitySetting_ + 1) % 4;
    resolveQuality();
    saveSettings();
    soundEvents_ |= SND_UI;
}

void Game::toggleSound() {
    soundOn_ = !soundOn_;
    saveSettings();
    soundEvents_ |= SND_UI;
}

uint32_t Game::takeSoundEvents() const {
    const uint32_t v = soundEvents_;
    soundEvents_ = 0;
    return v;
}

int Game::nonHearthLit() const {
    int n = 0;
    for (int i = 0; i < kBeaconCount; ++i) {
        if (i != 4 && beaconsLit_[i]) ++n;
    }
    return n;
}

float Game::sunHeightNow() const {
    if (mode_ == ScreenMode::Title) {
        const float frac = 0.462f + 0.006f * std::sin(sceneTime_ * 0.04f);
        return std::sin(kTau * frac);
    }
    float cp = 0.0f, sf = 0.0f;
    cycleFromRunTime(runTime_, cp, sf);
    return std::sin(kTau * sf);
}

int Game::dayNumber() const {
    return 1 + static_cast<int>((runTime_ + 24.0f) / 360.0f);
}

void Game::setScreenSize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == screenW_ && height == screenH_) return;
    screenW_ = width;
    screenH_ = height;
    unit_ = static_cast<float>(height) / 360.0f;
    uiScale_ = std::max(1, static_cast<int>(std::lround(unit_)));
    joystickRadius_ = 15.0f * unit_;
    lookSensitivity_ = 2.4f / static_cast<float>(height);
    buttons_.clear();
    releasePointers();
}

void Game::initPickups() {
    pickups_.clear();
    struct Def { float x, z; int type; };
    const Def defs[] = {
        // Wreck + spawn meadow.
        {3.0f, 51.0f, 0}, {-5.8f, 50.5f, 0}, {6.0f, 47.5f, 1}, {-6.6f, 48.0f, 1},
        {-1.2f, 59.2f, 2}, {8.0f, 52.5f, 2},
        // Courtyard.
        {-8.5f, 5.0f, 0}, {8.0f, -6.8f, 0}, {8.6f, 6.2f, 1}, {-7.8f, -7.2f, 1},
        {-8.5f, -2.8f, 2}, {8.0f, -1.0f, 2},
        // Pagoda road and hill.
        {13.0f, -5.5f, 0}, {28.0f, -18.5f, 0}, {20.0f, -11.0f, 1}, {34.0f, -27.0f, 1},
        {16.5f, -10.0f, 2}, {37.5f, -31.5f, 2}, {42.5f, -35.5f, 2},
        // Bamboo grove.
        {-42.5f, -22.0f, 0}, {-33.5f, -9.5f, 0}, {-32.5f, -20.5f, 1}, {-43.0f, -11.0f, 1},
        {-41.5f, -12.0f, 2}, {-33.8f, -23.5f, 2},
        // Road to Mirror Lake.
        {-35.5f, 8.0f, 0}, {-27.0f, 24.0f, 0}, {-37.0f, 18.0f, 1}, {-28.5f, 33.0f, 1},
        {-37.5f, 28.0f, 2}, {-34.5f, 44.2f, 2},
        // Mirror Pavilion.
        {-45.5f, 41.0f, 0}, {-48.1f, 41.8f, 1}, {-48.2f, 38.6f, 2},
        // Dream court.
        {50.0f, 16.0f, 0}, {54.0f, 20.0f, 0}, {54.5f, 15.5f, 1}, {49.2f, 21.0f, 1},
        {52.0f, 19.8f, 2}, {55.0f, 23.8f, 2},
        // Outlying north and east.
        {10.0f, -30.0f, 0}, {60.0f, -10.0f, 0}, {-10.0f, -38.0f, 1}, {20.0f, 50.0f, 1},
        {68.0f, -36.0f, 2}, {72.0f, 44.0f, 2},
    };
    for (const Def& d : defs) addPickup(d.x, d.z, d.type);
    for (size_t i = 0; i < pickups_.size(); ++i) pickups_[i].phase = static_cast<float>(i) * 0.77f;
}

void Game::addPickup(float x, float z, int type) {
    float px = x, pz = z;
    bool ok = false;
    const float offsets[][2] = {{0, 0}, {1.2f, 0}, {-1.2f, 0}, {0, 1.2f}, {0, -1.2f}, {1.5f, 1.0f}, {-1.5f, 1.0f}, {1.5f, -1.0f}, {-1.5f, -1.0f}};
    for (const auto& o : offsets) {
        const float tx = x + o[0], tz = z + o[1];
        if (tx < -kPlayHalf + 2.0f || tx > kPlayHalf - 2.0f || tz < -kPlayHalf + 2.0f || tz > kPlayHalf - 2.0f) continue;
        if (world_.collides(tx, tz, 0.30f) || isWaterAt(tx, tz)) continue;
        bool tooClose = false;
        for (const Pickup& p : pickups_) {
            if (std::hypot(p.pos.x - tx, p.pos.z - tz) < 1.6f) { tooClose = true; break; }
        }
        if (tooClose) continue;
        px = tx; pz = tz; ok = true;
        break;
    }
    if (!ok) return;
    Pickup p;
    p.pos = {px, walkHeight(px, pz) + 0.86f, pz};
    p.type = type;
    p.active = true;
    p.respawn = 0.0f;
    pickups_.push_back(p);
}

void Game::resetShades() {
    for (int i = 0; i < 8; ++i) {
        Shade& s = shades_[i];
        s.home = kShadeHomes[i];
        s.pos = {s.home.x, walkHeight(s.home.x, s.home.z) + 1.6f, s.home.z};
        s.phase = static_cast<float>(i) * 1.37f;
        s.speed = 2.22f + static_cast<float>(i % 3) * 0.12f;
    }
}

void Game::releasePointers() {
    joyPointer_ = -1;
    lookPointer_ = -1;
    joyMoveX_ = 0.0f;
    joyMoveY_ = 0.0f;
    lookAccumX_ = 0.0f;
    lookAccumY_ = 0.0f;
}

void Game::startRun() {
    runTime_ = 0.0f;
    endRunTime_ = 0.0f;
    victory_ = false;
    litCount_ = 0;
    for (int i = 0; i < kBeaconCount; ++i) { beaconsLit_[i] = false; beaconLitTime_[i] = 0.0f; }
    player_ = PlayerState{};
    player_.pos = {kSpawnX, walkHeight(kSpawnX, kSpawnZ), kSpawnZ};
    player_.yaw = 0.0f;
    player_.pitch = -0.035f;
    for (Pickup& p : pickups_) { p.active = true; p.respawn = 0.0f; }
    shadesActive_ = false;
    wasNight_ = false;
    resetShades();
    nearestBeacon_ = -1;
    nearBeaconLocked_ = false;
    toasts_.clear();
    for (bool& k : keys_) k = false;
    releasePointers();
    mode_ = ScreenMode::Playing;
    updateNearestBeacon();
    updateCamera();
    showToast("REKINDLE THE FOUR STARLANTERNS", 3.6f);
    soundEvents_ |= SND_UI;
}

void Game::restartRun() {
    startRun();
}

void Game::goTitle() {
    mode_ = ScreenMode::Title;
    releasePointers();
    toasts_.clear();
    for (bool& k : keys_) k = false;
    runTime_ = 0.0f;
    victory_ = false;
    litCount_ = 0;
    for (int i = 0; i < kBeaconCount; ++i) beaconsLit_[i] = false;
    saveSettings();
    updateCamera();
}

void Game::continueWandering() {
    mode_ = ScreenMode::Playing;
    releasePointers();
    toasts_.clear();
    showToast("THE LANTERNS KEEP YOU COMPANY", 3.0f);
    updateCamera();
}

void Game::togglePause() {
    if (mode_ == ScreenMode::Playing) {
        mode_ = ScreenMode::Paused;
        releasePointers();
        saveSettings();
    } else if (mode_ == ScreenMode::Paused) {
        mode_ = ScreenMode::Playing;
        releasePointers();
    }
}

void Game::pauseBySystem() {
    if (mode_ == ScreenMode::Playing) {
        mode_ = ScreenMode::Paused;
        releasePointers();
        saveSettings();
    }
}

void Game::showToast(const std::string& text, float ttl) {
    Toast t;
    t.text = text;
    t.ttl = ttl;
    t.total = ttl;
    toasts_.push_back(t);
    if (toasts_.size() > 3) toasts_.erase(toasts_.begin());
}

void Game::updateToasts(float dt) {
    for (Toast& t : toasts_) t.ttl -= dt;
    while (!toasts_.empty() && toasts_.front().ttl <= 0.0f) toasts_.erase(toasts_.begin());
}

void Game::tryMovePlayer(float dx, float dz) {
    const float nx = player_.pos.x + dx, nz = player_.pos.z + dz;
    if (world_.collides(nx, nz, 0.38f)) return;
    if (playerInWaterAt(nx, nz)) return;
    player_.pos.x = nx;
    player_.pos.z = nz;
}

bool Game::playerInWaterAt(float x, float z) const {
    return isWaterAt(x, z);
}

void Game::updateNearestBeacon() {
    nearestBeacon_ = -1;
    nearBeaconLocked_ = false;
    float best = 4.5f;
    for (int i = 0; i < kBeaconCount; ++i) {
        if (beaconsLit_[i]) continue;
        const float d = std::hypot(player_.pos.x - kBeacons[i].x, player_.pos.z - kBeacons[i].z);
        if (d < best) {
            best = d;
            nearestBeacon_ = i;
            nearBeaconLocked_ = kBeacons[i].needsFour && nonHearthLit() < 4;
        }
    }
}

bool Game::inSanctuary() const {
    for (int i = 0; i < kBeaconCount; ++i) {
        if (!beaconsLit_[i]) continue;
        if (std::hypot(player_.pos.x - kBeacons[i].x, player_.pos.z - kBeacons[i].z) < 8.5f) return true;
    }
    return false;
}

void Game::attemptInteract() {
    if (mode_ != ScreenMode::Playing) return;
    updateNearestBeacon();
    const int i = nearestBeacon_;
    if (i < 0) {
        showToast("NO STARLANTERN WITHIN REACH", 1.6f);
        return;
    }
    if (beaconsLit_[i]) return;
    if (kBeacons[i].needsFour && nonHearthLit() < 4) {
        showToast("THE HEARTH IS DORMANT - FOUR STARLANTERNS MUST WAKE", 3.4f);
        soundEvents_ |= SND_UI;
        return;
    }
    beaconsLit_[i] = true;
    ++litCount_;
    beaconLitTime_[i] = sceneTime_;
    player_.qi = std::min(100.0f, player_.qi + 22.0f);
    player_.health = std::min(100.0f, player_.health + 8.0f);
    soundEvents_ |= SND_LIGHT;
    if (i == 4) {
        victory_ = true;
        endRunTime_ = runTime_;
        mode_ = ScreenMode::Ending;
        releasePointers();
        updateCamera();
        soundEvents_ |= SND_WIN;
        return;
    }
    if (nonHearthLit() >= 4) {
        showToast("FOUR LANTERNS BURN - THE HEARTH AWAKENS", 3.6f);
        showToast("RETURN TO THE WRECK", 3.6f);
    } else {
        std::string msg = std::string(kBeacons[i].name) + " AWAKENED";
        showToast(msg.c_str(), 3.0f);
    }
    updateNearestBeacon();
}

int Game::nearestBeaconIndex() const {
    int best = -1;
    float bd = 1e9f;
    const bool readyForHearth = nonHearthLit() >= 4;
    for (int i = 0; i < kBeaconCount; ++i) {
        if (beaconsLit_[i]) continue;
        if (kBeacons[i].needsFour && !readyForHearth) continue;
        const float d = std::hypot(player_.pos.x - kBeacons[i].x, player_.pos.z - kBeacons[i].z);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void Game::updatePickups(float dt) {
    pickupPulse_ += dt;
    for (Pickup& p : pickups_) {
        if (!p.active) {
            p.respawn -= dt;
            if (p.respawn <= 0.0f) { p.active = true; p.respawn = 0.0f; }
            continue;
        }
        const float dx = player_.pos.x - p.pos.x, dz = player_.pos.z - p.pos.z;
        if (dx * dx + dz * dz > 1.45f * 1.45f) continue;
        if (std::fabs((player_.pos.y + 0.9f) - p.pos.y) > 2.8f) continue;
        float* stat = (p.type == 0) ? &player_.hunger : (p.type == 1) ? &player_.water : &player_.qi;
        if (*stat >= 99.0f) continue;
        if (p.type == 0) {
            player_.hunger = std::min(100.0f, player_.hunger + 46.0f);
            showToast("+ GRAIN  //  HUNGER RESTORED", 2.0f);
        } else if (p.type == 1) {
            player_.water = std::min(100.0f, player_.water + 52.0f);
            showToast("+ DEW  //  WATER RESTORED", 2.0f);
        } else {
            player_.qi = std::min(100.0f, player_.qi + 50.0f);
            showToast("+ SPIRIT MOTE  //  QI RESTORED", 2.0f);
        }
        p.active = false;
        p.respawn = 42.0f;
        soundEvents_ |= SND_PICKUP;
    }
}

void Game::updateShades(float dt) {
    const bool sanctuary = inSanctuary();
    for (int i = 0; i < 8; ++i) {
        Shade& s = shades_[i];
        float dx = player_.pos.x - s.pos.x, dz = player_.pos.z - s.pos.z;
        float dist = std::sqrt(dx * dx + dz * dz) + 1e-5f;
        const float detect = player_.lanternOn ? 17.0f : 7.0f;
        Vec3 desired{0.0f, 0.0f, 0.0f};
        bool chasing = dist < detect;
        if (chasing) {
            desired.x += dx / dist;
            desired.z += dz / dist;
        } else {
            const float a = sceneTime_ * 0.22f + s.phase;
            const Vec3 target{s.home.x + std::cos(a * 0.9f + s.phase) * 5.5f, 0.0f,
                              s.home.z + std::sin(a * 1.1f) * 5.5f};
            const float tx = target.x - s.pos.x, tz = target.z - s.pos.z;
            const float tl = std::sqrt(tx * tx + tz * tz) + 1e-5f;
            if (tl > 0.3f) { desired.x += tx / tl * 0.55f; desired.z += tz / tl * 0.55f; }
        }
        // Lit star-lanterns are sanctuaries: shades are pushed out of their halo.
        for (int b = 0; b < kBeaconCount; ++b) {
            if (!beaconsLit_[b]) continue;
            const float bx = s.pos.x - kBeacons[b].x, bz = s.pos.z - kBeacons[b].z;
            const float bd = std::sqrt(bx * bx + bz * bz) + 1e-5f;
            const float halo = 8.4f;
            if (bd < halo) {
                const float push = (halo - bd) / halo * 4.0f;
                desired.x += bx / bd * push;
                desired.z += bz / bd * push;
            }
        }
        const float dl = std::sqrt(desired.x * desired.x + desired.z * desired.z);
        if (dl > 1e-4f) {
            float sp = chasing ? s.speed : s.speed * 0.55f;
            s.pos.x = clampf(s.pos.x + desired.x / dl * sp * dt, -92.0f, 92.0f);
            s.pos.z = clampf(s.pos.z + desired.z / dl * sp * dt, -92.0f, 92.0f);
        }
        s.pos.y = std::max(walkHeight(s.pos.x, s.pos.z), kWaterY + 0.75f) + 1.45f + 0.22f * std::sin(sceneTime_ * 2.1f + s.phase);

        dx = player_.pos.x - s.pos.x;
        dz = player_.pos.z - s.pos.z;
        dist = std::sqrt(dx * dx + dz * dz);
        if (dist < 1.25f && player_.invuln <= 0.0f && !sanctuary) {
            player_.health -= 16.0f;
            player_.invuln = 1.6f;
            player_.hurtFlash = 1.0f;
            soundEvents_ |= SND_HURT;
            showToast("A HOLLOW SHADE TEARS AT YOU", 2.2f);
            const float inv = 1.0f / (dist + 1e-4f);
            tryMovePlayer(dx * inv * 0.85f, 0.0f);
            tryMovePlayer(0.0f, dz * inv * 0.85f);
        }
    }
}

void Game::updatePlaying(float dt) {
    runTime_ += dt;
    float cyclePhase = 0.0f, sunFrac = 0.0f;
    cycleFromRunTime(runTime_, cyclePhase, sunFrac);
    (void)sunFrac;
    const bool night = sunFrac >= 0.5f;

    if (night && !wasNight_) {
        shadesActive_ = true;
        resetShades();
        showToast("NIGHT FALLS - SHADES STIR", 3.2f);
        soundEvents_ |= SND_DUSK;
    } else if (!night && wasNight_) {
        shadesActive_ = false;
        showToast("DAWN BREAKS OVER YAO TAI", 3.2f);
        soundEvents_ |= SND_DAWN;
    }
    wasNight_ = night;

    dayNumberLast_ = dayNumber();

    // ---- Input -------------------------------------------------------------------------
    float inX = joyMoveX_, inY = joyMoveY_;
    if (keys_[KEY_A]) inX -= 1.0f;
    if (keys_[KEY_D]) inX += 1.0f;
    if (keys_[KEY_W] || keys_[KEY_UP]) inY += 1.0f;
    if (keys_[KEY_S] || keys_[KEY_DOWN]) inY -= 1.0f;
    inX = clampf(inX, -1.0f, 1.0f);
    inY = clampf(inY, -1.0f, 1.0f);
    const float mag = std::sqrt(inX * inX + inY * inY);
    if (mag > 1.0f) { inX /= mag; inY /= mag; }

    const float turn = (keys_[KEY_RIGHT] ? 1.0f : 0.0f) - (keys_[KEY_LEFT] ? 1.0f : 0.0f);
    player_.yaw += lookAccumX_ * lookSensitivity_ + turn * 2.0f * dt;
    // Pitch is driven by vertical drags on the right half of the screen.
    player_.pitch += -lookAccumY_ * lookSensitivity_ * 0.85f;
    player_.pitch = clampf(player_.pitch, -1.25f, 1.25f);
    lookAccumX_ = 0.0f;
    lookAccumY_ = 0.0f;

    // ---- Movement ----------------------------------------------------------------------
    const float yaw = player_.yaw;
    const float fx = std::sin(yaw), fz = -std::cos(yaw);
    const float rx = std::cos(yaw), rz = std::sin(yaw);
    float speed = 4.9f;
    if (player_.qi <= 0.0f) speed *= 0.82f;
    const float ox = player_.pos.x, oz = player_.pos.z;
    const float stepX = (rx * inX + fx * inY) * speed * dt;
    const float stepZ = (rz * inX + fz * inY) * speed * dt;
    if (std::fabs(stepX) > 1e-7f) tryMovePlayer(stepX, 0.0f);
    if (std::fabs(stepZ) > 1e-7f) tryMovePlayer(0.0f, stepZ);
    const float mx = player_.pos.x - ox, mz = player_.pos.z - oz;
    const float moved = std::sqrt(mx * mx + mz * mz);
    player_.walked += moved;
    const float targetBlend = (dt > 1e-5f) ? clampf(moved / (dt * 4.0f), 0.0f, 1.0f) : 0.0f;
    player_.moveBlend += (targetBlend - player_.moveBlend) * std::min(1.0f, dt * 10.0f);
    player_.bobPhase += dt * 8.6f * player_.moveBlend;
    player_.pos.y = walkHeight(player_.pos.x, player_.pos.z);

    if (player_.invuln > 0.0f) player_.invuln = std::max(0.0f, player_.invuln - dt);
    if (player_.hurtFlash > 0.0f) player_.hurtFlash = std::max(0.0f, player_.hurtFlash - dt * 2.2f);

    // ---- Pickups, beacons ---------------------------------------------------------------
    updatePickups(dt);
    updateNearestBeacon();

    // ---- Survival -----------------------------------------------------------------------
    const bool sanctuary = inSanctuary();
    player_.hunger = std::max(0.0f, player_.hunger - 0.155f * dt);
    player_.water = std::max(0.0f, player_.water - 0.21f * dt);
    player_.qi = std::max(0.0f, player_.qi - (night ? 0.44f : 0.25f) * dt);
    if (sanctuary) {
        player_.qi = std::min(100.0f, player_.qi + 4.5f * dt);
        player_.health = std::min(100.0f, player_.health + 0.9f * dt);
    }
    float drain = 0.0f;
    if (player_.hunger <= 0.0f) drain += 2.2f;
    if (player_.water <= 0.0f) drain += 3.0f;
    if (player_.qi <= 0.0f) drain += 2.5f;
    if (drain > 0.0f) player_.health -= drain * dt;
    else if (player_.hunger > 35.0f && player_.water > 35.0f && player_.qi > 25.0f && player_.invuln <= 0.0f) {
        player_.health = std::min(100.0f, player_.health + 0.35f * dt);
    }
    player_.health = clampf(player_.health, 0.0f, 100.0f);
    player_.qi = clampf(player_.qi, 0.0f, 100.0f);
    player_.hunger = clampf(player_.hunger, 0.0f, 100.0f);
    player_.water = clampf(player_.water, 0.0f, 100.0f);

    if (shadesActive_) updateShades(dt);

    if (player_.health <= 0.0f) {
        mode_ = ScreenMode::Dead;
        endRunTime_ = runTime_;
        releasePointers();
        soundEvents_ |= SND_DEATH;
        updateCamera();
        return;
    }

    updateCamera();
}

void Game::update(float dt) {
    if (!configured_) return;
    dt = clampf(dt, 0.0f, 0.1f);
    if (mode_ == ScreenMode::Title) {
        sceneTime_ += dt;
        updateToasts(dt);
        updateCamera();
        return;
    }
    if (mode_ == ScreenMode::Playing) {
        sceneTime_ += dt;
        updatePlaying(dt);
        updateToasts(dt);
        return;
    }
    updateToasts(dt);
}

void Game::updateCamera() {
    if (mode_ == ScreenMode::Title) {
        const float t = sceneTime_;
        const float px = 11.0f + 2.2f * std::sin(t * 0.055f);
        const float pz = 36.0f + 1.8f * std::cos(t * 0.047f);
        camPos_ = {px, terrainHeight(px, pz) + 5.15f + 0.25f * std::sin(t * 0.08f), pz};
        const Vec3 target{-2.0f + 1.2f * std::sin(t * 0.045f), terrainHeight(0.0f, 2.0f) + 4.1f, -8.0f};
        camFwd_ = normalize(target - camPos_);
        camRight_ = normalize(cross(camFwd_, Vec3{0.0f, 1.0f, 0.0f}));
        camUp_ = cross(camRight_, camFwd_);
        camYaw_ = std::atan2(camFwd_.x, -camFwd_.z);
        camPitch_ = std::asin(clampf(camFwd_.y, -1.0f, 1.0f));
        camFov_ = 1.06f;
        return;
    }
    camYaw_ = player_.yaw;
    camPitch_ = player_.pitch;
    const float cy = std::cos(camPitch_), sy = std::sin(camPitch_);
    camFwd_ = normalize(Vec3{std::sin(camYaw_) * cy, sy, -std::cos(camYaw_) * cy});
    camRight_ = normalize(cross(camFwd_, Vec3{0.0f, 1.0f, 0.0f}));
    camUp_ = cross(camRight_, camFwd_);
    const float bobY = std::sin(player_.bobPhase * 2.0f) * 0.045f * player_.moveBlend;
    const float bobX = std::sin(player_.bobPhase) * 0.020f * player_.moveBlend;
    camPos_ = {player_.pos.x + camRight_.x * bobX, player_.pos.y + 1.72f + bobY, player_.pos.z + camRight_.z * bobX};
    camFov_ = 1.22f;
}

void Game::computeSun(float cyclePhase, float sunFrac, Vec3& sunDirOut, float& sunHeightOut) const {
    (void)cyclePhase;
    const float az = kTau * sunFrac;
    sunDirOut = normalize(Vec3{std::cos(az) * 0.85f, std::sin(az), -0.30f});
    sunHeightOut = std::sin(az);
}

void Game::computeEnvironment(float aspect, FrameData& out) const {
    (void)aspect;
    float cyclePhase = 0.0f, sunFrac = 0.0f;
    if (mode_ == ScreenMode::Title) {
        sunFrac = 0.462f + 0.006f * std::sin(sceneTime_ * 0.04f);
        cyclePhase = sunFrac;
    } else {
        cycleFromRunTime(runTime_, cyclePhase, sunFrac);
    }
    Vec3 sunDir;
    float sunHeight = 0.0f;
    computeSun(cyclePhase, sunFrac, sunDir, sunHeight);
    out.sunDir = sunDir;
    out.sunHeight = sunHeight;

    const float sstepDay = smoothstepf(-0.16f, 0.24f, sunHeight);
    const float dusk = std::exp(-std::pow((sunHeight - 0.015f) / 0.17f, 2.0f));
    const float dayLight = smoothstepf(-0.04f, 0.20f, sunHeight);
    const float dayWarm = smoothstepf(0.02f, 0.35f, sunHeight);
    out.sunColor = {lerpf(1.0f, 1.0f, dayWarm), lerpf(0.50f, 0.93f, dayWarm), lerpf(0.32f, 0.80f, dayWarm)};
    out.sunIntensity = 1.05f * dayLight;

    const float night = 1.0f - smoothstepf(-0.10f, 0.10f, sunHeight);
    out.nightFactor = night;
    const Vec3 ambNight{0.135f, 0.160f, 0.285f};
    const Vec3 ambDay{0.46f, 0.50f, 0.55f};
    const Vec3 ambDusk{0.40f, 0.30f, 0.38f};
    out.ambient = lerp(ambNight, ambDay, sstepDay);
    out.ambient = lerp(out.ambient, ambDusk, dusk * 0.35f);

    const Vec3 nightHz{0.085f, 0.115f, 0.200f};
    const Vec3 dayHz{0.930f, 0.745f, 0.600f};
    const Vec3 duskHz{0.960f, 0.415f, 0.430f};
    Vec3 hz = lerp(nightHz, dayHz, smoothstepf(-0.15f, 0.20f, sunHeight));
    hz = lerp(hz, duskHz, dusk * 0.82f);
    out.fogColor = hz;

    switch (resolvedQuality_) {
        case kQualityLow:
            out.fogDensity = 0.0160f; out.viewDistance = 72.0f; break;
        case kQualityDream:
            out.fogDensity = 0.0085f; out.viewDistance = 137.0f; break;
        case kQualityBalanced:
        default:
            out.fogDensity = 0.0115f; out.viewDistance = 101.0f; break;
    }
}

void Game::buildFrame(FrameData& out, float aspect) {
    updateCamera();
    out = FrameData{};
    out.aspect = aspect;
    out.cameraPos = camPos_;
    out.forward = camFwd_;
    out.right = camRight_;
    out.up = camUp_;
    out.time = sceneTime_;
    const Mat4 proj = perspectiveVulkan(camFov_, aspect, 0.08f, 250.0f);
    const Mat4 view = lookAt(camPos_, camPos_ + camFwd_, Vec3{0.0f, 1.0f, 0.0f});
    out.viewProj = proj * view;
    computeEnvironment(aspect, out);

    int slot = 0;
    if (mode_ == ScreenMode::Title) {
        // Cinematic fill lights: warm paper-lantern glow spilling from the courtyard and gate.
        out.lightPos[slot] = {0.0f, terrainHeight(0.0f, 2.0f) + 3.2f, 2.0f};
        out.lightColor[slot] = v3hex(0xffb26a);
        out.lightIntensity[slot] = 0.85f;
        out.lightRadius[slot] = 26.0f;
        ++slot;
        out.lightPos[slot] = {0.0f, terrainHeight(0.0f, 24.0f) + 4.2f, 24.0f};
        out.lightColor[slot] = v3hex(0xff9a5e);
        out.lightIntensity[slot] = 0.75f;
        out.lightRadius[slot] = 18.0f;
        ++slot;
        out.lightPos[slot] = {8.0f, terrainHeight(8.0f, 10.0f) + 3.0f, 10.0f};
        out.lightColor[slot] = v3hex(0xffc27a);
        out.lightIntensity[slot] = 0.55f;
        out.lightRadius[slot] = 14.0f;
        ++slot;
    } else {
        if (player_.lanternOn && mode_ != ScreenMode::Dead) {
            out.lightPos[slot] = camPos_ + camFwd_ * 0.35f + camRight_ * 0.32f - camUp_ * 0.30f;
            out.lightColor[slot] = v3hex(0xffb86a);
            out.lightIntensity[slot] = (out.nightFactor > 0.4f) ? 1.15f : 0.72f;
            out.lightRadius[slot] = (out.nightFactor > 0.4f) ? 13.5f : 10.5f;
            ++slot;
        }
        for (int i = 0; i < kBeaconCount && slot < kMaxLights; ++i) {
            if (!beaconsLit_[i]) continue;
            out.lightPos[slot] = beaconCorePosition(i);
            out.lightColor[slot] = v3hex(0xffc46e);
            out.lightIntensity[slot] = 1.05f + 0.08f * std::sin(sceneTime_ * 3.1f + i * 1.7f);
            out.lightRadius[slot] = 12.0f;
            ++slot;
        }
        for (int i = 0; i < kBeaconCount; ++i) beaconOrbPos_[i] = beaconCorePosition(i);
    }

    buildDynamicMesh(sceneTime_, out.nightFactor);
    out.dynamicVertices = &dynamicVerts_;
}

// ---------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------

int Game::findButtonAt(float x, float y) const {
    for (auto it = buttons_.rbegin(); it != buttons_.rend(); ++it) {
        if (it->rect.contains(x, y)) return it->id;
    }
    return BTN_NONE;
}

void Game::touchDown(int pointerId, float x, float y) {
    if (mode_ == ScreenMode::Title || mode_ == ScreenMode::Paused || mode_ == ScreenMode::Dead || mode_ == ScreenMode::Ending) {
        const int id = findButtonAt(x, y);
        if (id != BTN_NONE) activateButton(id);
        return;
    }
    const int id = findButtonAt(x, y);
    if (id != BTN_NONE) {
        activateButton(id);
        return;
    }
    if (mode_ != ScreenMode::Playing) return;
    if (x < static_cast<float>(screenW_) * 0.46f) {
        if (joyPointer_ == -1) {
            joyPointer_ = pointerId;
            joyOriginX_ = x; joyOriginY_ = y;
            joyMoveX_ = 0.0f; joyMoveY_ = 0.0f;
        }
    } else if (lookPointer_ == -1) {
        lookPointer_ = pointerId;
        lastLookX_ = x; lastLookY_ = y;
    }
}

void Game::touchMove(int pointerId, float x, float y) {
    if (mode_ != ScreenMode::Playing) return;
    if (pointerId == joyPointer_) {
        const float dx = x - joyOriginX_, dy = y - joyOriginY_;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > joystickRadius_) {
            joyMoveX_ = dx / len;
            joyMoveY_ = -dy / len;
        } else if (len < joystickRadius_ * 0.12f) {
            joyMoveX_ = 0.0f; joyMoveY_ = 0.0f;
        } else {
            joyMoveX_ = dx / joystickRadius_;
            joyMoveY_ = -dy / joystickRadius_;
        }
    } else if (pointerId == lookPointer_) {
        lookAccumX_ += x - lastLookX_;
        lookAccumY_ += y - lastLookY_;
        lastLookX_ = x;
        lastLookY_ = y;
    }
}

void Game::touchUp(int pointerId, float x, float y) {
    (void)x; (void)y;
    if (pointerId == joyPointer_) {
        joyPointer_ = -1;
        joyMoveX_ = 0.0f;
        joyMoveY_ = 0.0f;
    } else if (pointerId == lookPointer_) {
        lookPointer_ = -1;
    }
}

void Game::touchCancel() {
    releasePointers();
}

void Game::activateButton(int id) {
    soundEvents_ |= SND_UI;
    switch (id) {
        case BTN_START: startRun(); break;
        case BTN_TITLE_QUALITY: cycleQuality(); break;
        case BTN_TITLE_SOUND: toggleSound(); break;
        case BTN_PAUSE: if (mode_ == ScreenMode::Playing) togglePause(); break;
        case BTN_LAMP:
            if (mode_ == ScreenMode::Playing) {
                player_.lanternOn = !player_.lanternOn;
                showToast(player_.lanternOn ? "LANTERN OPEN" : "LANTERN VEILED - SHADES CANNOT SEE YOU FAR", 2.2f);
            }
            break;
        case BTN_INTERACT: attemptInteract(); break;
        case BTN_RESUME: if (mode_ == ScreenMode::Paused) togglePause(); break;
        case BTN_P_QUALITY: cycleQuality(); break;
        case BTN_P_SOUND: toggleSound(); break;
        case BTN_P_RESTART: startRun(); break;
        case BTN_P_TITLE: goTitle(); break;
        case BTN_DEAD_RETRY: restartRun(); break;
        case BTN_DEAD_TITLE: goTitle(); break;
        case BTN_END_CONTINUE: if (mode_ == ScreenMode::Ending) continueWandering(); break;
        case BTN_END_NEW: startRun(); break;
        case BTN_END_TITLE: goTitle(); break;
        default: break;
    }
}

void Game::keyDown(GameKey key) {
    if (key < 0 || key >= KEY_COUNT) return;
    const bool wasDown = keys_[key];
    keys_[key] = true;
    if (wasDown) return;
    if (key == KEY_ESCAPE || key == KEY_P) {
        if (mode_ == ScreenMode::Playing || mode_ == ScreenMode::Paused) togglePause();
        return;
    }
    if (key == KEY_BACK) {
        onBack();
        return;
    }
    if (key == KEY_SPACE || key == KEY_ENTER) {
        if (mode_ == ScreenMode::Title) startRun();
        else if (mode_ == ScreenMode::Playing) attemptInteract();
        else if (mode_ == ScreenMode::Paused) togglePause();
        else if (mode_ == ScreenMode::Dead) restartRun();
        else if (mode_ == ScreenMode::Ending) continueWandering();
    }
}

void Game::keyUp(GameKey key) {
    if (key >= 0 && key < KEY_COUNT) keys_[key] = false;
}

bool Game::onBack() {
    if (mode_ == ScreenMode::Playing) { togglePause(); return true; }
    if (mode_ == ScreenMode::Paused) { togglePause(); return true; }
    if (mode_ == ScreenMode::Ending || mode_ == ScreenMode::Dead) { goTitle(); return true; }
    return false;
}

void Game::debugSetPlayerXZ(float x, float z) {
    player_.pos.x = x;
    player_.pos.z = z;
    player_.pos.y = walkHeight(x, z);
    updateNearestBeacon();
}

void Game::debugSetStats(float health, float qi, float hunger, float water) {
    player_.health = health; player_.qi = qi; player_.hunger = hunger; player_.water = water;
}

void Game::debugForceNight(bool night) {
    if (night) runTime_ = 268.0f;   // cycle 292s: deep night, sun well below horizon
    else runTime_ = 40.0f;          // morning
    wasNight_ = false;
    shadesActive_ = false;
}

void Game::debugInteract() {
    attemptInteract();
}

}  // namespace guchen
