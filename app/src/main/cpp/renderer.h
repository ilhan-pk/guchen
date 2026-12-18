// GUCHEN - native Vulkan 1.0 renderer (Android swapchain, low-res pixel scene target,
// nearest-neighbour upscale post pass, crisp HUD pass, procedural ambient sky).
#pragma once

namespace guchen {

class Game;
struct World;

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Creates the instance, Android surface, device, swapchain and all GPU resources.
    bool initialize(void* nativeWindow);

    // Uploads the baked world chunk meshes. Call after Game::configure() built the world.
    bool loadWorld(const World& world);

    // Called by the Android glue when the window size may have changed.
    void notifyResize();

    // Simulates nothing: builds the frame for the current Game state and presents it.
    // Returns true when a frame was presented (false during transient resize states).
    bool render(Game& game);

    void shutdown();

    bool ready() const;
    bool lowEndDevice() const;
    const char* deviceName() const;

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace guchen
