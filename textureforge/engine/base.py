"""Abstract backend interface and shared data structures."""

from __future__ import annotations

from abc import ABC, abstractmethod
from dataclasses import dataclass

import numpy as np

from textureforge.params import ForgeState, MapType


@dataclass
class BackendInfo:
    is_gpu: bool
    label: str
    renderer: str
    version: str


@dataclass
class RenderTimings:
    pipeline_ms: float
    resolution: int


def make_default_sample_image(size: int = 512) -> np.ndarray:
    """Create a rich tileable sample stone/metal test image (H, W, 4) float32 [0,1].

    Used so Mode A starts with an immediately useful texture before the user
    drops their own file, while remaining crisp and seamlessly tileable.
    """
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    tau = 2.0 * np.pi

    # Multi-frequency periodic stone/panel pattern
    w1 = np.sin(tau * 4.0 * x) * np.cos(tau * 4.0 * y)
    w2 = 0.5 * np.sin(tau * 8.0 * x + 1.1) * np.sin(tau * 8.0 * y + 0.4)
    w3 = 0.25 * np.cos(tau * 16.0 * (x + y))
    w4 = 0.15 * np.sin(tau * 32.0 * x) * np.cos(tau * 32.0 * y)

    grid_x = np.abs(np.sin(tau * 2.0 * x))
    grid_y = np.abs(np.sin(tau * 2.0 * y))
    grooves = np.minimum(grid_x, grid_y)
    grooves = np.clip((grooves - 0.06) / 0.10, 0.0, 1.0)

    detail = 0.5 + 0.28 * w1 + 0.16 * w2 + 0.10 * w3 + 0.06 * w4
    base = np.clip(detail * (0.35 + 0.65 * grooves), 0.0, 1.0)

    r = np.clip(base * 0.78 + 0.10, 0.0, 1.0)
    g = np.clip(base * 0.74 + 0.11, 0.0, 1.0)
    b = np.clip(base * 0.70 + 0.13, 0.0, 1.0)
    a = np.ones_like(base)
    return np.stack([r, g, b, a], axis=-1).astype(np.float32)


class TextureBackend(ABC):
    """Unified interface implemented by GPUBackend (ModernGL) and CPUBackend."""

    @property
    @abstractmethod
    def info(self) -> BackendInfo:
        """Return runtime backend identification and GPU/CPU metadata."""

    @abstractmethod
    def set_source_image(self, rgba: np.ndarray) -> None:
        """Upload/assign source image as float32 (H, W, 4) in [0, 1] top-down."""

    @abstractmethod
    def set_mask_image(self, rgba: np.ndarray | None) -> None:
        """Upload/assign alpha mask image as float32 (H, W, 4) in [0, 1] or None."""

    @abstractmethod
    def set_packer_custom_image(self, slot: str, rgba: np.ndarray | None) -> None:
        """Upload/assign custom image for channel packer slot ('R', 'G', 'B', 'A')."""

    @abstractmethod
    def render_pipeline(self, state: ForgeState, resolution: int | None = None) -> RenderTimings:
        """Execute all PBR / procedural / alpha / channel-packer passes."""

    @abstractmethod
    def read_map(
        self,
        map_type: MapType,
        state: ForgeState,
        resolution: int | None = None,
        bit_depth: int = 8,
    ) -> np.ndarray:
        """Render if needed and return (H, W, 4) uint8 or uint16 top-down array."""

    @abstractmethod
    def release(self) -> None:
        """Release allocated GPU/CPU resources."""
