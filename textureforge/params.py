"""Typed parameter dataclasses and enums for TextureForge."""

from __future__ import annotations

from dataclasses import dataclass, field
from enum import Enum
from typing import Tuple


class InputMode(str, Enum):
    IMAGE_TO_PBR = "image_to_pbr"
    PROCEDURAL = "procedural"
    CHANNEL_PACKER = "channel_packer"


class MapType(str, Enum):
    ALBEDO = "Albedo"
    NORMAL = "Normal"
    ROUGHNESS = "Roughness"
    HEIGHT = "Height"
    AO = "AO"
    ALPHA = "Alpha"
    PACKED = "Packed"


class ProceduralCategory(str, Enum):
    VORONOI = "Voronoi"
    NOISE = "Noise"
    CELLULAR = "Cellular"
    BRICK = "Brick"
    HEXAGON = "Hexagon"


class VoronoiMode(str, Enum):
    F1 = "F1"
    F2 = "F2"
    F2_MINUS_F1 = "F2 - F1 (Crackle)"
    EDGE_DISTANCE = "Distance to Edge"
    SMOOTH = "Smooth Voronoi"


class NoiseMode(str, Enum):
    FBM = "fBm (Perlin)"
    PERLIN = "Perlin"
    SIMPLEX = "Simplex"


class AlphaMode(str, Enum):
    SOLID = "Solid Opacity"
    LUMINANCE_THRESHOLD = "Luminance Threshold"
    MASK_IMAGE = "Uploaded Mask Image"


class AlphaTarget(str, Enum):
    ALBEDO = "Albedo"
    HEIGHT = "Height"
    ROUGHNESS = "Roughness"
    AO = "AO"
    NORMAL = "Normal"


class ChannelSource(str, Enum):
    AO = "AO"
    ROUGHNESS = "Roughness"
    HEIGHT = "Height"
    ALBEDO_LUM = "Albedo (Luminance)"
    ALBEDO_R = "Albedo (R)"
    ALBEDO_G = "Albedo (G)"
    ALBEDO_B = "Albedo (B)"
    NORMAL_X = "Normal (X/R)"
    NORMAL_Y = "Normal (Y/G)"
    NORMAL_Z = "Normal (Z/B)"
    CONSTANT = "Solid Value"
    CUSTOM_IMAGE = "Uploaded Image"


class ExportFormat(str, Enum):
    PNG_8 = "PNG (8-bit)"
    PNG_16 = "PNG (16-bit)"
    TGA = "TGA"
    JPG = "JPG"


EXPORT_RESOLUTIONS = {
    "1K (1024x1024)": 1024,
    "2K (2048x2048)": 2048,
    "4K (4096x4096)": 4096,
}

PREVIEW_RESOLUTIONS = {
    "512 px": 512,
    "1024 px": 1024,
    "2048 px": 2048,
}


@dataclass
class AlbedoParams:
    brightness: float = 0.0        # -0.5 .. 0.5
    contrast: float = 1.0          # 0.2 .. 2.5
    saturation: float = 1.0        # 0.0 .. 2.0
    hue: float = 0.0               # -0.5 .. 0.5 (normalized -180..180 deg)


@dataclass
class HeightParams:
    invert: bool = False
    blur: float = 0.0              # 0.0 .. 12.0 px (at 1K reference, scaled by res)
    sharpen: float = 0.0           # 0.0 .. 3.0
    contrast: float = 1.0          # 0.2 .. 3.0
    brightness: float = 0.0        # -0.5 .. 0.5


@dataclass
class NormalParams:
    strength: float = 2.5          # 0.0 .. 10.0
    invert_y: bool = False         # False = OpenGL (+Y), True = DirectX (-Y)


@dataclass
class RoughnessParams:
    invert: bool = False
    brightness: float = 0.0        # -0.5 .. 0.5
    contrast: float = 1.0          # 0.2 .. 3.0
    level_min: float = 0.0         # 0.0 .. 0.95
    level_max: float = 1.0         # 0.05 .. 1.0
    gamma: float = 1.0             # 0.2 .. 3.0


@dataclass
class AOParams:
    radius: float = 0.04           # UV radius 0.005 .. 0.15
    strength: float = 1.2          # 0.0 .. 3.0
    bias: float = 0.02             # 0.0 .. 0.2
    height_scale: float = 1.0      # 0.1 .. 4.0


@dataclass
class ProceduralParams:
    category: ProceduralCategory = ProceduralCategory.VORONOI
    voronoi_mode: VoronoiMode = VoronoiMode.F2_MINUS_F1
    noise_mode: NoiseMode = NoiseMode.FBM

    scale: float = 6.0             # 1.0 .. 32.0
    randomness: float = 0.85       # 0.0 .. 1.0 (jitter / variation)
    seed: float = 42.0             # 0.0 .. 9999.0
    distortion: float = 0.0        # 0.0 .. 1.0

    # Noise fBm controls
    octaves: int = 5               # 1 .. 8
    lacunarity: float = 2.0        # 1.2 .. 4.0
    gain: float = 0.5              # 0.1 .. 0.9

    # Brick & Hex controls
    columns: int = 4               # 1 .. 24
    rows: int = 8                  # 2 .. 32 (even for seamless stagger)
    mortar_width: float = 0.05     # 0.005 .. 0.25
    bevel: float = 0.06            # 0.0 .. 0.3
    row_offset: float = 0.5        # 0.0 .. 1.0

    # Smooth Voronoi / Cellular softness
    smoothness: float = 0.15       # 0.01 .. 0.5

    # Procedural color synthesis for matching Albedo
    color_low: Tuple[float, float, float] = (0.14, 0.15, 0.17)
    color_high: Tuple[float, float, float] = (0.68, 0.65, 0.60)
    color_variation: float = 0.22  # 0.0 .. 1.0


@dataclass
class AlphaParams:
    enabled: bool = False
    target: AlphaTarget = AlphaTarget.ALBEDO
    mode: AlphaMode = AlphaMode.SOLID
    solid_opacity: float = 1.0     # 0.0 .. 1.0
    threshold: float = 0.5         # 0.0 .. 1.0
    softness: float = 0.05         # 0.0 .. 0.5
    invert: bool = False


@dataclass
class ChannelSlot:
    source: ChannelSource = ChannelSource.AO
    constant: float = 1.0
    invert: bool = False
    custom_subchannel: str = "lum"  # "lum", "r", "g", "b", "a"
    custom_slot_key: str = "R"      # "R", "G", "B", "A"


@dataclass
class ChannelPackerParams:
    r: ChannelSlot = field(
        default_factory=lambda: ChannelSlot(source=ChannelSource.AO, custom_slot_key="R")
    )
    g: ChannelSlot = field(
        default_factory=lambda: ChannelSlot(source=ChannelSource.ROUGHNESS, custom_slot_key="G")
    )
    b: ChannelSlot = field(
        default_factory=lambda: ChannelSlot(source=ChannelSource.CONSTANT, constant=0.0, custom_slot_key="B")
    )
    a: ChannelSlot = field(
        default_factory=lambda: ChannelSlot(source=ChannelSource.CONSTANT, constant=1.0, custom_slot_key="A")
    )


@dataclass
class ViewportParams:
    active_map: MapType = MapType.ALBEDO
    view_3d: bool = False
    split_enabled: bool = False
    split_pos: float = 0.5         # 0.05 .. 0.95
    tile_repeat: int = 1           # 1, 2, 3
    zoom: float = 1.0              # 0.1 .. 16.0
    pan_x: float = 0.0
    pan_y: float = 0.0
    isolate_channel: int = -1      # -1 = RGBA/RGB, 0=R, 1=G, 2=B, 3=A

    # 3D PBR Sphere preview controls
    sphere_yaw: float = 0.35
    sphere_pitch: float = 0.25
    sphere_zoom: float = 3.3
    light_azimuth: float = 0.7
    light_elevation: float = 0.65
    disp_strength: float = 0.06
    metallic: float = 0.05
    auto_rotate: bool = False


@dataclass
class ForgeState:
    input_mode: InputMode = InputMode.IMAGE_TO_PBR
    preview_resolution: int = 1024
    albedo: AlbedoParams = field(default_factory=AlbedoParams)
    height: HeightParams = field(default_factory=HeightParams)
    normal: NormalParams = field(default_factory=NormalParams)
    roughness: RoughnessParams = field(default_factory=RoughnessParams)
    ao: AOParams = field(default_factory=AOParams)
    procedural: ProceduralParams = field(default_factory=ProceduralParams)
    alpha: AlphaParams = field(default_factory=AlphaParams)
    packer: ChannelPackerParams = field(default_factory=ChannelPackerParams)
    viewport: ViewportParams = field(default_factory=ViewportParams)
