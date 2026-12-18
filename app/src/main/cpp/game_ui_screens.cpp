// GUCHEN - pause, death and victory screens, toasts, text helpers and buildUi dispatch.
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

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

// ---------------------------------------------------------------------------------------------
// Shared widgets (coordinates are framebuffer pixels; HUD code computes them from layout units)
// ---------------------------------------------------------------------------------------------

bool Game::drawButton(UiCanvas& ui, int id, float centerX, float y, const char* label, int fontScale,
                      bool primary, float minWidth) {
    const float u = ui.unit;
    const float tw = ui.textWidth(label, fontScale);
    const float padX = 12.0f * u;
    const float w = std::max(minWidth, tw + padX * 2.0f);
    const float h = 8.0f * fontScale + 12.0f * u;
    const UiRect r{centerX - w * 0.5f, y, w, h};
    const Color fill = primary ? rgb(0xa8392f, 0.94f) : rgb(0x0c1922, 0.88f);
    const Color border = primary ? rgb(0xf3c56b, 0.96f) : rgb(0x6f918b, 0.68f);
    const Color textCol = primary ? rgb(0xfff2da) : rgb(0xdfe8dd);
    ui.panel(r, fill, border, std::max(1.0f, u * 0.5f));
    if (primary) {
        ui.rect(r.x + 4.0f * u, r.y + 3.5f * u, 2.0f * u, r.h - 7.0f * u, withAlpha(kGold, 0.9f));
        ui.icon(ICON_STAR, r.x + 8.0f * u, r.y + 3.5f * u, 5.0f * u, withAlpha(rgb(0xfff2c8), 0.85f));
    }
    ui.text(r.x + (w - tw) * 0.5f + (primary ? 2.0f * u : 0.0f),
            r.y + (h - 8.0f * static_cast<float>(fontScale)) * 0.5f, label, textCol, fontScale);
    ui.buttons.push_back({id, r});
    return true;
}

float Game::drawParagraph(UiCanvas& ui, float centerX, float y, float maxWidth, const std::string& text,
                          Color c, int fontScale, float lineGap) {
    const float lineH = 8.0f * static_cast<float>(fontScale) * lineGap;
    std::vector<std::string> lines;
    std::string line, word;
    auto pushWord = [&]() {
        if (word.empty()) return;
        const std::string candidate = line.empty() ? word : (line + " " + word);
        if (ui.textWidth(candidate.c_str(), fontScale) > maxWidth && !line.empty()) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char ch : text) {
        if (ch == '\n') {
            pushWord();
            lines.push_back(line);
            line.clear();
        } else if (ch == ' ') {
            pushWord();
        } else {
            word.push_back(ch);
        }
    }
    pushWord();
    if (!line.empty()) lines.push_back(line);

    float cy = y;
    for (const std::string& l : lines) {
        ui.textCentered(centerX, cy, l.c_str(), c, fontScale);
        cy += lineH;
    }
    return cy;
}

void Game::drawToasts(UiCanvas& ui, float centerY) {
    const float W = ui.width, u = ui.unit;
    const int ps = ui.scale;
    const float px = std::max(1.0f, u * 0.5f);
    float y = centerY;
    for (int i = static_cast<int>(toasts_.size()) - 1; i >= 0; --i) {
        const Toast& t = toasts_[static_cast<size_t>(i)];
        const float fadeIn = 0.25f;
        const float a = clampf(t.ttl / 0.55f, 0.0f, 1.0f) * clampf((t.total - t.ttl) / fadeIn, 0.0f, 1.0f);
        const float th = 8.0f * static_cast<float>(ps) + 7.0f * u;
        const float tw = ui.textWidth(t.text.c_str(), ps);
        const float rw = tw + 16.0f * u;
        const float rx = W * 0.5f - rw * 0.5f;
        ui.panel({rx, y, rw, th}, withAlpha(kInk, 0.80f * a), withAlpha(kGold, 0.52f * a), px);
        ui.rect(rx, y, 2.0f * u, th, withAlpha(kGold, 0.85f * a));
        ui.text(rx + 8.0f * u, y + 3.5f * u, t.text.c_str(), withAlpha(kPaper, a), ps);
        y -= (th + 4.0f * u);
    }
}

std::string Game::formatRunTime(float seconds) const {
    char buf[32];
    const int total = std::max(0, static_cast<int>(seconds));
    const int h = total / 3600;
    const int m = (total / 60) % 60;
    const int s = total % 60;
    if (h > 0) std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", h, m, s);
    else std::snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
    return buf;
}

std::string Game::timeOfDayLabel() const {
    if (mode_ == ScreenMode::Title) return "DUSK";
    const float cycle = std::fmod(runTime_ + 24.0f, 360.0f);
    const float sf = (cycle < 216.0f) ? (cycle / 216.0f) * 0.5f
                                      : 0.5f + ((cycle - 216.0f) / 144.0f) * 0.5f;
    if (sf < 0.06f) return "SUNRISE";
    if (sf < 0.19f) return "MORNING";
    if (sf < 0.31f) return "MIDDAY";
    if (sf < 0.43f) return "AFTERNOON";
    if (sf < 0.53f) return "DUSK";
    if (sf < 0.62f) return "TWILIGHT";
    if (sf < 0.88f) return "NIGHT";
    return "DEEP NIGHT";
}

std::string Game::objectiveLine() const {
    if (beaconsLit_[4]) return "ALL FIVE LANTERNS BURN";
    if (nonHearthLit() >= 4) return "WAKE THE HEARTH AT THE WRECK";
    return "LIGHT THE STARLANTERNS  " + std::to_string(std::min(4, nonHearthLit())) + " / 4";
}

// ---------------------------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------------------------

void Game::drawPauseUi(UiCanvas& ui) {
    const float W = ui.width, H = ui.height, u = ui.unit;
    const int ps = ui.scale;
    auto V = [u](float v) { return v * u; };
    const float px = std::max(1.0f, u * 0.5f);

    ui.rect(0.0f, 0.0f, W, H, withAlpha(rgb(0x040a11), 0.62f));
    const float pw = V(340), ph = V(238);
    const float x = W * 0.5f - pw * 0.5f, y = V(38);
    ui.panel({x, y, pw, ph}, withAlpha(rgb(0x0a1720), 0.93f), withAlpha(kGold, 0.55f), px);
    ui.rect(x + V(10), y + V(8), pw - V(20), V(0.5f), withAlpha(kGold, 0.30f));

    ui.textCentered(W * 0.5f, V(46), "PAUSED", kPaper, ps * 2);
    ui.textCentered(W * 0.5f, V(65), "THE LANTERN WAITS", withAlpha(kGold, 0.86f), ps);

    char sum1[96], sum2[96];
    std::snprintf(sum1, sizeof(sum1), "DAY %d  //  %s", dayNumber(), timeOfDayLabel().c_str());
    std::snprintf(sum2, sizeof(sum2), "STARLANTERNS %d / 5    JOURNEY %s", litCount_, formatRunTime(runTime_).c_str());
    ui.textCentered(W * 0.5f, V(80), sum1, withAlpha(kPaper, 0.82f), ps);
    ui.textCentered(W * 0.5f, V(90), sum2, withAlpha(kDim, 0.92f), ps);

    const float cx = W * 0.5f;
    float by = V(104);
    const std::string ql = std::string("QUALITY: ") + qualityLabel();
    drawButton(ui, BTN_RESUME, cx, by, "RESUME", ps, true, V(232));
    by += V(26);
    drawButton(ui, BTN_P_QUALITY, cx, by, ql.c_str(), ps, false, V(232));
    by += V(26);
    drawButton(ui, BTN_P_SOUND, cx, by, soundOn_ ? "SOUND: ON" : "SOUND: OFF", ps, false, V(232));
    by += V(26);
    drawButton(ui, BTN_P_RESTART, cx, by, "RESTART RUN", ps, false, V(232));
    by += V(26);
    drawButton(ui, BTN_P_TITLE, cx, by, "TITLE SCREEN", ps, false, V(232));

    ui.textCentered(cx, V(238), "ESC / BACK TO RESUME", withAlpha(kDim, 0.80f), ps);

    ui.textCentered(cx, V(284), "WASD / ARROWS MOVE     DRAG OR A/D LOOK     SPACE KINDLES",
                    withAlpha(kPaper, 0.74f), ps);
    ui.textCentered(cx, V(296), "NIGHT: PRESS LAMP TO VEIL YOUR LIGHT AND HIDE FROM SHADES",
                    withAlpha(kDim, 0.78f), ps);
}

void Game::drawDeadUi(UiCanvas& ui) {
    const float W = ui.width, H = ui.height, u = ui.unit;
    const int ps = ui.scale;
    auto V = [u](float v) { return v * u; };
    const float px = std::max(1.0f, u * 0.5f);

    ui.rect(0.0f, 0.0f, W, H, withAlpha(rgb(0x12060b), 0.72f));
    const float pw = V(350), ph = V(222);
    const float x = W * 0.5f - pw * 0.5f, y = V(66);
    ui.panel({x, y, pw, ph}, withAlpha(rgb(0x140a12), 0.94f), withAlpha(kPink, 0.45f), px);

    ui.textCentered(W * 0.5f, V(80), "THE NIGHT TOOK YOU", rgb(0xff8b7a), ps * 2);
    ui.cjkCentered(W * 0.5f, V(100), "长夜", withAlpha(kPink, 0.9f), static_cast<float>(ps) * 1.25f);

    const std::string s1 = "DAY " + std::to_string(dayNumber()) + "  //  JOURNEY " + formatRunTime(endRunTime_);
    const std::string s2 = "STARLANTERNS LIT  " + std::to_string(litCount_) + " / 5";
    ui.textCentered(W * 0.5f, V(128), s1.c_str(), kPaper, ps);
    ui.textCentered(W * 0.5f, V(140), s2.c_str(), kGold, ps);

    drawParagraph(ui, W * 0.5f, V(158), V(310),
                  "Rest inside a lit lantern's glow to heal. Grain, dew and spirit motes wait along the paths.",
                  withAlpha(kDim, 0.92f), ps, 1.5f);

    const float cx = W * 0.5f;
    drawButton(ui, BTN_DEAD_RETRY, cx, V(196), "TRY AGAIN", ps, true, V(200));
    drawButton(ui, BTN_DEAD_TITLE, cx, V(224), "TITLE SCREEN", ps, false, V(200));
    ui.textCentered(cx, V(254), "ENTER / SPACE TO TRY AGAIN", withAlpha(kDim, 0.75f), ps);
}

void Game::drawEndingUi(UiCanvas& ui) {
    const float W = ui.width, H = ui.height, u = ui.unit;
    const int ps = ui.scale;
    auto V = [u](float v) { return v * u; };
    const float px = std::max(1.0f, u * 0.5f);

    ui.rect(0.0f, 0.0f, W, H, withAlpha(rgb(0x050b12), 0.50f));
    const float pw = V(410), ph = V(288);
    const float x = W * 0.5f - pw * 0.5f, y = V(22);
    ui.panel({x, y, pw, ph}, withAlpha(rgb(0x0a161c), 0.90f), withAlpha(kGold, 0.62f), px);
    ui.rect(x + V(2), y + V(2), pw - V(4), V(1.2f), withAlpha(kGold, 0.55f));

    const float cx = W * 0.5f;
    ui.cjkCentered(cx, V(32), "孤辰", kGold, static_cast<float>(ps) * 1.7f);
    ui.textCentered(cx, V(66), "THE HEARTH BURNS", rgb(0xffe1a4), ps * 2);
    const float lw = V(120);
    ui.rect(cx - lw * 0.5f, V(88), lw, V(1.0f), withAlpha(kGold, 0.75f));

    drawParagraph(ui, cx, V(96), V(350),
                  "The fifth lantern catches. Warm paper light climbs the wreck's broken mast, and across Yao Tai "
                  "the shadows thin like breath on glass. The ringed moon keeps its old silence - but tonight it "
                  "is a kind silence.",
                  withAlpha(kPaper, 0.94f), ps, 1.52f);

    const std::string s1 = "JOURNEY " + formatRunTime(endRunTime_) + "  //  DAY " + std::to_string(dayNumber());
    ui.textCentered(cx, V(168), s1.c_str(), kGold, ps);
    ui.textCentered(cx, V(180), "ALL FIVE STARLANTERNS BURN", withAlpha(kPaper, 0.86f), ps);

    drawButton(ui, BTN_END_CONTINUE, cx, V(200), "KEEP WANDERING", ps, true, V(250));
    drawButton(ui, BTN_END_NEW, cx, V(226), "NEW JOURNEY", ps, false, V(250));
    drawButton(ui, BTN_END_TITLE, cx, V(252), "TITLE SCREEN", ps, false, V(250));
    ui.textCentered(cx, V(284), "You are the keeper of Yao Tai now. Wander as long as you like.",
                    withAlpha(kDim, 0.82f), ps);
}

void Game::buildUi(UiCanvas& ui) {
    ui.begin(static_cast<float>(screenW_), static_cast<float>(screenH_));
    switch (mode_) {
        case ScreenMode::Title: drawTitleUi(ui); break;
        case ScreenMode::Playing: drawHudUi(ui); break;
        case ScreenMode::Paused: drawPauseUi(ui); break;
        case ScreenMode::Dead: drawDeadUi(ui); break;
        case ScreenMode::Ending: drawEndingUi(ui); break;
    }
    buttons_ = ui.buttons;
}

}  // namespace guchen
