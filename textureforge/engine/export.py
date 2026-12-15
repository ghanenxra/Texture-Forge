"""Image loading and multi-format PBR map export utilities."""

from __future__ import annotations

import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Tuple

import cv2
import numpy as np
from PIL import Image

from textureforge.engine.base import TextureBackend
from textureforge.params import ExportFormat, ForgeState, MapType


BATCH_EXPORT_MAPS: List[Tuple[MapType, str]] = [
    (MapType.ALBEDO, "Albedo"),
    (MapType.NORMAL, "Normal"),
    (MapType.ROUGHNESS, "Roughness"),
    (MapType.HEIGHT, "Height"),
    (MapType.AO, "AO"),
]

FORMAT_EXTENSIONS: Dict[ExportFormat, str] = {
    ExportFormat.PNG_8: ".png",
    ExportFormat.PNG_16: ".png",
    ExportFormat.TGA: ".tga",
    ExportFormat.JPG: ".jpg",
}


@dataclass
class ExportReport:
    files: List[Path]
    resolution: int
    render_ms: float
    total_ms: float


def load_image_rgba(path: str | Path) -> np.ndarray:
    """Load PNG/JPG/WEBP/TGA/BMP/TIFF into float32 (H, W, 4) in [0, 1], top-down."""
    file_path = Path(path)
    # Try OpenCV first (supports 16-bit PNGs natively via IMREAD_UNCHANGED)
    raw = cv2.imdecode(np.fromfile(str(file_path), dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    if raw is None:
        # Fallback to Pillow (handles WEBP variants, exotic profiles)
        with Image.open(file_path) as im:
            arr = np.asarray(im.convert("RGBA"), dtype=np.float32) / 255.0
            return np.ascontiguousarray(arr, dtype=np.float32)

    if raw.dtype == np.uint16:
        arr = raw.astype(np.float32) / 65535.0
    elif raw.dtype == np.uint8:
        arr = raw.astype(np.float32) / 255.0
    else:
        arr = np.clip(raw.astype(np.float32), 0.0, 1.0)

    if arr.ndim == 2:
        rgba = np.stack([arr, arr, arr, np.ones_like(arr)], axis=-1)
    elif arr.shape[2] == 3:
        rgb = arr[..., ::-1]  # BGR -> RGB
        rgba = np.concatenate([rgb, np.ones((*rgb.shape[:2], 1), dtype=np.float32)], axis=-1)
    elif arr.shape[2] == 4:
        rgba = arr[..., [2, 1, 0, 3]]  # BGRA -> RGBA
    else:
        rgb = arr[..., :3]
        rgba = np.concatenate([rgb, np.ones((*rgb.shape[:2], 1), dtype=np.float32)], axis=-1)

    return np.ascontiguousarray(np.clip(rgba, 0.0, 1.0), dtype=np.float32)


def _needs_alpha(arr: np.ndarray, map_type: MapType, state: ForgeState) -> bool:
    if map_type == MapType.PACKED:
        return True
    if state.alpha.enabled and map_type.value == state.alpha.target.value:
        return True
    max_val = 65535 if arr.dtype == np.uint16 else 255
    return bool(np.any(arr[..., 3] < max_val))


def save_array_to_file(
    arr: np.ndarray,
    output_path: str | Path,
    fmt: ExportFormat,
    include_alpha: bool,
) -> Path:
    """Save an (H, W, 4) uint8 or uint16 RGBA array to PNG/TGA/JPG cleanly."""
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)

    if fmt == ExportFormat.PNG_16:
        if arr.dtype != np.uint16:
            arr16 = (arr.astype(np.uint32) * 257).astype(np.uint16)
        else:
            arr16 = arr
        if include_alpha:
            bgra = arr16[..., [2, 1, 0, 3]]
            ok, buf = cv2.imencode(".png", bgra, [cv2.IMWRITE_PNG_COMPRESSION, 1])
        else:
            bgr = arr16[..., [2, 1, 0]]
            ok, buf = cv2.imencode(".png", bgr, [cv2.IMWRITE_PNG_COMPRESSION, 1])
        if not ok:
            raise RuntimeError(f"Failed to encode 16-bit PNG: {path}")
        path.write_bytes(buf.tobytes())
        return path

    # 8-bit formats (PNG_8, TGA, JPG)
    arr8 = (arr >> 8).astype(np.uint8) if arr.dtype == np.uint16 else arr.astype(np.uint8)

    if fmt == ExportFormat.JPG:
        img = Image.fromarray(arr8[..., :3], mode="RGB")
        img.save(path, format="JPEG", quality=95, subsampling=0)
    elif fmt == ExportFormat.TGA:
        mode = "RGBA" if include_alpha else "RGB"
        data = arr8 if include_alpha else arr8[..., :3]
        img = Image.fromarray(data, mode=mode)
        img.save(path, format="TGA")
    else:  # PNG_8
        mode = "RGBA" if include_alpha else "RGB"
        data = arr8 if include_alpha else arr8[..., :3]
        img = Image.fromarray(data, mode=mode)
        img.save(path, format="PNG", compress_level=1)

    return path


def export_single_map(
    backend: TextureBackend,
    state: ForgeState,
    map_type: MapType,
    output_path: str | Path,
    resolution: int,
    fmt: ExportFormat,
) -> ExportReport:
    """Render at target resolution (via offscreen FBO on GPU) and export one map."""
    t0 = time.perf_counter()
    bit_depth = 16 if fmt == ExportFormat.PNG_16 else 8
    timings = backend.render_pipeline(state, resolution=resolution)
    arr = backend.read_map(map_type, state, resolution=resolution, bit_depth=bit_depth)
    include_alpha = _needs_alpha(arr, map_type, state)
    out = save_array_to_file(arr, output_path, fmt, include_alpha=include_alpha)
    total_ms = (time.perf_counter() - t0) * 1000.0
    return ExportReport(
        files=[out],
        resolution=resolution,
        render_ms=timings.pipeline_ms,
        total_ms=total_ms,
    )


def export_all_maps(
    backend: TextureBackend,
    state: ForgeState,
    output_dir: str | Path,
    prefix: str,
    resolution: int,
    fmt: ExportFormat,
) -> ExportReport:
    """Render once at target resolution and export _Albedo, _Normal, _Roughness, _Height, _AO."""
    t0 = time.perf_counter()
    out_dir = Path(output_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    ext = FORMAT_EXTENSIONS[fmt]
    bit_depth = 16 if fmt == ExportFormat.PNG_16 else 8

    timings = backend.render_pipeline(state, resolution=resolution)
    jobs = []
    safe_prefix = prefix.strip() or "texture"

    for map_type, suffix in BATCH_EXPORT_MAPS:
        arr = backend.read_map(map_type, state, resolution=resolution, bit_depth=bit_depth)
        include_alpha = _needs_alpha(arr, map_type, state)
        target_path = out_dir / f"{safe_prefix}_{suffix}{ext}"
        jobs.append((arr, target_path, fmt, include_alpha))

    with ThreadPoolExecutor(max_workers=len(jobs)) as pool:
        saved = list(pool.map(lambda j: save_array_to_file(*j), jobs))

    total_ms = (time.perf_counter() - t0) * 1000.0
    return ExportReport(
        files=saved,
        resolution=resolution,
        render_ms=timings.pipeline_ms,
        total_ms=total_ms,
    )
