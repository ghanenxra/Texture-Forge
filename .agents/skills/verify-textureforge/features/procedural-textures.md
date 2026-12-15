# Seamless Procedural Texture Generator

## Sub-features
- Voronoi (`F1`, `F2`, `F2 - F1 (Crackle)`, `Distance to Edge`, `Smooth Voronoi`)
- Noise (`fBm (Perlin)`, `Perlin`, `Simplex` via 4D Clifford torus)
- Cellular, Brick (even-row staggered), Hexagonal Grid
- Real-time procedural Albedo palette + derived Normal, Roughness, Height, AO

## How to get to it (user POV)
Select `Procedural` tab -> pick Pattern & sub-mode -> toggle `Tile: 2×2` or `3D Sphere` in viewport top bar to inspect seamless tiling and PBR shading.

## Driving it with pytest / Qt
Set `state.input_mode = InputMode.PROCEDURAL`, configure `state.procedural.*`, read 16-bit `MapType.HEIGHT`, and verify boundary continuity (`lr_seam` and `tb_seam` against interior 1-pixel differences).

## Gotchas
- `height_extract.frag` must use `u_use_red_only = 1` in Procedural mode so cell random variation in `.g` does not contaminate scalar height `.r`.
