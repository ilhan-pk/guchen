// GUCHEN - title screen and in-game HUD (drawn at crisp device resolution atop the pixel scene).
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace guchen {
namespace {

const Color kInk = rgb(0x07121a);
const Color kPaper = rgb(0xf2e7d0);
const Color kGold = rgb(0xf3c56b);
const Color kRed = rgb(0xe25a47);
const Color kJade = rgb(0x7fd3bb);
const Color kDim = rgb(0x9fb3ad);
const Color kPink = rgb(0xf08bb0);

}  // namespace

void Game::drawTitleUi(UiCanvas& ui) {
    const float W = ui.width, H = ui.height, u = ui.unit;
    const int ps = ui.scale;
    auto V = [u](float v) { return v * u; };

    // Soft darkening on the left so the title stays readable over the live diorama.
    ui.rect(0.0f, 0.0f, W, H, withAlpha(rgb(0x050b12), 0.16f));
    ui.rect(0.0f, 0.0f, W * 0.50f, H, withAlpha(rgb(0x050b12), 0.30f));
    ui.rect(0.0f, 0.0f, W * 0.30f, H, withAlpha(rgb(0x050b12), 0.22f));

    // Eyebrow.
    ui.rect(V(40), V(27), V(3), V(9), kGold);
    ui.text(V(48), V(27), "A DREAMCORE SURVIVAL TALE", withAlpha(kPaper, 0.86f), ps);

    // Logo: GUCHEN + 孤辰.
    const int titleScale = ps * 5;
    const float titleX = V(38), titleY = V(44);
    ui.text(titleX + V(1.2f), titleY + V(2.2f), "GUCHEN", withAlpha(rgb(0x03070b), 0.7f), titleScale);
    ui.text(titleX, titleY, "GUCHEN", kPaper, titleScale);
    const float gw = ui.textWidth("GUCHEN", titleScale);
    const float cjkScale = static_cast<float>(ps) * 2.5f;
    const float cjkX = titleX + gw + V(10);
    ui.cjkText(cjkX + V(1.2f), titleY + V(1.2f) + V(2.0f), "孤辰", withAlpha(rgb(0x03070b), 0.7f), cjkScale);
    ui.cjkText(cjkX, titleY + V(1.2f), "孤辰", kGold, cjkScale);

    // Divider and subtitle.
    ui.rect(V(40), V(94), V(118), V(1.4f), withAlpha(kGold, 0.9f));
    ui.rect(V(158), V(94), V(6), V(1.4f), withAlpha(kJade, 0.9f));
    ui.text(V(40), V(101), "THE LAST LANTERN", kPaper, ps * 2);
    const float subW = ui.textWidth("THE LAST LANTERN", ps * 2);
    ui.cjkText(V(40) + subW + V(10), V(102), "守灯人", kJade, static_cast<float>(ps) * 0.85f);

    // Short pitch, word-wrapped and centred under the logo block.
    const float paraCenter = V(40) + V(142);
    drawParagraph(ui, paraCenter, V(132), V(284),
                  "Wake on Yao Tai, a planet of silent lanterns. Kindle the four star-lanterns before nightfall, "
                  "then wake the hearth at your wreck.",
                  withAlpha(kPaper, 0.92f), ps, 1.55f);

    // Menu.
    const float bx = paraCenter;
    float by = V(184);
    drawButton(ui, BTN_START, bx, by, "START JOURNEY", ps, true, V(284));
    by += V(27);
    const std::string ql = std::string("QUALITY: ") + qualityLabel();
    drawButton(ui, BTN_TITLE_QUALITY, bx, by, ql.c_str(), ps, false, V(284));
    by += V(27);
    drawButton(ui, BTN_TITLE_SOUND, bx, by, soundOn_ ? "SOUND: ON" : "SOUND: OFF", ps, false, V(284));

    // Controls crib sheet, bottom-left. Shrinks on narrower (4:3) screens so it never overflows.
    const char* crib1 = "WASD / ARROWS  MOVE     DRAG  LOOK     SPACE  KINDLE";
    const char* crib2 = "TOUCH: LEFT SIDE JOYSTICK  /  RIGHT SIDE DRAG LOOK";
    int cribPs = ps;
    while (cribPs > 1 && (ui.textWidth(crib1, cribPs) > W - V(64) || ui.textWidth(crib2, cribPs) > W - V(64))) {
        --cribPs;
    }
    ui.text(V(40), H - V(34), crib1, withAlpha(kPaper, 0.78f), cribPs);
    ui.text(V(40), H - V(21), crib2, withAlpha(kDim, 0.82f), cribPs);

    // Top-right badge.
    const char* badge = "NATIVE VULKAN  //  V1.0";
    ui.text(W - V(20) - ui.textWidth(badge, ps), V(20), badge, withAlpha(kGold, 0.72f), ps);
}

void Game::drawHudUi(UiCanvas& ui) {
    const float W = ui.width, H = ui.height, u = ui.unit;
    const int ps = ui.scale;
    auto V = [u](float v) { return v * u; };
    const float t = sceneTime_;
    const float px = std::max(1.0f, u * 0.5f);

    const bool night = sunHeightNow() < 0.0f;

    // ---- Survival stats, top-left -----------------------------------------------------------
    {
        const float x = V(14), y = V(12), w = V(136), h = V(80);
        ui.panel({x, y, w, h}, withAlpha(kInk, 0.74f), withAlpha(rgb(0x8fb3a8), 0.38f), px);
        ui.text(x + V(8), y + V(6), "KEEPER", kGold, ps);
        const char* tag = night ? "NIGHT" : "DAYLIGHT";
        ui.text(x + w - V(8) - ui.textWidth(tag, ps), y + V(6), tag, withAlpha(night ? kPink : kJade, 0.85f), ps);

        struct Row { int icon; const char* label; float frac; Color col; };
        const Row rows[4] = {
            {ICON_HEART, "LIFE", player_.health / 100.0f, rgb(0xe8564a)},
            {ICON_QI, "QI", player_.qi / 100.0f, rgb(0x7fd3bb)},
            {ICON_FOOD, "HUNGER", player_.hunger / 100.0f, rgb(0xe9b45c)},
            {ICON_WATER, "WATER", player_.water / 100.0f, rgb(0x6fb7e8)},
        };
        float ry = y + V(18.5f);
        for (const Row& r : rows) {
            const float f = clampf(r.frac, 0.0f, 1.0f);
            Color ic = r.col;
            if (f < 0.25f) {
                const float blink = 0.55f + 0.45f * std::sin(t * 7.0f);
                ic = mixColor(r.col, kRed, 0.35f + 0.35f * blink);
            }
            ui.icon(r.icon, x + V(8), ry, V(9), ic);
            ui.text(x + V(20), ry + V(0.5f), r.label, withAlpha(kPaper, f < 0.25f ? 0.95f : 0.78f), ps);
            const float bx = x + V(72), bw = V(56), bh = V(5);
            const float byy = ry + V(1.6f);
            ui.rect(bx, byy, bw, bh, withAlpha(rgb(0x1a2932), 0.95f));
            ui.rect(bx, byy, bw * f, bh, ic);
            ui.rect(bx + bw * 0.25f - V(0.2f), byy, V(0.4f), bh, withAlpha(kInk, 0.75f));
            ui.rect(bx + bw * 0.50f - V(0.2f), byy, V(0.4f), bh, withAlpha(kInk, 0.75f));
            ui.rect(bx + bw * 0.75f - V(0.2f), byy, V(0.4f), bh, withAlpha(kInk, 0.75f));
            ry += V(14.5f);
        }
    }

    // ---- Star-lantern tracker, top-centre -----------------------------------------------------
    {
        const float w = V(240), h = V(40);
        const float statsRight = V(14) + V(136);
        const float dayLeft = W - V(14) - V(24) - V(6) - V(152);
        // On narrow (4:3) screens the top row cannot fit all three panels: stack the tracker
        // just below the survival panel instead of overlapping it.
        const bool stackTracker = statsRight + V(8) + w > dayLeft - V(8);
        const float x = W * 0.5f - w * 0.5f;
        const float y = stackTracker ? V(12) + V(80) + V(8) : V(12);
        ui.panel({x, y, w, h}, withAlpha(kInk, 0.74f), withAlpha(rgb(0x8fb3a8), 0.38f), px);
        const float gap = w / 5.0f;
        const float cy = y + V(13.5f);
        ui.rect(x + gap * 0.5f, cy - V(0.5f), gap * 4.0f, V(1.0f), withAlpha(rgb(0x8fb3a8), 0.28f));
        const int nonHearth = nonHearthLit();
        for (int i = 0; i < kBeaconCount; ++i) {
            const float cx = x + gap * (static_cast<float>(i) + 0.5f);
            const bool lit = beaconsLit_[i];
            const bool locked = kBeacons[i].needsFour && nonHearth < 4;
            Color c = lit ? kGold : (locked ? rgb(0x66717e) : rgb(0xb9cfc7));
            if (!lit && !locked && kBeacons[i].needsFour) c = kGold;
            if (!lit && !locked && !kBeacons[i].needsFour && i == nearestBeacon_) c = kPaper;
            const float glowA = lit ? (0.36f + 0.10f * std::sin(t * 3.0f + static_cast<float>(i))) : (locked ? 0.12f : 0.20f);
            ui.icon(ICON_CIRCLE, cx - V(8), cy - V(8), V(16), withAlpha(c, glowA));
            if (locked) {
                ui.icon(ICON_LOCK, cx - V(5), cy - V(5), V(10), withAlpha(c, 0.9f));
            } else {
                ui.icon(ICON_LANTERN, cx - V(6), cy - V(6), V(12), c);
                if (lit) ui.icon(ICON_STAR, cx + V(3), cy - V(10), V(6), rgb(0xfff3c4));
            }
        }
        ui.textCentered(W * 0.5f, y + V(23.5f), objectiveLine().c_str(), night ? rgb(0xffd98a) : kPaper, ps);
    }

    // ---- Day / time-of-day panel + pause button, top-right --------------------------------------
    {
        const float pauseS = V(24);
        const UiRect pr{W - V(14) - pauseS, V(12), pauseS, pauseS};
        ui.panel(pr, withAlpha(kInk, 0.80f), withAlpha(rgb(0x8fb3a8), 0.45f), px);
        ui.icon(ICON_PAUSE, pr.x + pr.w * 0.5f - V(6), pr.y + pr.h * 0.5f - V(6), V(12), kPaper);
        ui.buttons.push_back({BTN_PAUSE, pr});

        const float tw = V(152), th = V(24);
        const float tx = pr.x - V(6) - tw, ty = V(12);
        ui.panel({tx, ty, tw, th}, withAlpha(kInk, 0.80f), withAlpha(rgb(0x8fb3a8), 0.38f), px);
        ui.icon(night ? ICON_STAR : ICON_RING, tx + V(6), ty + V(7), V(10), night ? rgb(0xc9d6ff) : kGold);
        char dayBuf[24];
        std::snprintf(dayBuf, sizeof(dayBuf), "DAY %d", dayNumber());
        ui.text(tx + V(19), ty + V(8), dayBuf, kPaper, ps);
        const std::string tod = timeOfDayLabel();
        ui.text(tx + tw - V(6) - ui.textWidth(tod.c_str(), ps), ty + V(8), tod.c_str(), night ? rgb(0xc9d6ff) : kGold, ps);
    }

    // ---- Sanctuary / beacon prompts ---------------------------------------------------------
    if (inSanctuary()) {
        const float a = 0.72f + 0.28f * std::sin(t * 2.4f);
        const char* s = "-- SANCTUARY --";
        ui.textCentered(W * 0.5f, V(56), s, withAlpha(kGold, a), ps);
    }
    if (nearestBeacon_ >= 0) {
        const char* msg = nearBeaconLocked_
                              ? "HEARTH DORMANT - KINDLE THE FOUR STARLANTERNS FIRST"
                              : (kBeacons[nearestBeacon_].needsFour ? "THE HEARTH ANSWERS - KINDLE IT"
                                                                     : "STARLANTERN WITHIN REACH - KINDLE IT");
        const float tw = ui.textWidth(msg, ps) + V(14);
        const float y = H - V(92);
        ui.panel({W * 0.5f - tw * 0.5f, y, tw, V(8) + V(6)}, withAlpha(kInk, 0.78f), withAlpha(kGold, 0.45f), px);
        ui.text(W * 0.5f - tw * 0.5f + V(7), y + V(3), msg, nearBeaconLocked_ ? kPink : kGold, ps);
    }

    // ---- Touch controls -------------------------------------------------------------------------
    const float bh = (8.0f * static_cast<float>(ps)) / u + 12.0f;  // virtual units, matches drawButton
    const float btnW = V(150);
    const float btnCx = W - V(14) - btnW * 0.5f;
    float nextY = H - V(14) - V(bh);
    drawButton(ui, BTN_LAMP, btnCx, nextY, player_.lanternOn ? "LAMP: LIT" : "LAMP: VEILED", ps, false, btnW);
    if (nearestBeacon_ >= 0) {
        const char* label = nearBeaconLocked_ ? "HEARTH LOCKED"
                            : (kBeacons[nearestBeacon_].needsFour ? "KINDLE HEARTH" : "KINDLE LANTERN");
        const float y2 = nextY - V(6) - V(bh);
        drawButton(ui, BTN_INTERACT, btnCx, y2, label, ps, !nearBeaconLocked_, btnW);
    }

    // Joystick: resting hint, then live stick while the left thumb is down.
    {
        const float r = joystickRadius_;
        if (joyPointer_ >= 0) {
            ui.icon(ICON_RING, joyOriginX_ - r, joyOriginY_ - r, r * 2.0f, withAlpha(kPaper, 0.45f));
            const float kx = joyOriginX_ + joyMoveX_ * r, ky = joyOriginY_ - joyMoveY_ * r;
            const float kr = r * 0.30f;
            ui.icon(ICON_CIRCLE, kx - kr, ky - kr, kr * 2.0f, withAlpha(kGold, 0.72f));
        } else {
            const float hx = V(22) + r, hy = H - V(22) - r;
            ui.icon(ICON_RING, hx - r, hy - r, r * 2.0f, withAlpha(kPaper, 0.13f));
            ui.icon(ICON_CIRCLE, hx - r * 0.24f, hy - r * 0.24f, r * 0.48f, withAlpha(kPaper, 0.12f));
        }
    }

    // ---- Feedback overlays ---------------------------------------------------------------------
    if (player_.hurtFlash > 0.0f) {
        ui.rect(0.0f, 0.0f, W, H, withAlpha(rgb(0xd84a3a), 0.24f * clampf(player_.hurtFlash, 0.0f, 1.0f)));
    }
    if (player_.health < 30.0f) {
        const float k = 1.0f - clampf(player_.health / 30.0f, 0.0f, 1.0f);
        const float a = (0.16f + 0.12f * std::sin(t * 5.0f)) * k;
        const float edge = V(7);
        ui.rect(0.0f, 0.0f, W, edge, withAlpha(rgb(0xb42a2e), a));
        ui.rect(0.0f, H - edge, W, edge, withAlpha(rgb(0xb42a2e), a));
        ui.rect(0.0f, edge, edge, H - 2.0f * edge, withAlpha(rgb(0xb42a2e), a));
        ui.rect(W - edge, edge, edge, H - 2.0f * edge, withAlpha(rgb(0xb42a2e), a));
    }

    drawToasts(ui, H * 0.66f);
}

}  // namespace guchen
