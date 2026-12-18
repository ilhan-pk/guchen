// GUCHEN - procedural ambient score and sound effects through OpenSL ES.
// Everything is synthesised on-device (no audio assets), mixed into a small mono stream.
#pragma once

namespace guchen {

class Game;

class Audio {
public:
    Audio();
    ~Audio();

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Safe to call even if OpenSL ES is unavailable; the game simply stays silent.
    void init();
    void shutdown();
    bool available() const;

    // Reads the game's state and drains its pending sound events. Call once per frame.
    void update(const Game& game);

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace guchen
