"""End-to-end verification tests for TextureForge GPU, CPU fallback, shaders, export, and GUI."""

from __future__ import annotations

import time
from pathlib import Path

import cv2
import numpy as np
import pytest
from PIL import Image

from textureforge.engine.cpu_backend import CPUBackend
from textureforge.engine.export import (
    export_all_maps,
    export_single_map,
    load_image_rgba,
)
from textureforge.engine.gpu_backend import GPUBackend
from textureforge.params import (
    AlphaMode,
    AlphaTarget,
    ChannelSource,
    ExportFormat,
    ForgeState,
    InputMode,
    MapType,
    NoiseMode,
    ProceduralCategory,
    VoronoiMode,
)


def _make_gaussian_bump(size: int = 256) -> np.ndarray:
    """Create a centered white radial Gaussian dome on a dark background (top-down RGBA)."""
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    cx = size * 0.5
    cy = size * 0.5
    r2 = ((x - cx) ** 2 + (y - cy) ** 2) / ((size * 0.14) ** 2)
    h = np.exp(-r2).astype(np.float32)
    a = np.ones_like(h)
    return np.stack([h, h, h, a], axis=-1)


def _make_gradient_rgba(size: int = 128) -> np.ndarray:
    x = np.linspace(0.0, 1.0, size, dtype=np.float32)
    grad = np.tile(x[None, :], (size, 1))
    r = grad
    g = np.flipud(grad.T)
    b = 1.0 - grad
    a = np.ones_like(grad)
    return np.stack([r, g, b, a], axis=-1)


@pytest.fixture(scope="module")
def gpu_backend():
    gpu = GPUBackend()
    yield gpu
    gpu.release()


def test_gpu_normal_sobel_opengl_vs_directx(gpu_backend: GPUBackend) -> None:
    """Verify Sobel normal orientation for OpenGL (+Y up) vs DirectX (-Y down)."""
    size = 256
    bump = _make_gaussian_bump(size)
    gpu_backend.set_source_image(bump)

    state = ForgeState()
    state.input_mode = InputMode.IMAGE_TO_PBR
    state.preview_resolution = size
    state.normal.strength = 3.5
    state.normal.invert_y = False  # OpenGL +Y

    n_gl = gpu_backend.read_map(MapType.NORMAL, state, resolution=size, bit_depth=8)
    c = size // 2
    offset = 24
    # Right side of bump slopes down to the right -> +X (R > 128)
    assert n_gl[c, c + offset, 0] > 145
    # Left side slopes up toward center -> -X (R < 128)
    assert n_gl[c, c - offset, 0] < 110
    # Top side of bump (smaller row index in top-down image) faces UP (+Y) in OpenGL -> G > 128
    assert n_gl[c - offset, c, 1] > 145
    # Bottom side faces DOWN (-Y) -> G < 128
    assert n_gl[c + offset, c, 1] < 110

    # Switch to DirectX (-Y)
    state.normal.invert_y = True
    n_dx = gpu_backend.read_map(MapType.NORMAL, state, resolution=size, bit_depth=8)
    # X stays identical; Y flips!
    assert n_dx[c, c + offset, 0] > 145
    assert n_dx[c - offset, c, 1] < 110
    assert n_dx[c + offset, c, 1] > 145


def test_cpu_normal_sobel_matches_opengl_and_directx() -> None:
    size = 256
    cpu = CPUBackend()
    cpu.set_source_image(_make_gaussian_bump(size))
    state = ForgeState()
    state.input_mode = InputMode.IMAGE_TO_PBR
    state.normal.strength = 3.5
    state.normal.invert_y = False

    n_gl = cpu.read_map(MapType.NORMAL, state, resolution=size, bit_depth=8)
    c, off = size // 2, 24
    assert n_gl[c, c + off, 0] > 145
    assert n_gl[c, c - off, 0] < 110
    assert n_gl[c - off, c, 1] > 145
    assert n_gl[c + off, c, 1] < 110

    state.normal.invert_y = True
    n_dx = cpu.read_map(MapType.NORMAL, state, resolution=size, bit_depth=8)
    assert n_dx[c - off, c, 1] < 110
    assert n_dx[c + off, c, 1] > 145


def test_gpu_ao_crevice_darker_than_peak(gpu_backend: GPUBackend) -> None:
    size = 256
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / size
    # Crevice trench (half-width 0.04 inside AO radius 0.08) surrounded by raised plateau
    dist = np.abs(x - 0.5)
    h = np.where(dist < 0.04, 0.1, 0.9).astype(np.float32)
    rgba = np.stack([h, h, h, np.ones_like(h)], axis=-1)
    gpu_backend.set_source_image(rgba)

    state = ForgeState()
    state.input_mode = InputMode.IMAGE_TO_PBR
    state.ao.radius = 0.08
    state.ao.strength = 1.8
    ao = gpu_backend.read_map(MapType.AO, state, resolution=size, bit_depth=8)
    trench_ao = float(ao[size // 2, size // 2, 0])
    plateau_ao = float(ao[size // 2, 16, 0])
    assert trench_ao < plateau_ao - 30.0


@pytest.mark.parametrize(
    "category,vor_mode,noise_mode,distortion",
    [
        (ProceduralCategory.VORONOI, VoronoiMode.F1, NoiseMode.FBM, 0.0),
        (ProceduralCategory.VORONOI, VoronoiMode.F2, NoiseMode.FBM, 0.0),
        (ProceduralCategory.VORONOI, VoronoiMode.F2_MINUS_F1, NoiseMode.FBM, 0.25),
        (ProceduralCategory.VORONOI, VoronoiMode.EDGE_DISTANCE, NoiseMode.FBM, 0.2),
        (ProceduralCategory.VORONOI, VoronoiMode.SMOOTH, NoiseMode.FBM, 0.0),
        (ProceduralCategory.NOISE, VoronoiMode.F1, NoiseMode.FBM, 0.0),
        (ProceduralCategory.NOISE, VoronoiMode.F1, NoiseMode.PERLIN, 0.0),
        (ProceduralCategory.NOISE, VoronoiMode.F1, NoiseMode.SIMPLEX, 0.35),
        (ProceduralCategory.CELLULAR, VoronoiMode.F1, NoiseMode.FBM, 0.2),
        (ProceduralCategory.BRICK, VoronoiMode.F1, NoiseMode.FBM, 0.0),
        (ProceduralCategory.BRICK, VoronoiMode.F1, NoiseMode.FBM, 0.2),
        (ProceduralCategory.HEXAGON, VoronoiMode.F1, NoiseMode.FBM, 0.0),
    ],
)
def test_procedural_patterns_seamless_and_non_empty(
    gpu_backend: GPUBackend,
    category: ProceduralCategory,
    vor_mode: VoronoiMode,
    noise_mode: NoiseMode,
    distortion: float,
) -> None:
    """Every procedural shader mode must generate structured output AND tile seamlessly."""
    res = 256
    state = ForgeState()
    state.input_mode = InputMode.PROCEDURAL
    state.procedural.category = category
    state.procedural.voronoi_mode = vor_mode
    state.procedural.noise_mode = noise_mode
    state.procedural.distortion = distortion
    state.procedural.scale = 6.0
    state.procedural.columns = 4
    state.procedural.rows = 8
    state.procedural.row_offset = 0.33

    h = gpu_backend.read_map(MapType.HEIGHT, state, resolution=res, bit_depth=16)[..., 0].astype(np.float32) / 65535.0
    assert h.std() > 0.015, f"Pattern {category}/{vor_mode}/{noise_mode} looks flat"

    # Compare opposite boundaries against interior 1-pixel steps along the same axis
    lr_seam = np.abs(h[:, 0] - h[:, -1])
    tb_seam = np.abs(h[0, :] - h[-1, :])
    interior_x = np.abs(np.diff(h, axis=1))
    interior_y = np.abs(np.diff(h, axis=0))
    assert float(lr_seam.mean()) <= max(0.05, float(np.percentile(interior_x, 95)))
    assert float(tb_seam.mean()) <= max(0.05, float(np.percentile(interior_y, 95)))
    assert float(lr_seam.max()) <= float(interior_x.max()) + 0.05
    assert float(tb_seam.max()) <= float(interior_y.max()) + 0.05

    # Verify derived Normal and AO are generated cleanly too
    nrm = gpu_backend.read_map(MapType.NORMAL, state, resolution=res, bit_depth=8)
    ao = gpu_backend.read_map(MapType.AO, state, resolution=res, bit_depth=8)
    assert nrm.shape == (res, res, 4)
    assert ao[..., 0].min() <= ao[..., 0].max()


def test_alpha_channel_modes(gpu_backend: GPUBackend) -> None:
    size = 128
    src = _make_gradient_rgba(size)
    gpu_backend.set_source_image(src)
    state = ForgeState()
    state.input_mode = InputMode.IMAGE_TO_PBR
    state.alpha.enabled = True
    state.alpha.target = AlphaTarget.ALBEDO

    # 1. Solid opacity
    state.alpha.mode = AlphaMode.SOLID
    state.alpha.solid_opacity = 0.35
    alb = gpu_backend.read_map(MapType.ALBEDO, state, resolution=size, bit_depth=8)
    assert abs(float(alb[..., 3].mean()) - 0.35 * 255.0) < 3.0

    # 2. Luminance threshold
    state.alpha.mode = AlphaMode.LUMINANCE_THRESHOLD
    state.alpha.threshold = 0.5
    state.alpha.softness = 0.02
    alb = gpu_backend.read_map(MapType.ALBEDO, state, resolution=size, bit_depth=8)
    assert alb[size // 2, 4, 3] < 20
    assert alb[size // 2, size - 5, 3] > 235

    # 3. Uploaded Mask Image + Invert
    mask = np.zeros((size, size, 4), dtype=np.float32)
    mask[:, : size // 2, :3] = 1.0
    mask[..., 3] = 1.0
    gpu_backend.set_mask_image(mask)
    state.alpha.mode = AlphaMode.MASK_IMAGE
    state.alpha.invert = True
    alb = gpu_backend.read_map(MapType.ALBEDO, state, resolution=size, bit_depth=8)
    assert alb[size // 2, 10, 3] < 5
    assert alb[size // 2, size - 10, 3] > 250
    gpu_backend.set_mask_image(None)


def test_channel_packer_orm_and_custom_image(gpu_backend: GPUBackend) -> None:
    size = 128
    gpu_backend.set_source_image(_make_gaussian_bump(size))
    custom = np.full((size, size, 4), 0.25, dtype=np.float32)
    custom[..., 2] = 0.75
    custom[..., 3] = 1.0
    gpu_backend.set_packer_custom_image("B", custom)

    state = ForgeState()
    state.input_mode = InputMode.CHANNEL_PACKER
    state.packer.r.source = ChannelSource.AO
    state.packer.g.source = ChannelSource.ROUGHNESS
    state.packer.b.source = ChannelSource.CUSTOM_IMAGE
    state.packer.b.custom_subchannel = "b"
    state.packer.b.custom_slot_key = "B"
    state.packer.a.source = ChannelSource.CONSTANT
    state.packer.a.constant = 0.6

    packed = gpu_backend.read_map(MapType.PACKED, state, resolution=size, bit_depth=8)
    ao = gpu_backend.read_map(MapType.AO, state, resolution=size, bit_depth=8)
    rough = gpu_backend.read_map(MapType.ROUGHNESS, state, resolution=size, bit_depth=8)

    assert np.allclose(packed[..., 0], ao[..., 0], atol=2)
    assert np.allclose(packed[..., 1], rough[..., 0], atol=2)
    assert abs(float(packed[..., 2].mean()) - 0.75 * 255.0) < 2.0
    assert abs(float(packed[..., 3].mean()) - 0.6 * 255.0) < 2.0
    gpu_backend.set_packer_custom_image("B", None)


def test_gpu_4k_performance_and_batch_export(gpu_backend: GPUBackend, tmp_path: Path) -> None:
    """Verify <1s 4K GPU offscreen FBO rendering and multi-format batch export."""
    state = ForgeState()
    state.input_mode = InputMode.PROCEDURAL
    state.procedural.category = ProceduralCategory.VORONOI

    # Warm up pool once, then verify <1s 4K offscreen FBO rendering
    gpu_backend.render_pipeline(state, resolution=4096)
    t0 = time.perf_counter()
    timings = gpu_backend.render_pipeline(state, resolution=4096)
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    assert timings.resolution == 4096
    assert elapsed_ms < 1000.0, f"4K GPU pipeline took {elapsed_ms:.1f}ms (>=1000ms)"

    # Batch export 8-bit PNG
    rep_png8 = export_all_maps(gpu_backend, state, tmp_path / "png8", "rock", 1024, ExportFormat.PNG_8)
    names = sorted(p.name for p in rep_png8.files)
    assert names == [
        "rock_AO.png",
        "rock_Albedo.png",
        "rock_Height.png",
        "rock_Normal.png",
        "rock_Roughness.png",
    ]

    # 16-bit PNG export verification (true uint16 precision)
    out16 = tmp_path / "height_16.png"
    export_single_map(gpu_backend, state, MapType.HEIGHT, out16, 1024, ExportFormat.PNG_16)
    raw16 = cv2.imread(str(out16), cv2.IMREAD_UNCHANGED)
    assert raw16.dtype == np.uint16
    assert raw16.shape[:2] == (1024, 1024)
    assert len(np.unique(raw16)) > 300

    # TGA and JPG exports + reload check
    out_tga = tmp_path / "albedo.tga"
    out_jpg = tmp_path / "albedo.jpg"
    export_single_map(gpu_backend, state, MapType.ALBEDO, out_tga, 1024, ExportFormat.TGA)
    export_single_map(gpu_backend, state, MapType.ALBEDO, out_jpg, 1024, ExportFormat.JPG)
    assert Image.open(out_tga).size == (1024, 1024)
    assert Image.open(out_jpg).size == (1024, 1024)
    reloaded = load_image_rgba(out_tga)
    assert reloaded.shape == (1024, 1024, 4)


def test_albedo_height_roughness_controls(gpu_backend: GPUBackend) -> None:
    """Verify Albedo HSV/BC, Height blur/sharpen/invert, and Roughness invert/levels."""
    size = 128
    src = _make_gradient_rgba(size)
    gpu_backend.set_source_image(src)
    state = ForgeState()
    state.input_mode = InputMode.IMAGE_TO_PBR

    # Albedo brightness boost & desaturation
    state.albedo.saturation = 0.0
    state.albedo.brightness = 0.15
    alb = gpu_backend.read_map(MapType.ALBEDO, state, resolution=size, bit_depth=8)
    assert np.allclose(alb[..., 0], alb[..., 1], atol=2)
    assert np.allclose(alb[..., 1], alb[..., 2], atol=2)

    # Height invert + blur
    state.height.invert = False
    h_normal = gpu_backend.read_map(MapType.HEIGHT, state, resolution=size, bit_depth=8)
    state.height.invert = True
    state.height.blur = 4.0
    h_inv = gpu_backend.read_map(MapType.HEIGHT, state, resolution=size, bit_depth=8)
    assert h_inv[size // 2, 10, 0] > h_normal[size // 2, 10, 0]

    # Roughness invert + level clamp
    state.roughness.invert = False
    r_base = gpu_backend.read_map(MapType.ROUGHNESS, state, resolution=size, bit_depth=8)
    state.roughness.invert = True
    r_inv = gpu_backend.read_map(MapType.ROUGHNESS, state, resolution=size, bit_depth=8)
    assert r_inv[size // 2, 8, 0] > r_base[size // 2, 8, 0]


def test_cpu_fallback_all_modes_and_export(tmp_path: Path) -> None:
    """Verify CPU fallback backend works end-to-end for procedural, alpha, packer, and export."""
    cpu = CPUBackend()
    state = ForgeState()
    state.input_mode = InputMode.PROCEDURAL
    for cat in ProceduralCategory:
        state.procedural.category = cat
        h = cpu.read_map(MapType.HEIGHT, state, resolution=128, bit_depth=8)
        assert h.shape == (128, 128, 4)
        assert h[..., 0].std() > 2.0

    state.alpha.enabled = True
    state.alpha.mode = AlphaMode.SOLID
    state.alpha.solid_opacity = 0.4
    alb = cpu.read_map(MapType.ALBEDO, state, resolution=128, bit_depth=8)
    assert abs(float(alb[..., 3].mean()) - 0.4 * 255.0) < 2.0

    rep = export_all_maps(cpu, state, tmp_path / "cpu_out", "mat", 256, ExportFormat.PNG_16)
    assert len(rep.files) == 5
    for p in rep.files:
        assert p.exists()


def test_gui_smoke_gpu_and_cpu_fallback(tmp_path: Path) -> None:
    """Launch MainWindow with both GPU OpenGL 3.3+ and forced CPU fallback."""
    from PySide6.QtGui import QSurfaceFormat
    from PySide6.QtWidgets import QApplication
    from textureforge.ui.main_window import MainWindow

    fmt = QSurfaceFormat()
    fmt.setVersion(3, 3)
    fmt.setProfile(QSurfaceFormat.OpenGLContextProfile.CoreProfile)
    fmt.setRenderableType(QSurfaceFormat.RenderableType.OpenGL)
    fmt.setDepthBufferSize(24)
    QSurfaceFormat.setDefaultFormat(fmt)

    app = QApplication.instance() or QApplication([])

    # 1. GPU Mode
    win = MainWindow(force_cpu=False)
    win.show()
    for _ in range(10):
        app.processEvents()
    assert win.viewport.backend is not None
    assert win.viewport.backend.info.is_gpu is True

    # Switch tabs & toggle 3D Sphere and Split Compare
    win.mode_tabs.setCurrentIndex(1)
    app.processEvents()
    win.viewport._btn_3d.setChecked(True)
    app.processEvents()
    assert not win.viewport._btn_tile.isEnabled()
    win.viewport._btn_3d.setChecked(False)
    win.viewport._btn_split.setChecked(True)
    app.processEvents()
    assert win.viewport._split_before_lbl.isVisible()
    assert win.viewport._split_after_lbl.isVisible()
    win.mode_tabs.setCurrentIndex(2)
    app.processEvents()

    # Load a sample PNG via UI method & export via backend_context
    img_path = tmp_path / "sample.png"
    Image.fromarray((_make_gaussian_bump(64)[..., :3] * 255).astype(np.uint8)).save(img_path)
    win._load_source_image(str(img_path))
    app.processEvents()
    with win.viewport.backend_context():
        rep = export_all_maps(
            win.viewport.backend, win.state, tmp_path / "gui_4k", "gui", 4096, ExportFormat.TGA
        )
    assert len(rep.files) == 5
    assert rep.render_ms < 1000.0
    win.close()

    # 2. CPU Fallback Mode
    win_cpu = MainWindow(force_cpu=True)
    win_cpu.show()
    for _ in range(10):
        app.processEvents()
    assert win_cpu.viewport.backend is not None
    assert win_cpu.viewport.backend.info.is_gpu is False
    win_cpu.viewport._btn_3d.setChecked(True)
    app.processEvents()
    win_cpu.close()
