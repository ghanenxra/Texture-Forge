"""ModernGL GPU-accelerated PBR and procedural texture backend."""

from __future__ import annotations

import copy
import math
import time
from typing import Dict, Optional, Tuple

import moderngl
import numpy as np

from textureforge.engine.base import (
    BackendInfo,
    RenderTimings,
    TextureBackend,
    make_default_sample_image,
)
from textureforge.params import (
    AlphaMode,
    AlphaTarget,
    ChannelSlot,
    ChannelSource,
    ForgeState,
    InputMode,
    MapType,
    NoiseMode,
    ProceduralCategory,
    VoronoiMode,
)
from textureforge.shaders import load_shader

CHANNEL_SOURCE_CODES: Dict[ChannelSource, int] = {
    ChannelSource.AO: 0,
    ChannelSource.ROUGHNESS: 1,
    ChannelSource.HEIGHT: 2,
    ChannelSource.ALBEDO_LUM: 3,
    ChannelSource.ALBEDO_R: 4,
    ChannelSource.ALBEDO_G: 5,
    ChannelSource.ALBEDO_B: 6,
    ChannelSource.NORMAL_X: 7,
    ChannelSource.NORMAL_Y: 8,
    ChannelSource.NORMAL_Z: 9,
    ChannelSource.CONSTANT: 10,
    ChannelSource.CUSTOM_IMAGE: 11,
}

SUBCHANNEL_CODES: Dict[str, int] = {
    "lum": 0,
    "r": 1,
    "g": 2,
    "b": 3,
    "a": 4,
}

PROC_CATEGORY_CODES: Dict[ProceduralCategory, int] = {
    ProceduralCategory.VORONOI: 0,
    ProceduralCategory.NOISE: 1,
    ProceduralCategory.CELLULAR: 2,
    ProceduralCategory.BRICK: 3,
    ProceduralCategory.HEXAGON: 4,
}

VORONOI_MODE_CODES: Dict[VoronoiMode, int] = {
    VoronoiMode.F1: 0,
    VoronoiMode.F2: 1,
    VoronoiMode.F2_MINUS_F1: 2,
    VoronoiMode.EDGE_DISTANCE: 3,
    VoronoiMode.SMOOTH: 4,
}

NOISE_MODE_CODES: Dict[NoiseMode, int] = {
    NoiseMode.FBM: 0,
    NoiseMode.PERLIN: 1,
    NoiseMode.SIMPLEX: 2,
}

ALPHA_MODE_CODES: Dict[AlphaMode, int] = {
    AlphaMode.SOLID: 0,
    AlphaMode.LUMINANCE_THRESHOLD: 1,
    AlphaMode.MASK_IMAGE: 2,
}


def _perspective(fovy_rad: float, aspect: float, near: float, far: float) -> np.ndarray:
    f = 1.0 / math.tan(fovy_rad * 0.5)
    mat = np.zeros((4, 4), dtype=np.float32)
    mat[0, 0] = f / max(aspect, 1e-4)
    mat[1, 1] = f
    mat[2, 2] = (far + near) / (near - far)
    mat[2, 3] = (2.0 * far * near) / (near - far)
    mat[3, 2] = -1.0
    return mat


def _look_at(eye: np.ndarray, target: np.ndarray, up: np.ndarray) -> np.ndarray:
    f = target - eye
    f = f / max(np.linalg.norm(f), 1e-6)
    s = np.cross(f, up)
    s = s / max(np.linalg.norm(s), 1e-6)
    u = np.cross(s, f)
    mat = np.eye(4, dtype=np.float32)
    mat[0, :3] = s
    mat[1, :3] = u
    mat[2, :3] = -f
    mat[0, 3] = -float(np.dot(s, eye))
    mat[1, 3] = -float(np.dot(u, eye))
    mat[2, 3] = float(np.dot(f, eye))
    return mat


def _rotation_yx(yaw: float, pitch: float) -> np.ndarray:
    cy, sy = math.cos(yaw), math.sin(yaw)
    cp, sp = math.cos(pitch), math.sin(pitch)
    ry = np.array(
        [
            [cy, 0.0, sy, 0.0],
            [0.0, 1.0, 0.0, 0.0],
            [-sy, 0.0, cy, 0.0],
            [0.0, 0.0, 0.0, 1.0],
        ],
        dtype=np.float32,
    )
    rx = np.array(
        [
            [1.0, 0.0, 0.0, 0.0],
            [0.0, cp, -sp, 0.0],
            [0.0, sp, cp, 0.0],
            [0.0, 0.0, 0.0, 1.0],
        ],
        dtype=np.float32,
    )
    return rx @ ry


def _build_uv_sphere(lat_seg: int = 64, lon_seg: int = 128) -> Tuple[np.ndarray, np.ndarray]:
    """Generate interleaved (pos[3], normal[3], uv[2], tangent[3]) and triangle indices."""
    verts = []
    for i in range(lat_seg + 1):
        v = 1.0 - (i / float(lat_seg))
        phi = math.pi * (i / float(lat_seg))
        sin_p = math.sin(phi)
        cos_p = math.cos(phi)
        for j in range(lon_seg + 1):
            u = j / float(lon_seg)
            theta = 2.0 * math.pi * u
            sin_t = math.sin(theta)
            cos_t = math.cos(theta)

            nx = sin_p * sin_t
            ny = cos_p
            nz = sin_p * cos_t

            tx = cos_t
            ty = 0.0
            tz = -sin_t

            verts.append((nx, ny, nz, nx, ny, nz, u, v, tx, ty, tz))

    indices = []
    stride = lon_seg + 1
    for i in range(lat_seg):
        for j in range(lon_seg):
            a = i * stride + j
            b = (i + 1) * stride + j
            c = (i + 1) * stride + (j + 1)
            d = i * stride + (j + 1)
            indices.extend((a, b, d, b, c, d))

    return np.array(verts, dtype=np.float32), np.array(indices, dtype=np.uint32)


class _RenderTarget:
    """Pairs a ModernGL Texture and Framebuffer of a fixed square resolution."""

    def __init__(self, ctx: moderngl.Context, size: int, dtype: str) -> None:
        self.size = size
        self.dtype = dtype
        self.tex = ctx.texture((size, size), 4, dtype=dtype)
        self.tex.filter = (moderngl.LINEAR, moderngl.LINEAR)
        self.tex.repeat_x = True
        self.tex.repeat_y = True
        self.fbo = ctx.framebuffer(color_attachments=[self.tex])

    def release(self) -> None:
        self.fbo.release()
        self.tex.release()


class _PipelinePool:
    """Allocated set of offscreen FBOs for a specific resolution."""

    def __init__(self, ctx: moderngl.Context, resolution: int, dtype: str) -> None:
        self.resolution = resolution
        self.dtype = dtype
        self.targets: Dict[str, _RenderTarget] = {
            name: _RenderTarget(ctx, resolution, dtype)
            for name in (
                "procedural",
                "albedo",
                "height",
                "normal",
                "roughness",
                "ao",
                "packed",
                "temp_a",
                "temp_b",
            )
        }

    def get(self, name: str) -> _RenderTarget:
        return self.targets[name]

    def swap(self, name_a: str, name_b: str) -> None:
        self.targets[name_a], self.targets[name_b] = self.targets[name_b], self.targets[name_a]

    def release(self) -> None:
        for rt in self.targets.values():
            rt.release()
        self.targets.clear()


class GPUBackend(TextureBackend):
    """OpenGL 3.3+ ModernGL FBO shader pipeline for real-time PBR & 4K export."""

    def __init__(self, ctx: Optional[moderngl.Context] = None) -> None:
        if ctx is None:
            self.ctx = moderngl.create_standalone_context(require=330)
            self._owns_ctx = True
        else:
            self.ctx = ctx
            self._owns_ctx = False

        if self.ctx.version_code < 330:
            if self._owns_ctx:
                self.ctx.release()
            raise RuntimeError(
                f"OpenGL 3.3+ required for GPU pipeline, found {self.ctx.version_code}"
            )

        renderer = str(self.ctx.info.get("GL_RENDERER", "OpenGL GPU"))
        ver_major = self.ctx.version_code // 100
        ver_minor = (self.ctx.version_code % 100) // 10
        ver_str = f"OpenGL {ver_major}.{ver_minor}"
        self._info = BackendInfo(
            is_gpu=True,
            label=f"GPU: {renderer} ({ver_str})",
            renderer=renderer,
            version=ver_str,
        )

        self._fbo_dtype = self._select_fbo_dtype()
        self._compile_programs()
        self._build_geometry()

        self._dummy_white = self._make_solid_texture((1.0, 1.0, 1.0, 1.0))
        self._dummy_black = self._make_solid_texture((0.0, 0.0, 0.0, 1.0))

        self._source_tex: Optional[moderngl.Texture] = None
        self._mask_tex: Optional[moderngl.Texture] = None
        self._custom_tex: Dict[str, Optional[moderngl.Texture]] = {
            "R": None,
            "G": None,
            "B": None,
            "A": None,
        }

        self._preview_pool: Optional[_PipelinePool] = None
        self._export_pool: Optional[_PipelinePool] = None
        self._last_generator_mode: InputMode = InputMode.IMAGE_TO_PBR
        self._last_preview_timings = RenderTimings(pipeline_ms=0.0, resolution=1024)
        self._last_preview_state: Optional[ForgeState] = None
        self._last_export_state: Optional[ForgeState] = None
        self._dirty = True

        self.set_source_image(make_default_sample_image(512))

    @property
    def info(self) -> BackendInfo:
        return self._info

    def mark_dirty(self) -> None:
        self._dirty = True

    def _select_fbo_dtype(self) -> str:
        for dt in ("nu2", "f2", "f1"):
            try:
                tex = self.ctx.texture((16, 16), 4, dtype=dt)
                fbo = self.ctx.framebuffer(color_attachments=[tex])
                fbo.release()
                tex.release()
                return dt
            except Exception:
                continue
        raise RuntimeError("No supported FBO color attachment format available")

    def _compile_programs(self) -> None:
        quad_vert = load_shader("fullscreen_quad.vert")
        self._prog_albedo = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("albedo.frag")
        )
        self._prog_height_extract = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("height_extract.frag")
        )
        self._prog_blur = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("gaussian_blur.frag")
        )
        self._prog_sharpen = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("sharpen.frag")
        )
        self._prog_normal = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("normal_sobel.frag")
        )
        self._prog_roughness = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("roughness.frag")
        )
        self._prog_ao = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("ao_horizon.frag")
        )
        self._prog_procedural = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("procedural.frag")
        )
        self._prog_proc_albedo = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("procedural_albedo.frag")
        )
        self._prog_alpha = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("alpha_apply.frag")
        )
        self._prog_pack = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("channel_pack.frag")
        )
        self._prog_viewport2d = self.ctx.program(
            vertex_shader=quad_vert, fragment_shader=load_shader("viewport_2d.frag")
        )
        self._prog_sphere = self.ctx.program(
            vertex_shader=load_shader("pbr_sphere.vert"),
            fragment_shader=load_shader("pbr_sphere.frag"),
        )

    def _build_geometry(self) -> None:
        quad_data = np.array(
            [
                -1.0, -1.0, 0.0, 0.0,
                 1.0, -1.0, 1.0, 0.0,
                -1.0,  1.0, 0.0, 1.0,
                 1.0,  1.0, 1.0, 1.0,
            ],
            dtype=np.float32,
        )
        self._quad_vbo = self.ctx.buffer(quad_data.tobytes())
        self._quad_vaos: Dict[int, moderngl.VertexArray] = {}

        verts, indices = _build_uv_sphere(lat_seg=64, lon_seg=128)
        self._sphere_vbo = self.ctx.buffer(verts.tobytes())
        self._sphere_ibo = self.ctx.buffer(indices.tobytes())
        self._sphere_vao = self.ctx.vertex_array(
            self._prog_sphere,
            [(self._sphere_vbo, "3f 3f 2f 3f", "in_pos", "in_normal", "in_uv", "in_tangent")],
            index_buffer=self._sphere_ibo,
        )

    def _quad_vao(self, prog: moderngl.Program) -> moderngl.VertexArray:
        key = prog.glo
        vao = self._quad_vaos.get(key)
        if vao is None:
            vao = self.ctx.vertex_array(
                prog, [(self._quad_vbo, "2f 2f", "in_pos", "in_uv")]
            )
            self._quad_vaos[key] = vao
        return vao

    def _make_solid_texture(self, rgba: Tuple[float, float, float, float]) -> moderngl.Texture:
        arr = np.array([[rgba]], dtype=np.float32)
        tex = self.ctx.texture((1, 1), 4, data=arr.tobytes(), dtype="f4")
        tex.filter = (moderngl.LINEAR, moderngl.LINEAR)
        tex.repeat_x = True
        tex.repeat_y = True
        return tex

    def _upload_rgba_texture(self, rgba: np.ndarray) -> moderngl.Texture:
        arr = np.asarray(rgba, dtype=np.float32)
        if arr.ndim != 3 or arr.shape[2] != 4:
            raise ValueError(f"Expected (H, W, 4) RGBA image, got {arr.shape}")
        h, w, _ = arr.shape
        # Flip vertically so OpenGL v=0 is bottom and v=1 is top
        flipped = np.ascontiguousarray(np.flipud(np.clip(arr, 0.0, 1.0)), dtype=np.float32)
        tex = self.ctx.texture((w, h), 4, data=flipped.tobytes(), dtype="f4")
        tex.filter = (moderngl.LINEAR, moderngl.LINEAR)
        tex.repeat_x = True
        tex.repeat_y = True
        return tex

    def set_source_image(self, rgba: np.ndarray) -> None:
        if self._source_tex is not None:
            self._source_tex.release()
        self._source_tex = self._upload_rgba_texture(rgba)
        self._dirty = True

    def set_mask_image(self, rgba: np.ndarray | None) -> None:
        if self._mask_tex is not None:
            self._mask_tex.release()
            self._mask_tex = None
        if rgba is not None:
            self._mask_tex = self._upload_rgba_texture(rgba)
        self._dirty = True

    def set_packer_custom_image(self, slot: str, rgba: np.ndarray | None) -> None:
        key = slot.upper()
        if self._custom_tex.get(key) is not None:
            self._custom_tex[key].release()
            self._custom_tex[key] = None
        if rgba is not None:
            self._custom_tex[key] = self._upload_rgba_texture(rgba)
        self._dirty = True

    def _get_pool(self, resolution: int, is_export: bool) -> _PipelinePool:
        if not is_export:
            if self._preview_pool is None or self._preview_pool.resolution != resolution:
                if self._preview_pool is not None:
                    self._preview_pool.release()
                self._preview_pool = _PipelinePool(self.ctx, resolution, self._fbo_dtype)
            return self._preview_pool

        if self._export_pool is None or self._export_pool.resolution != resolution:
            if self._export_pool is not None:
                self._export_pool.release()
            self._export_pool = _PipelinePool(self.ctx, resolution, self._fbo_dtype)
        return self._export_pool

    def _draw_pass(self, target: _RenderTarget, prog: moderngl.Program) -> None:
        target.fbo.use()
        self.ctx.viewport = (0, 0, target.size, target.size)
        self._quad_vao(prog).render(moderngl.TRIANGLE_STRIP)

    @staticmethod
    def _set_uniform(prog: moderngl.Program, name: str, value) -> None:
        if name in prog:
            if isinstance(value, (bytes, bytearray)):
                prog[name].write(value)
            else:
                prog[name].value = value

    def _run_pipeline_on_pool(self, pool: _PipelinePool, state: ForgeState) -> RenderTimings:
        t0 = time.perf_counter()
        res = pool.resolution
        texel = (1.0 / float(res), 1.0 / float(res))
        res_scale = float(res) / 1024.0

        self.ctx.disable(moderngl.DEPTH_TEST)
        self.ctx.disable(moderngl.BLEND)

        if state.input_mode in (InputMode.IMAGE_TO_PBR, InputMode.PROCEDURAL):
            self._last_generator_mode = state.input_mode
        gen_mode = self._last_generator_mode

        source_tex = self._source_tex if self._source_tex is not None else self._dummy_white

        if gen_mode == InputMode.IMAGE_TO_PBR:
            # 1. Albedo
            source_tex.use(location=0)
            self._set_uniform(self._prog_albedo, "u_source", 0)
            self._set_uniform(self._prog_albedo, "u_brightness", float(state.albedo.brightness))
            self._set_uniform(self._prog_albedo, "u_contrast", float(state.albedo.contrast))
            self._set_uniform(self._prog_albedo, "u_saturation", float(state.albedo.saturation))
            self._set_uniform(self._prog_albedo, "u_hue", float(state.albedo.hue))
            self._draw_pass(pool.get("albedo"), self._prog_albedo)

            # 2. Height extraction
            source_tex.use(location=0)
            self._set_uniform(self._prog_height_extract, "u_source", 0)
            self._set_uniform(self._prog_height_extract, "u_use_red_only", 0)
            self._set_uniform(self._prog_height_extract, "u_invert", 1 if state.height.invert else 0)
            self._set_uniform(self._prog_height_extract, "u_contrast", float(state.height.contrast))
            self._set_uniform(self._prog_height_extract, "u_brightness", float(state.height.brightness))
            self._draw_pass(pool.get("temp_a"), self._prog_height_extract)

            height_source_for_roughness = source_tex
        else:
            # 1. Seamless Procedural Height
            p = state.procedural
            self._set_uniform(self._prog_procedural, "u_category", PROC_CATEGORY_CODES[p.category])
            self._set_uniform(self._prog_procedural, "u_voronoi_mode", VORONOI_MODE_CODES[p.voronoi_mode])
            self._set_uniform(self._prog_procedural, "u_noise_mode", NOISE_MODE_CODES[p.noise_mode])
            self._set_uniform(self._prog_procedural, "u_scale", float(p.scale))
            self._set_uniform(self._prog_procedural, "u_randomness", float(p.randomness))
            self._set_uniform(self._prog_procedural, "u_seed", float(p.seed))
            self._set_uniform(self._prog_procedural, "u_distortion", float(p.distortion))
            self._set_uniform(self._prog_procedural, "u_octaves", int(p.octaves))
            self._set_uniform(self._prog_procedural, "u_lacunarity", float(p.lacunarity))
            self._set_uniform(self._prog_procedural, "u_gain", float(p.gain))
            self._set_uniform(self._prog_procedural, "u_columns", int(p.columns))
            self._set_uniform(self._prog_procedural, "u_rows", int(p.rows))
            self._set_uniform(self._prog_procedural, "u_mortar_width", float(p.mortar_width))
            self._set_uniform(self._prog_procedural, "u_bevel", float(p.bevel))
            self._set_uniform(self._prog_procedural, "u_row_offset", float(p.row_offset))
            self._set_uniform(self._prog_procedural, "u_smoothness", float(p.smoothness))
            self._draw_pass(pool.get("procedural"), self._prog_procedural)

            # 2. Procedural Albedo
            pool.get("procedural").tex.use(location=0)
            self._set_uniform(self._prog_proc_albedo, "u_procedural", 0)
            self._set_uniform(self._prog_proc_albedo, "u_color_low", tuple(float(c) for c in p.color_low))
            self._set_uniform(self._prog_proc_albedo, "u_color_high", tuple(float(c) for c in p.color_high))
            self._set_uniform(self._prog_proc_albedo, "u_color_variation", float(p.color_variation))
            self._set_uniform(self._prog_proc_albedo, "u_brightness", float(state.albedo.brightness))
            self._set_uniform(self._prog_proc_albedo, "u_contrast", float(state.albedo.contrast))
            self._set_uniform(self._prog_proc_albedo, "u_saturation", float(state.albedo.saturation))
            self._set_uniform(self._prog_proc_albedo, "u_hue", float(state.albedo.hue))
            self._draw_pass(pool.get("albedo"), self._prog_proc_albedo)

            # 3. Height extraction from procedural R channel
            pool.get("procedural").tex.use(location=0)
            self._set_uniform(self._prog_height_extract, "u_source", 0)
            self._set_uniform(self._prog_height_extract, "u_use_red_only", 1)
            self._set_uniform(self._prog_height_extract, "u_invert", 1 if state.height.invert else 0)
            self._set_uniform(self._prog_height_extract, "u_contrast", float(state.height.contrast))
            self._set_uniform(self._prog_height_extract, "u_brightness", float(state.height.brightness))
            self._draw_pass(pool.get("temp_a"), self._prog_height_extract)

            height_source_for_roughness = None

        # Separable Gaussian Blur on Height (temp_a -> temp_b -> temp_a)
        blur_px = float(state.height.blur) * res_scale
        if blur_px > 0.05:
            pool.get("temp_a").tex.use(location=0)
            self._set_uniform(self._prog_blur, "u_source", 0)
            self._set_uniform(self._prog_blur, "u_direction", (texel[0], 0.0))
            self._set_uniform(self._prog_blur, "u_radius", blur_px)
            self._draw_pass(pool.get("temp_b"), self._prog_blur)

            pool.get("temp_b").tex.use(location=0)
            self._set_uniform(self._prog_blur, "u_source", 0)
            self._set_uniform(self._prog_blur, "u_direction", (0.0, texel[1]))
            self._set_uniform(self._prog_blur, "u_radius", blur_px)
            self._draw_pass(pool.get("temp_a"), self._prog_blur)

        # Sharpen pass -> pool.height
        pool.get("temp_a").tex.use(location=0)
        self._set_uniform(self._prog_sharpen, "u_source", 0)
        self._set_uniform(self._prog_sharpen, "u_texel_size", texel)
        self._set_uniform(self._prog_sharpen, "u_amount", float(state.height.sharpen))
        self._draw_pass(pool.get("height"), self._prog_sharpen)

        # 4. Roughness Map
        rough_src = (
            height_source_for_roughness
            if height_source_for_roughness is not None
            else pool.get("height").tex
        )
        rough_src.use(location=0)
        self._set_uniform(self._prog_roughness, "u_source", 0)
        self._set_uniform(self._prog_roughness, "u_invert", 1 if state.roughness.invert else 0)
        self._set_uniform(self._prog_roughness, "u_brightness", float(state.roughness.brightness))
        self._set_uniform(self._prog_roughness, "u_contrast", float(state.roughness.contrast))
        self._set_uniform(self._prog_roughness, "u_level_min", float(state.roughness.level_min))
        self._set_uniform(self._prog_roughness, "u_level_max", float(state.roughness.level_max))
        self._set_uniform(self._prog_roughness, "u_gamma", float(state.roughness.gamma))
        self._draw_pass(pool.get("roughness"), self._prog_roughness)

        # 5. Sobel Normal Map from Height
        pool.get("height").tex.use(location=0)
        self._set_uniform(self._prog_normal, "u_height", 0)
        self._set_uniform(self._prog_normal, "u_texel_size", texel)
        self._set_uniform(self._prog_normal, "u_strength", float(state.normal.strength))
        self._set_uniform(self._prog_normal, "u_res_scale", res_scale)
        self._set_uniform(self._prog_normal, "u_invert_y", 1 if state.normal.invert_y else 0)
        self._draw_pass(pool.get("normal"), self._prog_normal)

        # 6. Height-based Horizon AO
        pool.get("height").tex.use(location=0)
        self._set_uniform(self._prog_ao, "u_height", 0)
        self._set_uniform(self._prog_ao, "u_texel_size", texel)
        self._set_uniform(self._prog_ao, "u_radius", float(state.ao.radius))
        self._set_uniform(self._prog_ao, "u_strength", float(state.ao.strength))
        self._set_uniform(self._prog_ao, "u_bias", float(state.ao.bias))
        self._set_uniform(self._prog_ao, "u_height_scale", float(state.ao.height_scale))
        self._draw_pass(pool.get("ao"), self._prog_ao)

        # 7. Optional Alpha Channel composition onto target map
        if state.alpha.enabled:
            target_key = state.alpha.target.value.lower()
            base_rt = pool.get(target_key)
            mask_tex = self._mask_tex if self._mask_tex is not None else self._dummy_white
            base_rt.tex.use(location=0)
            mask_tex.use(location=1)
            self._set_uniform(self._prog_alpha, "u_base", 0)
            self._set_uniform(self._prog_alpha, "u_mask", 1)
            self._set_uniform(self._prog_alpha, "u_mode", ALPHA_MODE_CODES[state.alpha.mode])
            self._set_uniform(self._prog_alpha, "u_solid_opacity", float(state.alpha.solid_opacity))
            self._set_uniform(self._prog_alpha, "u_threshold", float(state.alpha.threshold))
            self._set_uniform(self._prog_alpha, "u_softness", float(state.alpha.softness))
            self._set_uniform(self._prog_alpha, "u_invert", 1 if state.alpha.invert else 0)
            self._draw_pass(pool.get("temp_a"), self._prog_alpha)
            pool.swap(target_key, "temp_a")

        # 8. Channel Packer
        self._render_channel_pack(pool, state)

        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        return RenderTimings(pipeline_ms=elapsed_ms, resolution=res)

    def _render_channel_pack(self, pool: _PipelinePool, state: ForgeState) -> None:
        pool.get("albedo").tex.use(location=0)
        pool.get("normal").tex.use(location=1)
        pool.get("roughness").tex.use(location=2)
        pool.get("height").tex.use(location=3)
        pool.get("ao").tex.use(location=4)

        slots: Tuple[ChannelSlot, ...] = (
            state.packer.r,
            state.packer.g,
            state.packer.b,
            state.packer.a,
        )
        slot_keys = ("R", "G", "B", "A")
        for idx, slot_key in enumerate(slot_keys):
            ctex = self._custom_tex.get(slot_key)
            (ctex if ctex is not None else self._dummy_black).use(location=5 + idx)

        self._set_uniform(self._prog_pack, "u_albedo", 0)
        self._set_uniform(self._prog_pack, "u_normal", 1)
        self._set_uniform(self._prog_pack, "u_roughness", 2)
        self._set_uniform(self._prog_pack, "u_height", 3)
        self._set_uniform(self._prog_pack, "u_ao", 4)
        self._set_uniform(self._prog_pack, "u_custom_r", 5)
        self._set_uniform(self._prog_pack, "u_custom_g", 6)
        self._set_uniform(self._prog_pack, "u_custom_b", 7)
        self._set_uniform(self._prog_pack, "u_custom_a", 8)

        self._set_uniform(
            self._prog_pack,
            "u_source",
            tuple(CHANNEL_SOURCE_CODES[s.source] for s in slots),
        )
        self._set_uniform(
            self._prog_pack,
            "u_constant",
            tuple(float(s.constant) for s in slots),
        )
        self._set_uniform(
            self._prog_pack,
            "u_invert",
            tuple(1 if s.invert else 0 for s in slots),
        )
        self._set_uniform(
            self._prog_pack,
            "u_subchannel",
            tuple(SUBCHANNEL_CODES.get(s.custom_subchannel, 0) for s in slots),
        )

        self._draw_pass(pool.get("packed"), self._prog_pack)

    def render_pipeline(self, state: ForgeState, resolution: int | None = None) -> RenderTimings:
        res = int(resolution or state.preview_resolution)
        is_export = resolution is not None and res != state.preview_resolution
        pool = self._get_pool(res, is_export=is_export)
        t0 = time.perf_counter()
        self._run_pipeline_on_pool(pool, state)
        if resolution is not None:
            self.ctx.finish()
        timings = RenderTimings(
            pipeline_ms=(time.perf_counter() - t0) * 1000.0,
            resolution=res,
        )
        if not is_export:
            self._last_preview_timings = timings
            self._last_preview_state = copy.deepcopy(state)
            self._dirty = False
        else:
            self._last_export_state = copy.deepcopy(state)
        return timings

    def ensure_preview_updated(self, state: ForgeState) -> RenderTimings:
        res = state.preview_resolution
        if (
            self._dirty
            or self._preview_pool is None
            or self._preview_pool.resolution != res
            or self._last_preview_state != state
        ):
            return self.render_pipeline(state, resolution=None)
        return self._last_preview_timings

    def _map_texture_in_pool(
        self, pool: _PipelinePool, map_type: MapType, state: ForgeState
    ) -> Tuple[moderngl.Texture, bool]:
        """Return (texture, alpha_only_flag) for the requested MapType."""
        if map_type == MapType.ALPHA:
            target_key = state.alpha.target.value.lower()
            return pool.get(target_key).tex, True
        key_map = {
            MapType.ALBEDO: "albedo",
            MapType.NORMAL: "normal",
            MapType.ROUGHNESS: "roughness",
            MapType.HEIGHT: "height",
            MapType.AO: "ao",
            MapType.PACKED: "packed",
        }
        return pool.get(key_map[map_type]).tex, False

    def read_map(
        self,
        map_type: MapType,
        state: ForgeState,
        resolution: int | None = None,
        bit_depth: int = 8,
    ) -> np.ndarray:
        res = int(resolution or state.preview_resolution)
        is_export = resolution is not None and res != state.preview_resolution
        pool = self._get_pool(res, is_export=is_export)

        if is_export:
            if self._dirty or pool.resolution != res or self._last_export_state != state:
                self._run_pipeline_on_pool(pool, state)
                self._last_export_state = copy.deepcopy(state)
        else:
            if self._dirty or pool.resolution != res or self._last_preview_state != state:
                self._run_pipeline_on_pool(pool, state)
                self._last_preview_state = copy.deepcopy(state)
                self._dirty = False

        if map_type == MapType.ALPHA:
            target_key = state.alpha.target.value.lower()
            fbo = pool.get(target_key).fbo
        else:
            key = {
                MapType.ALBEDO: "albedo",
                MapType.NORMAL: "normal",
                MapType.ROUGHNESS: "roughness",
                MapType.HEIGHT: "height",
                MapType.AO: "ao",
                MapType.PACKED: "packed",
            }[map_type]
            fbo = pool.get(key).fbo

        if bit_depth == 16:
            if self._fbo_dtype == "nu2":
                raw = fbo.read(components=4, dtype="nu2")
                arr = np.frombuffer(raw, dtype=np.uint16).reshape((res, res, 4))
            elif self._fbo_dtype == "f2":
                raw = fbo.read(components=4, dtype="f2")
                flt = np.frombuffer(raw, dtype=np.float16).reshape((res, res, 4)).astype(np.float32)
                arr = np.clip(flt * 65535.0 + 0.5, 0.0, 65535.0).astype(np.uint16)
            else:
                raw = fbo.read(components=4, dtype="f1")
                arr8 = np.frombuffer(raw, dtype=np.uint8).reshape((res, res, 4))
                arr = (arr8.astype(np.uint32) * 257).astype(np.uint16)
        else:
            raw = fbo.read(components=4, dtype="f1")
            arr = np.frombuffer(raw, dtype=np.uint8).reshape((res, res, 4))

        if map_type == MapType.ALPHA:
            a = arr[..., 3:4]
            max_v = 65535 if bit_depth == 16 else 255
            opaque = np.full_like(a, max_v)
            arr = np.concatenate([a, a, a, opaque], axis=-1)

        # Flip OpenGL bottom-up rows to standard top-down image rows
        return np.ascontiguousarray(np.flipud(arr))

    def draw_viewport(
        self,
        qt_fbo: moderngl.Framebuffer,
        width: int,
        height: int,
        state: ForgeState,
    ) -> RenderTimings:
        """Render the live 2D or 3D PBR Sphere preview into Qt's active framebuffer."""
        timings = self.ensure_preview_updated(state)
        pool = self._preview_pool
        if pool is None:
            return timings

        qt_fbo.use()
        self.ctx.viewport = (0, 0, max(1, width), max(1, height))
        vp = state.viewport

        if vp.view_3d:
            self.ctx.enable(moderngl.DEPTH_TEST)
            self.ctx.disable(moderngl.CULL_FACE)
            qt_fbo.clear(0.055, 0.065, 0.082, 1.0, depth=1.0)
            self._draw_3d_sphere(pool, width, height, state)
        else:
            self.ctx.disable(moderngl.DEPTH_TEST)
            self.ctx.disable(moderngl.CULL_FACE)
            qt_fbo.clear(0.055, 0.065, 0.082, 1.0)
            self._draw_2d_canvas(pool, width, height, state)

        return timings

    def _draw_2d_canvas(
        self, pool: _PipelinePool, width: int, height: int, state: ForgeState
    ) -> None:
        vp = state.viewport
        after_tex, alpha_only = self._map_texture_in_pool(pool, vp.active_map, state)

        gen_mode = (
            state.input_mode
            if state.input_mode in (InputMode.IMAGE_TO_PBR, InputMode.PROCEDURAL)
            else self._last_generator_mode
        )
        if gen_mode == InputMode.IMAGE_TO_PBR:
            before_tex = self._source_tex if self._source_tex is not None else self._dummy_white
        else:
            before_tex = pool.get("procedural").tex

        after_tex.use(location=0)
        before_tex.use(location=1)
        self._set_uniform(self._prog_viewport2d, "u_after_tex", 0)
        self._set_uniform(self._prog_viewport2d, "u_before_tex", 1)
        self._set_uniform(self._prog_viewport2d, "u_viewport_size", (float(width), float(height)))
        self._set_uniform(self._prog_viewport2d, "u_zoom", float(vp.zoom))
        self._set_uniform(self._prog_viewport2d, "u_pan", (float(vp.pan_x), float(vp.pan_y)))
        self._set_uniform(self._prog_viewport2d, "u_tile_repeat", int(vp.tile_repeat))
        self._set_uniform(self._prog_viewport2d, "u_split_enabled", 1 if vp.split_enabled else 0)
        self._set_uniform(self._prog_viewport2d, "u_split_pos", float(vp.split_pos))
        isolate = vp.isolate_channel if vp.active_map == MapType.PACKED else -1
        self._set_uniform(self._prog_viewport2d, "u_isolate_channel", int(isolate))
        self._set_uniform(self._prog_viewport2d, "u_alpha_only", 1 if alpha_only else 0)

        self._quad_vao(self._prog_viewport2d).render(moderngl.TRIANGLE_STRIP)

    def _draw_3d_sphere(
        self, pool: _PipelinePool, width: int, height: int, state: ForgeState
    ) -> None:
        vp = state.viewport
        aspect = float(width) / float(max(1, height))
        proj = _perspective(math.radians(40.0), aspect, 0.1, 50.0)
        cam_pos = np.array([0.0, 0.0, float(vp.sphere_zoom)], dtype=np.float32)
        view = _look_at(
            cam_pos,
            np.array([0.0, 0.0, 0.0], dtype=np.float32),
            np.array([0.0, 1.0, 0.0], dtype=np.float32),
        )
        model = _rotation_yx(vp.sphere_yaw, vp.sphere_pitch)
        mvp = proj @ view @ model

        az = vp.light_azimuth
        el = vp.light_elevation
        light_dir = (
            math.cos(el) * math.sin(az),
            math.sin(el),
            math.cos(el) * math.cos(az),
        )

        pool.get("albedo").tex.use(location=0)
        pool.get("normal").tex.use(location=1)
        pool.get("roughness").tex.use(location=2)
        pool.get("ao").tex.use(location=3)
        pool.get("height").tex.use(location=4)

        self._set_uniform(self._prog_sphere, "u_albedo", 0)
        self._set_uniform(self._prog_sphere, "u_normal", 1)
        self._set_uniform(self._prog_sphere, "u_roughness", 2)
        self._set_uniform(self._prog_sphere, "u_ao", 3)
        self._set_uniform(self._prog_sphere, "u_height", 4)
        # ModernGL expects column-major bytes; transpose row-major NumPy matrices
        self._set_uniform(self._prog_sphere, "u_mvp", mvp.T.astype(np.float32).tobytes())
        self._set_uniform(self._prog_sphere, "u_model", model.T.astype(np.float32).tobytes())
        self._set_uniform(self._prog_sphere, "u_disp_strength", float(vp.disp_strength))
        self._set_uniform(self._prog_sphere, "u_camera_pos", tuple(float(c) for c in cam_pos))
        self._set_uniform(self._prog_sphere, "u_light_dir", light_dir)
        self._set_uniform(self._prog_sphere, "u_metallic", float(vp.metallic))
        self._set_uniform(self._prog_sphere, "u_invert_y", 1 if state.normal.invert_y else 0)

        self._sphere_vao.render(moderngl.TRIANGLES)

    def release(self) -> None:
        if self._preview_pool is not None:
            self._preview_pool.release()
            self._preview_pool = None
        if self._export_pool is not None:
            self._export_pool.release()
            self._export_pool = None
        for tex in (self._source_tex, self._mask_tex, self._dummy_white, self._dummy_black):
            if tex is not None:
                tex.release()
        for key, tex in self._custom_tex.items():
            if tex is not None:
                tex.release()
                self._custom_tex[key] = None
        for vao in self._quad_vaos.values():
            vao.release()
        self._quad_vaos.clear()
        self._quad_vbo.release()
        self._sphere_vao.release()
        self._sphere_vbo.release()
        self._sphere_ibo.release()
        if self._owns_ctx:
            self.ctx.release()
