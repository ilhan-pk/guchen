# Third-party notices

GUCHEN is an original game, but it embeds or links a few small third-party works.

## font8x8

The ASCII portion of the HUD font atlas is generated from **font8x8_basic.h** by Daniel Hepper
(<https://github.com/dhepper/font8x8>), based on the public-domain IBM VGA / Marcel Sondaar fonts.
font8x8 is released into the public domain.

## GNU Unifont (CJK glyph bitmaps)

The 16 decorative CJK glyphs in the HUD atlas (`孤辰瑶台守灯人归途梦核长夜星火明`) are rasterised from
**GNU Unifont 15.1.01**.

GNU Unifont is free software; you can redistribute it and/or modify it under the terms of the GNU General
Public License as published by the Free Software Foundation, either version 2 of the License, or (at your
option) any later version, with the font embedding exception. It is also available under the SIL Open Font
License 1.1. See <https://unifoundry.com/unifont/> for the full text and current licensing information.

Only 16 small glyph bitmaps are embedded. They are used solely to render the game's title and epilogue.

## Android NDK / native_app_glue

`android_native_app_glue.c` is taken from the Android NDK and is licensed under the Apache License 2.0.
The Vulkan headers and loader are provided by the Android platform / NDK under the Apache License 2.0.

## OpenSL ES

Audio uses the platform OpenSL ES library. OpenSL ES is a Khronos standard; the Android implementation is
part of the operating system and is not redistributed with this project.

## Vulkan

Vulkan is a trademark of the Khronos Group Inc. The game uses the Vulkan 1.0 API provided by Android.

---

No third-party engine, model, texture, music or sound-effect files are included. All world geometry,
textures, icons, animation and audio are generated procedurally by the code in this repository, apart from
the font glyphs noted above.
