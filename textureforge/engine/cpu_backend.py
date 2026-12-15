"""NumPy + OpenCV CPU fallback backend when OpenGL 3.3+ is unavailable."""

from __future__ import annotations

import copy
import math
import time
from typing import Dict, Optional, Tuple

import cv2
import numpy as np

from textureforge.engine.base import (
    BackendInfo,
    RenderTimings,
    TextureBackend,
    make_default_sample_image,
)
from textureforge.params import (
    AlphaMode,
    ChannelSlot,
    ChannelSource,
    ForgeState,
    InputMode,
    MapType,
    NoiseMode,
    ProceduralCategory,
    VoronoiMode,
)

TAU = 2.0 * math.pi


def _resize_rgba(img: np.ndarray, size: int) -> np.ndarray:
    if img.shape[0] == size and img.shape[1] == size:
        return img
    return cv2.resize(img, (size, size), interpolation=cv2.INTER_LINEAR).astype(np.float32)


def _luma(rgb: np.ndarray) -> np.ndarray:
    return (
        rgb[..., 0] * 0.2126 + rgb[..., 1] * 0.7152 + rgb[..., 2] * 0.0722
    ).astype(np.float32)


def _apply_hsv_adjust(
    rgb: np.ndarray, brightness: float, contrast: float, saturation: float, hue: float
) -> np.ndarray:
    out = rgb.copy()
    if abs(hue) > 1e-4:
        # Vectorized RGB -> HSV -> RGB
        r, g, b = out[..., 0], out[..., 1], out[..., 2]
        maxc = np.maximum(np.maximum(r, g), b)
        minc = np.minimum(np.minimum(r, g), b)
        v = maxc
        delt = maxc - minc
        s = np.where(maxc > 1e-7, delt / np.maximum(maxc, 1e-7), 0.0)
        rc = (maxc - r) / np.maximum(delt, 1e-7)
        gc = (maxc - g) / np.maximum(delt, 1e-7)
        bc = (maxc - b) / np.maximum(delt, 1e-7)
        h = np.where(
            delt < 1e-7,
            0.0,
            np.where(
                r == maxc,
                bc - gc,
                np.where(g == maxc, 2.0 + rc - bc, 4.0 + gc - rc),
            ),
        )
        h = np.mod((h / 6.0) + hue, 1.0)
        i = np.floor(h * 6.0).astype(np.int32)
        f = (h * 6.0) - i
        p = v * (1.0 - s)
        q = v * (1.0 - s * f)
        t = v * (1.0 - s * (1.0 - f))
        i_mod = np.mod(i, 6)
        r_out = np.select(
            [i_mod == 0, i_mod == 1, i_mod == 2, i_mod == 3, i_mod == 4, i_mod == 5],
            [v, q, p, p, t, v],
        )
        g_out = np.select(
            [i_mod == 0, i_mod == 1, i_mod == 2, i_mod == 3, i_mod == 4, i_mod == 5],
            [t, v, v, q, p, p],
        )
        b_out = np.select(
            [i_mod == 0, i_mod == 1, i_mod == 2, i_mod == 3, i_mod == 4, i_mod == 5],
            [p, p, t, v, v, q],
        )
        out = np.stack([r_out, g_out, b_out], axis=-1).astype(np.float32)

    lum = _luma(out)[..., None]
    out = lum + (out - lum) * saturation
    out = (out - 0.5) * contrast + 0.5 + brightness
    return np.clip(out, 0.0, 1.0).astype(np.float32)


def _hash21_periodic(px: np.ndarray, py: np.ndarray, period_x: float, period_y: float, seed: float) -> np.ndarray:
    cx = np.mod(np.floor(px + 0.5), period_x)
    cy = np.mod(np.floor(py + 0.5), period_y)
    p3x = np.mod(cx * 0.1031 + seed * 0.0173, 1.0)
    p3y = np.mod(cy * 0.1031 + seed * 0.0173, 1.0)
    p3z = p3x
    dot_p = p3x * (p3y + 33.33) + p3y * (p3z + 33.33) + p3z * (p3x + 33.33)
    p3x = p3x + dot_p
    p3y = p3y + dot_p
    p3z = p3z + dot_p
    return np.mod((p3x + p3y) * p3z, 1.0).astype(np.float32)


def _hash22_periodic(
    px: np.ndarray, py: np.ndarray, period_x: float, period_y: float, seed: float
) -> Tuple[np.ndarray, np.ndarray]:
    cx = np.mod(np.floor(px + 0.5), period_x)
    cy = np.mod(np.floor(py + 0.5), period_y)
    p3x = np.mod(cx * 0.1031 + seed * 0.0137, 1.0)
    p3y = np.mod(cy * 0.1030 + seed * 0.0137, 1.0)
    p3z = np.mod(cx * 0.0973 + seed * 0.0137, 1.0)
    dot_p = p3x * (p3y + 33.33) + p3y * (p3z + 33.33) + p3z * (p3x + 33.33)
    p3x = p3x + dot_p
    p3y = p3y + dot_p
    p3z = p3z + dot_p
    rx = np.mod((p3x + p3y) * p3z, 1.0).astype(np.float32)
    ry = np.mod((p3x + p3z) * p3y, 1.0).astype(np.float32)
    return rx, ry


def _pnoise2_periodic(u: np.ndarray, v: np.ndarray, period: float, seed: float) -> np.ndarray:
    px = u * period
    py = v * period
    ix = np.floor(px)
    iy = np.floor(py)
    fx = px - ix
    fy = py - iy
    ux = fx * fx * fx * (fx * (fx * 6.0 - 15.0) + 10.0)
    uy = fy * fy * fy * (fy * (fy * 6.0 - 15.0) + 10.0)

    def corner(ox: float, oy: float) -> np.ndarray:
        ang = _hash21_periodic(ix + ox, iy + oy, period, period, seed) * TAU
        gx = np.cos(ang)
        gy = np.sin(ang)
        return gx * (fx - ox) + gy * (fy - oy)

    n00 = corner(0.0, 0.0)
    n10 = corner(1.0, 0.0)
    n01 = corner(0.0, 1.0)
    n11 = corner(1.0, 1.0)
    nx0 = n00 + (n10 - n00) * ux
    nx1 = n01 + (n11 - n01) * ux
    return ((nx0 + (nx1 - nx0) * uy) * 1.41421356).astype(np.float32)


def _periodic_warp_uv(
    u: np.ndarray, v: np.ndarray, distortion: float, freq: float, seed: float
) -> Tuple[np.ndarray, np.ndarray]:
    if distortion <= 1e-4:
        return u, v
    p = max(1.0, round(freq))
    wx = _pnoise2_periodic(u, v, p, seed + 11.3) * 0.65 + _pnoise2_periodic(u, v, p * 2.0, seed + 29.7) * 0.35
    wy = _pnoise2_periodic(u, v, p, seed + 47.1) * 0.65 + _pnoise2_periodic(u, v, p * 2.0, seed + 73.9) * 0.35
    return np.mod(u + wx * distortion * 0.09, 1.0), np.mod(v + wy * distortion * 0.09, 1.0)


def _smoothstep(edge0: float, edge1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - edge0) / max(edge1 - edge0, 1e-6), 0.0, 1.0)
    return (t * t * (3.0 - 2.0 * t)).astype(np.float32)


class CPUBackend(TextureBackend):
    """Pure NumPy + OpenCV fallback implementing the full TextureForge pipeline."""

    def __init__(self, reason: str = "OpenGL 3.3+ unavailable") -> None:
        self._info = BackendInfo(
            is_gpu=False,
            label=f"CPU Fallback: NumPy + OpenCV ({reason})",
            renderer="CPU (NumPy + OpenCV)",
            version="Fallback",
        )
        self._source_rgba: np.ndarray = make_default_sample_image(512)
        self._mask_rgba: Optional[np.ndarray] = None
        self._custom_rgba: Dict[str, Optional[np.ndarray]] = {
            "R": None,
            "G": None,
            "B": None,
            "A": None,
        }
        self._maps: Dict[MapType, np.ndarray] = {}
        self._procedural_buf: Optional[np.ndarray] = None
        self._last_generator_mode: InputMode = InputMode.IMAGE_TO_PBR
        self._last_res = 0
        self._last_state: Optional[ForgeState] = None
        self._dirty = True

    @property
    def info(self) -> BackendInfo:
        return self._info

    def set_source_image(self, rgba: np.ndarray) -> None:
        self._source_rgba = np.ascontiguousarray(np.clip(rgba, 0.0, 1.0), dtype=np.float32)
        self._dirty = True

    def set_mask_image(self, rgba: Optional[np.ndarray]) -> None:
        self._mask_rgba = (
            None
            if rgba is None
            else np.ascontiguousarray(np.clip(rgba, 0.0, 1.0), dtype=np.float32)
        )
        self._dirty = True

    def set_packer_custom_image(self, slot: str, rgba: Optional[np.ndarray]) -> None:
        key = slot.upper()
        self._custom_rgba[key] = (
            None
            if rgba is None
            else np.ascontiguousarray(np.clip(rgba, 0.0, 1.0), dtype=np.float32)
        )
        self._dirty = True

    def _generate_procedural(self, res: int, state: ForgeState) -> np.ndarray:
        p = state.procedural
        # Top-down UV coordinates matching OpenGL layout (y=1 at top, y=0 at bottom)
        ys = (np.arange(res, dtype=np.float32) + 0.5) / float(res)
        xs = (np.arange(res, dtype=np.float32) + 0.5) / float(res)
        u, v = np.meshgrid(xs, 1.0 - ys)

        warp_freq = max(2.0, round(p.scale * 0.5))
        u, v = _periodic_warp_uv(u, v, p.distortion, warp_freq, p.seed)

        if p.category == ProceduralCategory.VORONOI:
            res_arr = self._eval_voronoi_cpu(u, v, state)
        elif p.category == ProceduralCategory.NOISE:
            res_arr = self._eval_noise_cpu(u, v, state)
        elif p.category == ProceduralCategory.CELLULAR:
            res_arr = self._eval_cellular_cpu(u, v, state)
        elif p.category == ProceduralCategory.BRICK:
            res_arr = self._eval_brick_cpu(u, v, state)
        else:
            res_arr = self._eval_hexagon_cpu(u, v, state)

        return res_arr

    def _eval_voronoi_cpu(self, u: np.ndarray, v: np.ndarray, state: ForgeState) -> np.ndarray:
        p = state.procedural
        period = max(1.0, round(p.scale))
        px = u * period
        py = v * period
        ipx = np.floor(px)
        ipy = np.floor(py)
        fpx = px - ipx
        fpy = py - ipy

        d1 = np.full_like(px, 8.0)
        d2 = np.full_like(px, 8.0)
        mrx = np.zeros_like(px)
        mry = np.zeros_like(px)
        mcx = np.zeros_like(px)
        mcy = np.zeros_like(px)
        smooth_sum = np.zeros_like(px)
        k_smooth = 28.0 + (3.5 - 28.0) * float(np.clip(p.smoothness, 0.0, 1.0))

        for j in (-1, 0, 1):
            for i in (-1, 0, 1):
                ox, oy = _hash22_periodic(ipx + i, ipy + j, period, period, p.seed)
                rx = i + (0.5 + p.randomness * (ox - 0.5)) - fpx
                ry = j + (0.5 + p.randomness * (oy - 0.5)) - fpy
                d = np.sqrt(rx * rx + ry * ry)
                smooth_sum += np.exp(-k_smooth * d)

                lt1 = d < d1
                d2 = np.where(lt1, d1, np.where(d < d2, d, d2))
                d1 = np.where(lt1, d, d1)
                mrx = np.where(lt1, rx, mrx)
                mry = np.where(lt1, ry, mry)
                mcx = np.where(lt1, float(i), mcx)
                mcy = np.where(lt1, float(j), mcy)

        cell_rand = _hash21_periodic(ipx + mcx, ipy + mcy, period, period, p.seed + 17.0)
        smooth_val = np.clip(-np.log(np.maximum(smooth_sum, 1e-6)) / k_smooth, 0.0, 1.0)

        if p.voronoi_mode == VoronoiMode.EDGE_DISTANCE:
            edge_dist = np.full_like(px, 8.0)
            for j in (-2, -1, 0, 1, 2):
                for i in (-2, -1, 0, 1, 2):
                    gx = mcx + i
                    gy = mcy + j
                    ox, oy = _hash22_periodic(ipx + gx, ipy + gy, period, period, p.seed)
                    rx = gx + (0.5 + p.randomness * (ox - 0.5)) - fpx
                    ry = gy + (0.5 + p.randomness * (oy - 0.5)) - fpy
                    dx = rx - mrx
                    dy = ry - mry
                    len2 = dx * dx + dy * dy
                    valid = len2 > 1e-6
                    inv_l = np.where(valid, 1.0 / np.sqrt(np.maximum(len2, 1e-6)), 0.0)
                    proj = 0.5 * (mrx + rx) * (dx * inv_l) + 0.5 * (mry + ry) * (dy * inv_l)
                    edge_dist = np.where(valid, np.minimum(edge_dist, proj), edge_dist)
            h = np.clip(edge_dist * 2.0, 0.0, 1.0)
        elif p.voronoi_mode == VoronoiMode.F1:
            h = np.clip(d1, 0.0, 1.0)
        elif p.voronoi_mode == VoronoiMode.F2:
            h = np.clip(d2 / 1.41421356, 0.0, 1.0)
        elif p.voronoi_mode == VoronoiMode.F2_MINUS_F1:
            h = np.clip(d2 - d1, 0.0, 1.0)
        else:
            h = smooth_val

        return np.stack([h, cell_rand, np.clip(d2 - d1, 0.0, 1.0)], axis=-1).astype(np.float32)

    def _eval_cellular_cpu(self, u: np.ndarray, v: np.ndarray, state: ForgeState) -> np.ndarray:
        p = state.procedural
        period = max(1.0, round(p.scale))
        px, py = u * period, v * period
        ipx, ipy = np.floor(px), np.floor(py)
        fpx, fpy = px - ipx, py - ipy
        d1 = np.full_like(px, 8.0)
        d2 = np.full_like(px, 8.0)
        mcx = np.zeros_like(px)
        mcy = np.zeros_like(px)

        for j in (-1, 0, 1):
            for i in (-1, 0, 1):
                ox, oy = _hash22_periodic(ipx + i, ipy + j, period, period, p.seed)
                rx = i + (0.5 + p.randomness * (ox - 0.5)) - fpx
                ry = j + (0.5 + p.randomness * (oy - 0.5)) - fpy
                d = np.sqrt(rx * rx + ry * ry)
                lt1 = d < d1
                d2 = np.where(lt1, d1, np.where(d < d2, d, d2))
                d1 = np.where(lt1, d, d1)
                mcx = np.where(lt1, float(i), mcx)
                mcy = np.where(lt1, float(j), mcy)

        cell_rand = _hash21_periodic(ipx + mcx, ipy + mcy, period, period, p.seed + 19.0)
        dome = np.clip(1.0 - d1 * 1.35, 0.0, 1.0)
        border = _smoothstep(0.0, max(0.02, p.smoothness * 0.9), d2 - d1)
        pwr = 0.65 + (1.85 - 0.65) * float(np.clip(p.smoothness, 0.0, 1.0))
        h = np.clip(np.power(dome, pwr) * border, 0.0, 1.0)
        return np.stack([h, cell_rand, border], axis=-1).astype(np.float32)

    def _eval_noise_cpu(self, u: np.ndarray, v: np.ndarray, state: ForgeState) -> np.ndarray:
        p = state.procedural
        val = np.zeros_like(u)
        if p.noise_mode == NoiseMode.PERLIN:
            freq = max(1.0, round(p.scale))
            val = _pnoise2_periodic(u, v, freq, p.seed) * 0.5 + 0.5
        else:
            amp = 0.5
            norm = 0.0
            freq = max(1.0, round(p.scale))
            octs = max(1, min(8, p.octaves))
            for o in range(octs):
                p_oct = max(1.0, round(freq))
                val += amp * _pnoise2_periodic(u, v, p_oct, p.seed + o * 31.7)
                norm += amp
                freq *= p.lacunarity
                amp *= p.gain
            val = (val / max(norm, 1e-5)) * 0.5 + 0.5

        val = np.clip(val, 0.0, 1.0).astype(np.float32)
        return np.stack([val, val, np.ones_like(val)], axis=-1)

    def _eval_brick_cpu(self, u: np.ndarray, v: np.ndarray, state: ForgeState) -> np.ndarray:
        p = state.procedural
        cols = max(1.0, float(p.columns))
        rows = max(2.0, 2.0 * math.floor((p.rows + 1.0) * 0.5))
        sx = u * cols
        sy = v * rows
        row_id = np.floor(sy)
        sx = sx + np.mod(row_id, 2.0) * p.row_offset
        cell_x = np.floor(sx)
        fx = sx - cell_x
        fy = sy - row_id

        rand_v = _hash21_periodic(cell_x, row_id, cols, rows, p.seed)
        dx = np.minimum(fx, 1.0 - fx)
        dy = np.minimum(fy, 1.0 - fy)
        aspect = cols / rows
        mx = p.mortar_width * 0.5 * aspect
        my = p.mortar_width * 0.5
        bx = max(1e-4, p.bevel * aspect)
        by = max(1e-4, p.bevel)

        brick_mask = _smoothstep(mx, mx + bx, dx) * _smoothstep(my, my + by, dy)
        grain = _pnoise2_periodic(u, v, max(cols, rows) * 4.0, p.seed + 91.0) * 0.04
        brick_h = (0.68 + 0.32 * (0.5 + (rand_v - 0.5) * p.randomness)) + grain
        h = np.clip(0.08 + (brick_h - 0.08) * brick_mask, 0.0, 1.0)
        return np.stack([h, rand_v, brick_mask], axis=-1).astype(np.float32)

    def _eval_hexagon_cpu(self, u: np.ndarray, v: np.ndarray, state: ForgeState) -> np.ndarray:
        p = state.procedural
        nx = max(2.0, round(p.scale))
        ny = max(1.0, round(p.scale / 1.7320508))
        rx, ry = 1.0, 1.7320508
        hx, hy = 0.5, ry * 0.5

        px = u * nx
        py = v * (ny * ry)
        ax = np.mod(px, rx) - hx
        ay = np.mod(py, ry) - hy
        bx = np.mod(px - hx, rx) - hx
        by = np.mod(py - hy, ry) - hy

        use_a = (ax * ax + ay * ay) < (bx * bx + by * by)
        gvx = np.where(use_a, ax, bx)
        gvy = np.where(use_a, ay, by)
        idx = np.where(use_a, np.floor(px / rx), np.floor((px - hx) / rx))
        idy = np.where(use_a, np.floor(py / ry), np.floor((py - hy) / ry))

        rand_a = _hash21_periodic(idx, idy, nx, ny, p.seed + 3.1)
        rand_b = _hash21_periodic(idx, idy, nx, ny, p.seed + 17.7)
        rand_v = np.where(use_a, rand_a, rand_b)

        apx = np.abs(gvx)
        apy = np.abs(gvy)
        hex_d = np.maximum(apx * 0.5 + apy * 0.8660254, apx)
        edge_d = 0.5 - hex_d

        mortar = p.mortar_width * 0.5
        bevel = max(0.005, p.bevel)
        hex_mask = _smoothstep(mortar, mortar + bevel, edge_d)
        grain = _pnoise2_periodic(u, v, nx * 3.5, p.seed + 67.0) * 0.035
        tile_h = (0.65 + 0.35 * (0.5 + (rand_v - 0.5) * p.randomness)) + grain
        h = np.clip(0.06 + (tile_h - 0.06) * hex_mask, 0.0, 1.0)
        return np.stack([h, rand_v, hex_mask], axis=-1).astype(np.float32)

    def _blur_sharpen_height(self, h: np.ndarray, state: ForgeState, res: int) -> np.ndarray:
        res_scale = float(res) / 1024.0
        out = h.copy()
        if state.height.invert:
            out = 1.0 - out
        out = np.clip((out - 0.5) * state.height.contrast + 0.5 + state.height.brightness, 0.0, 1.0)

        blur_px = state.height.blur * res_scale
        if blur_px > 0.05:
            sigma = max(0.5, blur_px * 0.65)
            pad = min(res // 2, int(math.ceil(sigma * 3.0)))
            if pad > 0:
                padded = np.pad(out, ((pad, pad), (pad, pad)), mode="wrap")
                blurred = cv2.GaussianBlur(padded, (0, 0), sigmaX=sigma, sigmaY=sigma)
                out = blurred[pad:-pad, pad:-pad]

        if state.height.sharpen > 0.001:
            pad = 1
            padded = np.pad(out, ((pad, pad), (pad, pad)), mode="wrap")
            kernel = np.array(
                [[0.0625, 0.125, 0.0625], [0.125, 0.25, 0.125], [0.0625, 0.125, 0.0625]],
                dtype=np.float32,
            )
            soft = cv2.filter2D(padded, -1, kernel)[1:-1, 1:-1]
            out = np.clip(out + state.height.sharpen * (out - soft), 0.0, 1.0)

        return out.astype(np.float32)

    def _compute_normal(self, h: np.ndarray, state: ForgeState, res: int) -> np.ndarray:
        # Top-down array: row-1 is UP (+dy), row+1 is DOWN (-dy)
        tl = np.roll(np.roll(h, 1, axis=0), 1, axis=1)
        t = np.roll(h, 1, axis=0)
        tr = np.roll(np.roll(h, 1, axis=0), -1, axis=1)
        l = np.roll(h, 1, axis=1)
        r = np.roll(h, -1, axis=1)
        bl = np.roll(np.roll(h, -1, axis=0), 1, axis=1)
        b = np.roll(h, -1, axis=0)
        br = np.roll(np.roll(h, -1, axis=0), -1, axis=1)

        dX = (tr + 2.0 * r + br) - (tl + 2.0 * l + bl)
        dY = (tl + 2.0 * t + tr) - (bl + 2.0 * b + br)

        s = state.normal.strength * max(0.25, float(res) / 1024.0)
        nx = -dX * s
        ny = -dY * s
        if state.normal.invert_y:
            ny = -ny
        nz = np.ones_like(nx)
        inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
        rgb = np.stack([nx * inv_len, ny * inv_len, nz * inv_len], axis=-1) * 0.5 + 0.5
        a = np.ones_like(nx)[..., None]
        return np.concatenate([np.clip(rgb, 0.0, 1.0), a], axis=-1).astype(np.float32)

    def _compute_ao(self, h: np.ndarray, state: ForgeState, res: int) -> np.ndarray:
        ao_p = state.ao
        if ao_p.strength <= 0.001:
            ones = np.ones((res, res, 4), dtype=np.float32)
            return ones

        num_dirs = 8
        num_steps = 4
        bias_sin = math.sin(min(0.95, max(0.0, ao_p.bias)) * math.pi * 0.5)
        h_scale = ao_p.height_scale * 0.14
        occ_sum = np.zeros_like(h)

        for d in range(num_dirs):
            ang = (d / float(num_dirs)) * TAU
            dx_dir = math.cos(ang)
            dy_dir = math.sin(ang)
            max_sin = np.full_like(h, bias_sin)
            for s in range(1, num_steps + 1):
                frac = (s - 0.5) / float(num_steps)
                t = frac * frac * 0.45 + frac * 0.55
                dist = max(1e-5, t * ao_p.radius)
                sx = int(round(dx_dir * dist * res))
                sy = int(round(-dy_dir * dist * res))
                hs = np.roll(np.roll(h, sy, axis=0), sx, axis=1)
                dh = (hs - h) * h_scale
                hsin = (dh / np.sqrt(dh * dh + dist * dist)) * (1.0 - t * t)
                max_sin = np.maximum(max_sin, hsin)
            occ_sum += np.maximum(0.0, max_sin - bias_sin)

        occ = (occ_sum / float(num_dirs)) * ao_p.strength * 2.1
        ao = np.clip(1.0 - occ, 0.0, 1.0)
        return np.stack([ao, ao, ao, np.ones_like(ao)], axis=-1).astype(np.float32)

    def _apply_alpha(self, base: np.ndarray, res: int, state: ForgeState) -> np.ndarray:
        a_p = state.alpha
        out = base.copy()
        if a_p.mode == AlphaMode.SOLID:
            alpha = np.full((res, res), float(np.clip(a_p.solid_opacity, 0.0, 1.0)), dtype=np.float32)
        elif a_p.mode == AlphaMode.LUMINANCE_THRESHOLD:
            lum = _luma(base[..., :3])
            edge = max(0.001, a_p.softness * 0.5)
            alpha = _smoothstep(a_p.threshold - edge, a_p.threshold + edge, lum)
        else:
            if self._mask_rgba is None:
                alpha = np.ones((res, res), dtype=np.float32)
            else:
                m = _resize_rgba(self._mask_rgba, res)
                alpha = _luma(m[..., :3])
        if a_p.invert:
            alpha = 1.0 - alpha
        out[..., 3] = np.clip(alpha, 0.0, 1.0)
        return out

    def _eval_pack_slot(self, slot: ChannelSlot, res: int) -> np.ndarray:
        src = slot.source
        if src == ChannelSource.AO:
            v = self._maps[MapType.AO][..., 0]
        elif src == ChannelSource.ROUGHNESS:
            v = self._maps[MapType.ROUGHNESS][..., 0]
        elif src == ChannelSource.HEIGHT:
            v = self._maps[MapType.HEIGHT][..., 0]
        elif src == ChannelSource.ALBEDO_LUM:
            v = _luma(self._maps[MapType.ALBEDO][..., :3])
        elif src == ChannelSource.ALBEDO_R:
            v = self._maps[MapType.ALBEDO][..., 0]
        elif src == ChannelSource.ALBEDO_G:
            v = self._maps[MapType.ALBEDO][..., 1]
        elif src == ChannelSource.ALBEDO_B:
            v = self._maps[MapType.ALBEDO][..., 2]
        elif src == ChannelSource.NORMAL_X:
            v = self._maps[MapType.NORMAL][..., 0]
        elif src == ChannelSource.NORMAL_Y:
            v = self._maps[MapType.NORMAL][..., 1]
        elif src == ChannelSource.NORMAL_Z:
            v = self._maps[MapType.NORMAL][..., 2]
        elif src == ChannelSource.CONSTANT:
            v = np.full((res, res), float(slot.constant), dtype=np.float32)
        else:
            img = self._custom_rgba.get(slot.custom_slot_key.upper())
            if img is None:
                v = np.zeros((res, res), dtype=np.float32)
            else:
                rimg = _resize_rgba(img, res)
                sub = slot.custom_subchannel
                if sub == "r":
                    v = rimg[..., 0]
                elif sub == "g":
                    v = rimg[..., 1]
                elif sub == "b":
                    v = rimg[..., 2]
                elif sub == "a":
                    v = rimg[..., 3]
                else:
                    v = _luma(rimg[..., :3])
        if slot.invert:
            v = 1.0 - v
        return np.clip(v, 0.0, 1.0).astype(np.float32)

    def render_pipeline(self, state: ForgeState, resolution: int | None = None) -> RenderTimings:
        t0 = time.perf_counter()
        res = int(resolution or state.preview_resolution)
        if state.input_mode in (InputMode.IMAGE_TO_PBR, InputMode.PROCEDURAL):
            self._last_generator_mode = state.input_mode
        gen_mode = self._last_generator_mode

        if gen_mode == InputMode.IMAGE_TO_PBR:
            src = _resize_rgba(self._source_rgba, res)
            alb_rgb = _apply_hsv_adjust(
                src[..., :3],
                state.albedo.brightness,
                state.albedo.contrast,
                state.albedo.saturation,
                state.albedo.hue,
            )
            albedo = np.concatenate([alb_rgb, src[..., 3:4]], axis=-1)
            raw_h = _luma(src[..., :3])
            rough_in = raw_h
        else:
            proc = self._generate_procedural(res, state)
            self._procedural_buf = proc
            p = state.procedural
            t = np.clip(
                proc[..., 0] + (proc[..., 1] - 0.5) * p.color_variation * proc[..., 2],
                0.0,
                1.0,
            )[..., None]
            c_low = np.array(p.color_low, dtype=np.float32).reshape(1, 1, 3)
            c_high = np.array(p.color_high, dtype=np.float32).reshape(1, 1, 3)
            alb_rgb = c_low + (c_high - c_low) * t
            alb_rgb = _apply_hsv_adjust(
                alb_rgb,
                state.albedo.brightness,
                state.albedo.contrast,
                state.albedo.saturation,
                state.albedo.hue,
            )
            albedo = np.concatenate([alb_rgb, np.ones((res, res, 1), dtype=np.float32)], axis=-1)
            raw_h = proc[..., 0]
            rough_in = None

        h = self._blur_sharpen_height(raw_h, state, res)
        height = np.stack([h, h, h, np.ones_like(h)], axis=-1).astype(np.float32)

        r_val = h if rough_in is None else rough_in
        if state.roughness.invert:
            r_val = 1.0 - r_val
        r_val = (r_val - 0.5) * state.roughness.contrast + 0.5 + state.roughness.brightness
        span = max(1e-4, state.roughness.level_max - state.roughness.level_min)
        r_val = np.clip((r_val - state.roughness.level_min) / span, 0.0, 1.0)
        r_val = np.clip(np.power(r_val, 1.0 / max(0.05, state.roughness.gamma)), 0.0, 1.0)
        roughness = np.stack([r_val, r_val, r_val, np.ones_like(r_val)], axis=-1).astype(np.float32)

        normal = self._compute_normal(h, state, res)
        ao = self._compute_ao(h, state, res)

        self._maps = {
            MapType.ALBEDO: albedo,
            MapType.HEIGHT: height,
            MapType.NORMAL: normal,
            MapType.ROUGHNESS: roughness,
            MapType.AO: ao,
        }

        if state.alpha.enabled:
            target_mt = MapType(state.alpha.target.value)
            self._maps[target_mt] = self._apply_alpha(self._maps[target_mt], res, state)

        r_ch = self._eval_pack_slot(state.packer.r, res)
        g_ch = self._eval_pack_slot(state.packer.g, res)
        b_ch = self._eval_pack_slot(state.packer.b, res)
        a_ch = self._eval_pack_slot(state.packer.a, res)
        self._maps[MapType.PACKED] = np.stack([r_ch, g_ch, b_ch, a_ch], axis=-1).astype(np.float32)

        self._last_res = res
        self._last_state = copy.deepcopy(state)
        self._dirty = False
        return RenderTimings(
            pipeline_ms=(time.perf_counter() - t0) * 1000.0,
            resolution=res,
        )

    def read_map(
        self,
        map_type: MapType,
        state: ForgeState,
        resolution: int | None = None,
        bit_depth: int = 8,
    ) -> np.ndarray:
        res = int(resolution or state.preview_resolution)
        if self._dirty or not self._maps or self._last_res != res or self._last_state != state:
            self.render_pipeline(state, resolution=res)

        if map_type == MapType.ALPHA:
            target_mt = MapType(state.alpha.target.value)
            a = self._maps[target_mt][..., 3]
            arr_f = np.stack([a, a, a, np.ones_like(a)], axis=-1)
        else:
            arr_f = self._maps[map_type]

        if bit_depth == 16:
            return np.clip(arr_f * 65535.0 + 0.5, 0.0, 65535.0).astype(np.uint16)
        return np.clip(arr_f * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)

    def render_software_preview(self, width: int, height: int, state: ForgeState) -> np.ndarray:
        """Render a software 2D or 3D Sphere fallback preview image (H, W, 3) uint8."""
        res = state.preview_resolution
        self.render_pipeline(state, resolution=res)
        vp = state.viewport

        if vp.view_3d:
            # Simple analytical Lambert/Blinn-Phong software sphere preview on CPU
            w, h = max(64, width), max(64, height)
            side = min(w, h)
            rad = int(side * 0.36)
            yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
            nx = (xx - w * 0.5) / max(1.0, float(rad))
            ny = -(yy - h * 0.5) / max(1.0, float(rad))
            r2 = nx * nx + ny * ny
            inside = r2 <= 1.0
            nz = np.sqrt(np.maximum(0.0, 1.0 - r2))

            u = np.mod(np.arctan2(nx, nz) / TAU + vp.sphere_yaw / TAU + 0.5, 1.0)
            v = np.clip(np.arccos(np.clip(ny, -1.0, 1.0)) / math.pi, 0.0, 0.9999)
            ix = np.clip((u * res).astype(np.int32), 0, res - 1)
            iy = np.clip((v * res).astype(np.int32), 0, res - 1)

            alb = self._maps[MapType.ALBEDO][iy, ix, :3]
            rough = self._maps[MapType.ROUGHNESS][iy, ix, 0:1]
            ao = self._maps[MapType.AO][iy, ix, 0:1]
            lx = math.cos(vp.light_elevation) * math.sin(vp.light_azimuth)
            ly = math.sin(vp.light_elevation)
            lz = math.cos(vp.light_elevation) * math.cos(vp.light_azimuth)
            ndotl = np.clip(nx * lx + ny * ly + nz * lz, 0.0, 1.0)[..., None]
            spec = np.power(np.clip(nz, 0.0, 1.0), 8.0 + 48.0 * (1.0 - rough[..., 0]))[..., None] * (1.0 - rough * 0.7)
            lit = np.clip((alb * (0.22 + 0.95 * ndotl) + spec * 0.35) * ao, 0.0, 1.0)
            bg = np.full((h, w, 3), 0.06, dtype=np.float32)
            out = np.where(inside[..., None], lit, bg)
            return np.clip(out * 255.0, 0.0, 255.0).astype(np.uint8)

        after_f = (
            self.read_map(vp.active_map, state, resolution=res, bit_depth=8).astype(np.float32)
            / 255.0
        )
        if vp.active_map == MapType.PACKED and vp.isolate_channel >= 0:
            ch = after_f[..., vp.isolate_channel : vp.isolate_channel + 1]
            after_rgb = np.repeat(ch, 3, axis=-1)
        else:
            after_rgb = after_f[..., :3] * after_f[..., 3:4] + 0.16 * (1.0 - after_f[..., 3:4])

        if vp.split_enabled:
            if self._last_generator_mode == InputMode.IMAGE_TO_PBR:
                before_f = _resize_rgba(self._source_rgba, res)[..., :3]
            else:
                bh = (
                    self._procedural_buf[..., 0:1]
                    if self._procedural_buf is not None
                    else self._maps[MapType.HEIGHT][..., 0:1]
                )
                before_f = np.repeat(bh, 3, axis=-1)
            split_col = int(np.clip(vp.split_pos, 0.05, 0.95) * res)
            after_rgb[:, :split_col, :] = before_f[:, :split_col, :]
            after_rgb[:, max(0, split_col - 1) : min(res, split_col + 2), :] = np.array(
                [0.22, 0.74, 0.97], dtype=np.float32
            )

        if vp.tile_repeat > 1:
            after_rgb = np.tile(after_rgb, (vp.tile_repeat, vp.tile_repeat, 1))
        return np.clip(after_rgb * 255.0, 0.0, 255.0).astype(np.uint8)

    def release(self) -> None:
        self._maps.clear()
        self._procedural_buf = None
