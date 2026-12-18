# GUCHEN — design notes

## World

The playable area is a 208 m × 208 m square centred on the origin. Height is an analytic function of
`(x, z)` (`walkHeight` in `world.h`), so the player can walk anywhere the collision grid allows without a
physics engine. Landmarks occupy fixed spots:

| Landmark | Position (x, z) | Role |
| --- | --- | --- |
| Wreck & Hearth | (−3.4, 56.8) | Spawn; fifth starlantern (locked until four others burn) |
| Courtyard & Moon Gate | (0, 2) | First starlantern; paifang and stone lanterns |
| Pagoda Hill | (40, −38.6) | Five-tier pagoda starlantern |
| Bamboo Grove | (−38, −18) | Bamboo grove starlantern |
| Mirror Pavilion | (−47.2, 40) | Lake pavilion starlantern |
| Dream Court | (50, 16) | Outer ruins and pickups |

The static world is baked at startup into ~16 chunk meshes (position, packed normal, packed colour,
material byte) and uploaded once. Only moving things — pickups, shades, flames, the held lantern — are
rebuilt into the dynamic vertex buffer each frame.

## Simulation

- **Time**: one full day/night cycle takes six minutes. The title screen sits at dusk; the run starts
  just before sunset, so the first night arrives a few minutes into play.
- **Stats**: LIFE, QI, HUNGER, WATER (0–100). Hunger/water fall slowly; QI drains at night outside a
  sanctuary and refills near lit lanterns. Zero hunger/water/QI drains life.
- **Shades**: a small pack of hollow shades spawns at night and chases the player when within the
  lantern's detection radius. Veiling the lantern (`LAMP`) shrinks that radius. Contact costs life and
  knocks the player back briefly.
- **Beacons**: kindling takes no inventory — stand within reach of a dark starlantern and press
  **KINDLE**. Each of the first four adds light, restores QI/life, and enlarges the safe sanctuary glow.
  The Hearth refuses to light until the other four are burning; when it does, the ending plays.

## Rendering

1. **Scene pass** into a low-resolution RGBA8 target (192p / 288p / 384p logical height, width from the
   current aspect ratio, capped at 2048):
   - full-screen procedural sky (ringed moon, stars, sun, clouds, dithered gradient);
   - opaque world with six local point lights and exponential fog.
2. **Swap pass** at native resolution:
   - fullscreen triangle samples the scene with nearest filtering, then applies ordered dithering,
     5-bit colour quantisation, subtle scanlines and vignette;
   - HUD triangles drawn from the generated 256×128 atlas (alpha-channel glyphs, solid swatches) with
     alpha blending, also at native resolution for crisp pixel text.

All pipelines share one descriptor set: a 384-byte std140 UBO, the scene colour target and the HUD atlas.
Vertex input and push constants are deliberately avoided; everything is driven by the UBO and vertex
attributes.

## Low-end strategy

- No MSAA, no shadow maps, no post-processing chain: two render passes total.
- Offscreen target height can drop to 192 lines while the UI remains full-resolution.
- Single command buffer, FIFO present mode, one queue, no async uploads.
- `classifyLowEnd()` inspects the Vulkan device name and the largest memory heap and selects `LOW`
  quality automatically when `quality = AUTO`.
- Both 32-bit `armeabi-v7a` and 64-bit `arm64-v8a` ABIs are packaged; the C++ runtime is linked
  statically (`c++_static`) so no extra shared library is needed.

## Audio

`Audio` owns an OpenSL ES buffer-queue player fed by a worker thread that synthesises 16-bit mono PCM at
22.05 kHz. A small state machine mixes a quiet pentatonic ambience, night-time drone, sanctuary shimmer
and lantern hum, plus short envelopes for kindling, pickups, UI clicks and hurt sounds. There are no audio
files.

## Testing

`tests/host_logic_test.cpp` links the platform-independent sources (`game*.cpp`, `world*.cpp`, `ui.cpp`)
and drives the full game loop with synthetic input: quality cycling, settings persistence, movement,
joystick and look drags, lamp toggling, pickups and respawn, all five starlanterns, the Hearth lock,
the ending, pause/restart/back, death/retry, and frame/UI geometry across aspect ratios. CI builds the
real Android binaries; the host test guards gameplay logic without needing an emulator.
