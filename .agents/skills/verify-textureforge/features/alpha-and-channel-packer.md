# Alpha Channel & Channel Packer

## Sub-features
- Alpha Channel Tool (`Solid Opacity`, `Luminance Threshold`, `Uploaded Mask Image`, `Invert`) targeting `Albedo`, `Height`, `Roughness`, `AO`, or `Normal`
- Channel Packer (`ORM (UE)`, `ARM (Unity/Godot)`, `Mask (HDRP)`, `Albedo + Rough`, plus custom image slots with `Lum/R/G/B/A` extraction and per-channel invert)

## How to get to it (user POV)
Expand `Alpha Channel Tool` at bottom of sidebar to mask a target map (`6` to inspect `Alpha`); select `Channel Packer` tab (`7` to inspect `Packed`, then `RGBA | R | G | B | A` pills in bottom HUD).

## Driving it with pytest / Qt
Toggle `state.alpha.enabled = True`, switch `AlphaMode`, and verify pixel alpha in `read_map`. Configure `state.packer` slots and verify each channel matches source maps/constants.

## Gotchas
- JPG export omits alpha (RGB only); PNG 8-bit, PNG 16-bit, and TGA preserve RGBA whenever alpha is active or `MapType.PACKED` is exported.
