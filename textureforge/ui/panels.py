"""Control sidebar panels: Image-to-PBR, Procedural, Channel Packer, Alpha, Export."""

from __future__ import annotations

from pathlib import Path
from typing import Dict, Optional

import numpy as np
from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QDragEnterEvent, QDropEvent
from PySide6.QtWidgets import (
    QCheckBox,
    QComboBox,
    QFileDialog,
    QFrame,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QScrollArea,
    QVBoxLayout,
    QWidget,
)

from textureforge.params import (
    EXPORT_RESOLUTIONS,
    PREVIEW_RESOLUTIONS,
    AlphaMode,
    AlphaTarget,
    ChannelSlot,
    ChannelSource,
    ExportFormat,
    ForgeState,
    NoiseMode,
    ProceduralCategory,
    VoronoiMode,
)
from textureforge.ui.widgets import (
    CollapsibleSection,
    ColorSwatchButton,
    DropZoneWidget,
    LabeledSlider,
    is_supported_image_file,
)


class PBRDerivedControls(QWidget):
    """Reusable Height, Normal, Roughness, and AO parameter sections."""

    stateChanged = Signal()

    def __init__(
        self,
        state: ForgeState,
        include_albedo: bool = True,
        expanded_by_default: bool = True,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self._state = state
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(8)

        self._include_albedo = include_albedo
        if include_albedo:
            sec_alb = CollapsibleSection("Albedo / Base Color", expanded=expanded_by_default)
            self.alb_bright = LabeledSlider("Brightness", -0.5, 0.5, state.albedo.brightness)
            self.alb_contrast = LabeledSlider("Contrast", 0.2, 2.5, state.albedo.contrast)
            self.alb_sat = LabeledSlider("Saturation", 0.0, 2.0, state.albedo.saturation)
            self.alb_hue = LabeledSlider("Hue Shift", -0.5, 0.5, state.albedo.hue)
            for w, attr in (
                (self.alb_bright, "brightness"),
                (self.alb_contrast, "contrast"),
                (self.alb_sat, "saturation"),
                (self.alb_hue, "hue"),
            ):
                w.valueChanged.connect(lambda v, a=attr: self._set_attr(self._state.albedo, a, v))
                sec_alb.add_widget(w)
            layout.addWidget(sec_alb)

        # Normal Map
        sec_norm = CollapsibleSection("Normal Map (GPU Sobel)", expanded=expanded_by_default)
        self.norm_strength = LabeledSlider("Normal Strength", 0.0, 10.0, state.normal.strength)
        self.norm_strength.valueChanged.connect(
            lambda v: self._set_attr(self._state.normal, "strength", v)
        )
        self.norm_invert_y = QCheckBox("Invert Y (DirectX -Y / unchecked = OpenGL +Y)")
        self.norm_invert_y.setChecked(state.normal.invert_y)
        self.norm_invert_y.toggled.connect(
            lambda chk: self._set_attr(self._state.normal, "invert_y", chk)
        )
        sec_norm.add_widget(self.norm_strength)
        sec_norm.add_widget(self.norm_invert_y)
        layout.addWidget(sec_norm)

        # Height / Displacement
        sec_h = CollapsibleSection("Height / Displacement", expanded=False)
        self.h_invert = QCheckBox("Invert Height")
        self.h_invert.setChecked(state.height.invert)
        self.h_invert.toggled.connect(lambda chk: self._set_attr(self._state.height, "invert", chk))
        self.h_contrast = LabeledSlider("Contrast", 0.2, 3.0, state.height.contrast)
        self.h_bright = LabeledSlider("Brightness", -0.5, 0.5, state.height.brightness)
        self.h_blur = LabeledSlider("Gaussian Blur (px)", 0.0, 12.0, state.height.blur, decimals=1)
        self.h_sharpen = LabeledSlider("Sharpen", 0.0, 3.0, state.height.sharpen)
        sec_h.add_widget(self.h_invert)
        for w, attr in (
            (self.h_contrast, "contrast"),
            (self.h_bright, "brightness"),
            (self.h_blur, "blur"),
            (self.h_sharpen, "sharpen"),
        ):
            w.valueChanged.connect(lambda v, a=attr: self._set_attr(self._state.height, a, v))
            sec_h.add_widget(w)
        layout.addWidget(sec_h)

        # Roughness Map
        sec_r = CollapsibleSection("Roughness Map", expanded=False)
        self.r_invert = QCheckBox("Invert Luminance")
        self.r_invert.setChecked(state.roughness.invert)
        self.r_invert.toggled.connect(
            lambda chk: self._set_attr(self._state.roughness, "invert", chk)
        )
        self.r_bright = LabeledSlider("Brightness", -0.5, 0.5, state.roughness.brightness)
        self.r_contrast = LabeledSlider("Contrast", 0.2, 3.0, state.roughness.contrast)
        self.r_min = LabeledSlider("Levels Min (Black)", 0.0, 0.95, state.roughness.level_min)
        self.r_max = LabeledSlider("Levels Max (White)", 0.05, 1.0, state.roughness.level_max)
        self.r_gamma = LabeledSlider("Levels Gamma", 0.2, 3.0, state.roughness.gamma)
        sec_r.add_widget(self.r_invert)
        for w, attr in (
            (self.r_bright, "brightness"),
            (self.r_contrast, "contrast"),
            (self.r_min, "level_min"),
            (self.r_max, "level_max"),
            (self.r_gamma, "gamma"),
        ):
            w.valueChanged.connect(lambda v, a=attr: self._set_attr(self._state.roughness, a, v))
            sec_r.add_widget(w)
        layout.addWidget(sec_r)

        # Ambient Occlusion
        sec_ao = CollapsibleSection("Ambient Occlusion (Horizon AO)", expanded=False)
        self.ao_strength = LabeledSlider("AO Strength", 0.0, 3.0, state.ao.strength)
        self.ao_radius = LabeledSlider("Sample Radius", 0.005, 0.15, state.ao.radius, decimals=3)
        self.ao_bias = LabeledSlider("Horizon Bias", 0.0, 0.2, state.ao.bias, decimals=3)
        self.ao_hscale = LabeledSlider("Height Scale", 0.1, 4.0, state.ao.height_scale)
        for w, attr in (
            (self.ao_strength, "strength"),
            (self.ao_radius, "radius"),
            (self.ao_bias, "bias"),
            (self.ao_hscale, "height_scale"),
        ):
            w.valueChanged.connect(lambda v, a=attr: self._set_attr(self._state.ao, a, v))
            sec_ao.add_widget(w)
        layout.addWidget(sec_ao)

    def _set_attr(self, obj, attr: str, value) -> None:
        if attr == "level_min" and value >= self._state.roughness.level_max - 0.02:
            value = self._state.roughness.level_max - 0.02
            self.r_min.set_value(value, emit=False)
        elif attr == "level_max" and value <= self._state.roughness.level_min + 0.02:
            value = self._state.roughness.level_min + 0.02
            self.r_max.set_value(value, emit=False)
        setattr(obj, attr, value)
        self.stateChanged.emit()

    def sync_from_state(self) -> None:
        st = self._state
        if self._include_albedo:
            self.alb_bright.set_value(st.albedo.brightness)
            self.alb_contrast.set_value(st.albedo.contrast)
            self.alb_sat.set_value(st.albedo.saturation)
            self.alb_hue.set_value(st.albedo.hue)

        self.norm_strength.set_value(st.normal.strength)
        self.norm_invert_y.blockSignals(True)
        self.norm_invert_y.setChecked(st.normal.invert_y)
        self.norm_invert_y.blockSignals(False)

        self.h_invert.blockSignals(True)
        self.h_invert.setChecked(st.height.invert)
        self.h_invert.blockSignals(False)
        self.h_contrast.set_value(st.height.contrast)
        self.h_bright.set_value(st.height.brightness)
        self.h_blur.set_value(st.height.blur)
        self.h_sharpen.set_value(st.height.sharpen)

        self.r_invert.blockSignals(True)
        self.r_invert.setChecked(st.roughness.invert)
        self.r_invert.blockSignals(False)
        self.r_bright.set_value(st.roughness.brightness)
        self.r_contrast.set_value(st.roughness.contrast)
        self.r_min.set_value(st.roughness.level_min)
        self.r_max.set_value(st.roughness.level_max)
        self.r_gamma.set_value(st.roughness.gamma)

        self.ao_strength.set_value(st.ao.strength)
        self.ao_radius.set_value(st.ao.radius)
        self.ao_bias.set_value(st.ao.bias)
        self.ao_hscale.set_value(st.ao.height_scale)


def _wrap_scroll(inner: QWidget) -> QScrollArea:
    scroll = QScrollArea()
    scroll.setWidgetResizable(True)
    scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
    scroll.setWidget(inner)
    return scroll


class ImageToPBRTab(QWidget):
    """Mode A: Drag-and-drop image to GPU-generated PBR maps."""

    imageDropped = Signal(str)
    stateChanged = Signal()

    def __init__(self, state: ForgeState, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)

        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(8)

        self.drop_zone = DropZoneWidget(
            title="Built-in Sample Pattern",
            subtitle="Drop PNG, JPG, WEBP or Browse",
        )
        self.drop_zone.fileDropped.connect(self.imageDropped.emit)
        layout.addWidget(self.drop_zone)

        self.pbr_controls = PBRDerivedControls(state, include_albedo=True, expanded_by_default=True)
        self.pbr_controls.stateChanged.connect(self.stateChanged.emit)
        layout.addWidget(self.pbr_controls)
        layout.addStretch(1)

        outer.addWidget(_wrap_scroll(content))


class ProceduralTab(QWidget):
    """Mode B: 100% seamless tileable GPU procedural textures + derived PBR maps."""

    stateChanged = Signal()

    def __init__(self, state: ForgeState, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._state = state
        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)

        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(8)

        # Pattern Selector & Generator Controls
        sec_gen = CollapsibleSection("Seamless Procedural Generator", expanded=True)
        cat_row = QHBoxLayout()
        cat_row.addWidget(QLabel("Pattern"))
        self.cat_combo = QComboBox()
        for cat in ProceduralCategory:
            self.cat_combo.addItem(cat.value, cat)
        self.cat_combo.currentIndexChanged.connect(self._on_category_changed)
        cat_row.addWidget(self.cat_combo, 1)
        sec_gen.add_layout(cat_row)

        # Voronoi Sub-mode
        self.vor_row_w = QWidget()
        vor_l = QHBoxLayout(self.vor_row_w)
        vor_l.setContentsMargins(0, 0, 0, 0)
        vor_l.addWidget(QLabel("Voronoi Mode"))
        self.vor_combo = QComboBox()
        for vm in VoronoiMode:
            self.vor_combo.addItem(vm.value, vm)
        self.vor_combo.setCurrentIndex(list(VoronoiMode).index(state.procedural.voronoi_mode))
        self.vor_combo.currentIndexChanged.connect(self._on_voronoi_changed)
        vor_l.addWidget(self.vor_combo, 1)
        sec_gen.add_widget(self.vor_row_w)

        # Noise Sub-mode
        self.noise_row_w = QWidget()
        noise_l = QHBoxLayout(self.noise_row_w)
        noise_l.setContentsMargins(0, 0, 0, 0)
        noise_l.addWidget(QLabel("Noise Type"))
        self.noise_combo = QComboBox()
        for nm in NoiseMode:
            self.noise_combo.addItem(nm.value, nm)
        self.noise_combo.setCurrentIndex(list(NoiseMode).index(state.procedural.noise_mode))
        self.noise_combo.currentIndexChanged.connect(self._on_noise_changed)
        noise_l.addWidget(self.noise_combo, 1)
        sec_gen.add_widget(self.noise_row_w)

        p = state.procedural
        self.sl_scale = LabeledSlider("Scale (Seamless Tile)", 1.0, 32.0, p.scale, decimals=1)
        self.sl_rand = LabeledSlider("Randomness / Jitter", 0.0, 1.0, p.randomness)
        self.sl_seed = LabeledSlider("Seed", 0.0, 500.0, p.seed, decimals=0, integer_step=True)
        self.sl_distort = LabeledSlider("Distortion", 0.0, 1.0, p.distortion)
        self.sl_smooth = LabeledSlider("Smoothness / Softness", 0.01, 0.5, p.smoothness)

        self.sl_octaves = LabeledSlider("Octaves", 1.0, 8.0, float(p.octaves), decimals=0, integer_step=True)
        self.sl_lacunarity = LabeledSlider("Lacunarity", 1.2, 4.0, p.lacunarity)
        self.sl_gain = LabeledSlider("Gain", 0.1, 0.9, p.gain)

        self.sl_cols = LabeledSlider("Columns", 1.0, 24.0, float(p.columns), decimals=0, integer_step=True)
        self.sl_rows = LabeledSlider("Rows (Even-Tiled)", 2.0, 32.0, float(p.rows), decimals=0, integer_step=True)
        self.sl_row_off = LabeledSlider("Row Stagger Offset", 0.0, 1.0, p.row_offset)
        self.sl_mortar = LabeledSlider("Mortar / Gap Width", 0.005, 0.25, p.mortar_width, decimals=3)
        self.sl_bevel = LabeledSlider("Bevel Width", 0.0, 0.3, p.bevel, decimals=3)

        bindings = [
            (self.sl_scale, "scale", False),
            (self.sl_rand, "randomness", False),
            (self.sl_seed, "seed", False),
            (self.sl_distort, "distortion", False),
            (self.sl_smooth, "smoothness", False),
            (self.sl_octaves, "octaves", True),
            (self.sl_lacunarity, "lacunarity", False),
            (self.sl_gain, "gain", False),
            (self.sl_cols, "columns", True),
            (self.sl_rows, "rows", True),
            (self.sl_row_off, "row_offset", False),
            (self.sl_mortar, "mortar_width", False),
            (self.sl_bevel, "bevel", False),
        ]
        for widget, attr, is_int in bindings:
            widget.valueChanged.connect(
                lambda v, a=attr, ii=is_int: self._set_proc_attr(a, int(round(v)) if ii else v)
            )
            sec_gen.add_widget(widget)

        layout.addWidget(sec_gen)

        # Procedural Surface Colors
        sec_col = CollapsibleSection("Procedural Albedo Palette", expanded=True)
        swatch_row = QHBoxLayout()
        self.btn_color_low = ColorSwatchButton("Crevice", p.color_low)
        self.btn_color_high = ColorSwatchButton("Surface", p.color_high)
        self.btn_color_low.colorChanged.connect(lambda c: self._set_proc_attr("color_low", c))
        self.btn_color_high.colorChanged.connect(lambda c: self._set_proc_attr("color_high", c))
        swatch_row.addWidget(self.btn_color_low)
        swatch_row.addWidget(self.btn_color_high)
        sec_col.add_layout(swatch_row)

        self.sl_col_var = LabeledSlider("Cell Color Variation", 0.0, 1.0, p.color_variation)
        self.sl_col_var.valueChanged.connect(lambda v: self._set_proc_attr("color_variation", v))
        sec_col.add_widget(self.sl_col_var)
        layout.addWidget(sec_col)

        # Shared Derived PBR Maps (Normal, Height, Roughness, AO)
        self.pbr_controls = PBRDerivedControls(
            state, include_albedo=True, expanded_by_default=False
        )
        self.pbr_controls.stateChanged.connect(self.stateChanged.emit)
        layout.addWidget(self.pbr_controls)
        layout.addStretch(1)

        outer.addWidget(_wrap_scroll(content))
        self._update_visibility()

    def _set_proc_attr(self, attr: str, value) -> None:
        setattr(self._state.procedural, attr, value)
        self.stateChanged.emit()

    def _on_category_changed(self) -> None:
        self._state.procedural.category = self.cat_combo.currentData()
        self._update_visibility()
        self.stateChanged.emit()

    def _on_voronoi_changed(self) -> None:
        self._state.procedural.voronoi_mode = self.vor_combo.currentData()
        self._update_visibility()
        self.stateChanged.emit()

    def _on_noise_changed(self) -> None:
        self._state.procedural.noise_mode = self.noise_combo.currentData()
        self._update_visibility()
        self.stateChanged.emit()

    def _update_visibility(self) -> None:
        cat = self._state.procedural.category
        is_vor = cat == ProceduralCategory.VORONOI
        is_noise = cat == ProceduralCategory.NOISE
        is_cell = cat == ProceduralCategory.CELLULAR
        is_brick = cat == ProceduralCategory.BRICK
        is_hex = cat == ProceduralCategory.HEXAGON

        self.vor_row_w.setVisible(is_vor)
        self.noise_row_w.setVisible(is_noise)

        self.sl_scale.setVisible(not is_brick)
        self.sl_rand.setVisible(is_vor or is_cell or is_brick or is_hex)
        self.sl_smooth.setVisible(
            is_cell or (is_vor and self._state.procedural.voronoi_mode == VoronoiMode.SMOOTH)
        )

        show_fbm = is_noise and self._state.procedural.noise_mode != NoiseMode.PERLIN
        self.sl_octaves.setVisible(show_fbm)
        self.sl_lacunarity.setVisible(show_fbm)
        self.sl_gain.setVisible(show_fbm)

        self.sl_cols.setVisible(is_brick)
        self.sl_rows.setVisible(is_brick)
        self.sl_row_off.setVisible(is_brick)
        self.sl_mortar.setVisible(is_brick or is_hex)
        self.sl_bevel.setVisible(is_brick or is_hex)


class ChannelSlotCard(QFrame):
    """Single R / G / B / A channel assignment card inside Channel Packer."""

    slotChanged = Signal()
    customFileSelected = Signal(str, str)  # slot_key, file_path
    customFileCleared = Signal(str)

    def __init__(
        self, slot_key: str, slot_label: str, slot: ChannelSlot, accent_hex: str
    ) -> None:
        super().__init__()
        self.setObjectName("SectionCard")
        self.setAcceptDrops(True)
        self._slot_key = slot_key
        self._slot = slot

        layout = QVBoxLayout(self)
        layout.setContentsMargins(8, 7, 8, 7)
        layout.setSpacing(6)

        header = QHBoxLayout()
        tag = QLabel(slot_key)
        tag.setFixedSize(22, 22)
        tag.setAlignment(Qt.AlignmentFlag.AlignCenter)
        tag.setStyleSheet(
            f"background-color: {accent_hex}; color: #0f172a; font-weight: 800; border-radius: 4px;"
        )
        header.addWidget(tag)
        header.addWidget(QLabel(slot_label))
        header.addStretch(1)

        self.chk_invert = QCheckBox("Invert")
        self.chk_invert.setChecked(slot.invert)
        self.chk_invert.toggled.connect(self._on_invert)
        header.addWidget(self.chk_invert)
        layout.addLayout(header)

        self.src_combo = QComboBox()
        for src in ChannelSource:
            self.src_combo.addItem(src.value, src)
        self.src_combo.setCurrentIndex(list(ChannelSource).index(slot.source))
        self.src_combo.currentIndexChanged.connect(self._on_source_changed)
        layout.addWidget(self.src_combo)

        self.sl_const = LabeledSlider("Solid Value", 0.0, 1.0, slot.constant)
        self.sl_const.valueChanged.connect(self._on_const_changed)
        layout.addWidget(self.sl_const)

        self.custom_row = QWidget()
        crow = QHBoxLayout(self.custom_row)
        crow.setContentsMargins(0, 0, 0, 0)
        crow.setSpacing(5)
        self.btn_browse = QPushButton("Load Map...")
        self.btn_browse.clicked.connect(self._browse)
        self.lbl_file = QLabel("No image")
        self.lbl_file.setObjectName("MutedLabel")
        self.sub_combo = QComboBox()
        for label, code in (("Lum", "lum"), ("R", "r"), ("G", "g"), ("B", "b"), ("A", "a")):
            self.sub_combo.addItem(label, code)
        self.sub_combo.currentIndexChanged.connect(self._on_sub_changed)
        crow.addWidget(self.btn_browse)
        crow.addWidget(self.lbl_file, 1)
        crow.addWidget(self.sub_combo)
        layout.addWidget(self.custom_row)

        self._sync_visibility()

    def sync_from_slot(self) -> None:
        self.src_combo.blockSignals(True)
        self.src_combo.setCurrentIndex(list(ChannelSource).index(self._slot.source))
        self.src_combo.blockSignals(False)

        self.chk_invert.blockSignals(True)
        self.chk_invert.setChecked(self._slot.invert)
        self.chk_invert.blockSignals(False)

        self.sl_const.set_value(self._slot.constant, emit=False)
        self._sync_visibility()

    def set_custom_filename(self, name: str) -> None:
        self.lbl_file.setText(name if name else "No image")

    def _sync_visibility(self) -> None:
        self.sl_const.setVisible(self._slot.source == ChannelSource.CONSTANT)
        self.custom_row.setVisible(self._slot.source == ChannelSource.CUSTOM_IMAGE)

    def _on_source_changed(self) -> None:
        self._slot.source = self.src_combo.currentData()
        self._sync_visibility()
        self.slotChanged.emit()

    def _on_const_changed(self, val: float) -> None:
        self._slot.constant = val
        self.slotChanged.emit()

    def _on_invert(self, chk: bool) -> None:
        self._slot.invert = chk
        self.slotChanged.emit()

    def _on_sub_changed(self) -> None:
        self._slot.custom_subchannel = self.sub_combo.currentData()
        self.slotChanged.emit()

    def _browse(self) -> None:
        path, _ = QFileDialog.getOpenFileName(
            self,
            f"Select Image for Channel {self._slot_key}",
            "",
            "Images (*.png *.jpg *.jpeg *.webp *.tga *.bmp *.tif *.tiff)",
        )
        if path:
            self.set_custom_filename(Path(path).name)
            self.customFileSelected.emit(self._slot_key, path)

    def dragEnterEvent(self, event: QDragEnterEvent) -> None:
        if event.mimeData().hasUrls():
            for url in event.mimeData().urls():
                if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                    event.acceptProposedAction()
                    return
        event.ignore()

    def dropEvent(self, event: QDropEvent) -> None:
        for url in event.mimeData().urls():
            if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                path = url.toLocalFile()
                self._slot.source = ChannelSource.CUSTOM_IMAGE
                self.sync_from_slot()
                self.set_custom_filename(Path(path).name)
                self.customFileSelected.emit(self._slot_key, path)
                event.acceptProposedAction()
                return
        event.ignore()


class ChannelPackerTab(QWidget):
    """Mode C: Dedicated RGBA Channel Packer (ORM, ARM, Mask Map, Custom)."""

    stateChanged = Signal()
    customFileSelected = Signal(str, str)

    def __init__(self, state: ForgeState, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._state = state
        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)

        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(8, 8, 8, 8)
        layout.setSpacing(8)

        preset_card = CollapsibleSection("Packing Presets", expanded=True)
        grid = QGridLayout()
        grid.setSpacing(6)
        presets = [
            ("ORM (UE)", self._preset_orm),
            ("ARM (Unity/Godot)", self._preset_arm),
            ("Mask (HDRP)", self._preset_hdrp),
            ("Albedo + Rough", self._preset_albedo_rough),
        ]
        for idx, (label, fn) in enumerate(presets):
            b = QPushButton(label)
            b.clicked.connect(fn)
            grid.addWidget(b, idx // 2, idx % 2)
        preset_card.add_layout(grid)
        layout.addWidget(preset_card)

        slots_meta = [
            ("R", "Red Channel", state.packer.r, "#f87171"),
            ("G", "Green Channel", state.packer.g, "#4ade80"),
            ("B", "Blue Channel", state.packer.b, "#60a5fa"),
            ("A", "Alpha Channel", state.packer.a, "#cbd5e1"),
        ]
        self._cards: Dict[str, ChannelSlotCard] = {}
        for key, title, slot_obj, accent in slots_meta:
            card = ChannelSlotCard(key, title, slot_obj, accent)
            card.slotChanged.connect(self.stateChanged.emit)
            card.customFileSelected.connect(self.customFileSelected.emit)
            self._cards[key] = card
            layout.addWidget(card)

        layout.addStretch(1)
        outer.addWidget(_wrap_scroll(content))

    def _apply_preset(self, r_cfg, g_cfg, b_cfg, a_cfg) -> None:
        pk = self._state.packer
        for slot, (src, const, inv) in zip((pk.r, pk.g, pk.b, pk.a), (r_cfg, g_cfg, b_cfg, a_cfg)):
            slot.source = src
            slot.constant = const
            slot.invert = inv
        for card in self._cards.values():
            card.sync_from_slot()
        self.stateChanged.emit()

    def _preset_orm(self) -> None:
        self._apply_preset(
            (ChannelSource.AO, 1.0, False),
            (ChannelSource.ROUGHNESS, 1.0, False),
            (ChannelSource.CONSTANT, 0.0, False),
            (ChannelSource.CONSTANT, 1.0, False),
        )

    def _preset_arm(self) -> None:
        self._apply_preset(
            (ChannelSource.AO, 1.0, False),
            (ChannelSource.ROUGHNESS, 1.0, False),
            (ChannelSource.CONSTANT, 0.0, False),
            (ChannelSource.HEIGHT, 1.0, False),
        )

    def _preset_hdrp(self) -> None:
        self._apply_preset(
            (ChannelSource.CONSTANT, 0.0, False),
            (ChannelSource.AO, 1.0, False),
            (ChannelSource.HEIGHT, 1.0, False),
            (ChannelSource.ROUGHNESS, 1.0, True),  # Smoothness = 1 - Roughness
        )

    def _preset_albedo_rough(self) -> None:
        self._apply_preset(
            (ChannelSource.ALBEDO_R, 1.0, False),
            (ChannelSource.ALBEDO_G, 1.0, False),
            (ChannelSource.ALBEDO_B, 1.0, False),
            (ChannelSource.ROUGHNESS, 1.0, False),
        )


class AlphaPanel(CollapsibleSection):
    """Collapsible Alpha Channel tool usable across any texture map."""

    stateChanged = Signal()
    maskDropped = Signal(str)
    maskCleared = Signal()

    def __init__(self, state: ForgeState, parent: Optional[QWidget] = None) -> None:
        super().__init__("Alpha Channel Tool", expanded=False, parent=parent)
        self._state = state

        top_row = QHBoxLayout()
        self.chk_enable = QCheckBox("Apply Alpha")
        self.chk_enable.setChecked(state.alpha.enabled)
        self.chk_enable.toggled.connect(self._on_enabled)
        top_row.addWidget(self.chk_enable)

        top_row.addStretch(1)
        top_row.addWidget(QLabel("Target:"))
        self.target_combo = QComboBox()
        for tgt in AlphaTarget:
            self.target_combo.addItem(tgt.value, tgt)
        self.target_combo.currentIndexChanged.connect(self._on_target)
        top_row.addWidget(self.target_combo)
        self.add_layout(top_row)

        mode_row = QHBoxLayout()
        mode_row.addWidget(QLabel("Source"))
        self.mode_combo = QComboBox()
        for am in AlphaMode:
            self.mode_combo.addItem(am.value, am)
        self.mode_combo.currentIndexChanged.connect(self._on_mode)
        mode_row.addWidget(self.mode_combo, 1)
        self.add_layout(mode_row)

        self.sl_opacity = LabeledSlider("Solid Opacity", 0.0, 1.0, state.alpha.solid_opacity)
        self.sl_opacity.valueChanged.connect(lambda v: self._set_attr("solid_opacity", v))
        self.add_widget(self.sl_opacity)

        self.sl_thresh = LabeledSlider("Luminance Threshold", 0.0, 1.0, state.alpha.threshold)
        self.sl_thresh.valueChanged.connect(lambda v: self._set_attr("threshold", v))
        self.add_widget(self.sl_thresh)

        self.sl_soft = LabeledSlider("Threshold Softness", 0.0, 0.5, state.alpha.softness)
        self.sl_soft.valueChanged.connect(lambda v: self._set_attr("softness", v))
        self.add_widget(self.sl_soft)

        self.mask_drop = DropZoneWidget(
            title="Alpha Mask Image",
            subtitle="Drop grayscale mask or Browse",
            allow_clear=True,
        )
        self.mask_drop.fileDropped.connect(self.maskDropped.emit)
        self.mask_drop.cleared.connect(self.maskCleared.emit)
        self.add_widget(self.mask_drop)

        self.chk_invert = QCheckBox("Invert Alpha")
        self.chk_invert.setChecked(state.alpha.invert)
        self.chk_invert.toggled.connect(lambda chk: self._set_attr("invert", chk))
        self.add_widget(self.chk_invert)

        self._sync_visibility()

    def _set_attr(self, attr: str, value) -> None:
        setattr(self._state.alpha, attr, value)
        self.stateChanged.emit()

    def _on_enabled(self, chk: bool) -> None:
        self._state.alpha.enabled = chk
        self.stateChanged.emit()

    def _on_target(self) -> None:
        self._state.alpha.target = self.target_combo.currentData()
        self.stateChanged.emit()

    def _on_mode(self) -> None:
        self._state.alpha.mode = self.mode_combo.currentData()
        self._sync_visibility()
        self.stateChanged.emit()

    def _sync_visibility(self) -> None:
        mode = self._state.alpha.mode
        self.sl_opacity.setVisible(mode == AlphaMode.SOLID)
        self.sl_thresh.setVisible(mode == AlphaMode.LUMINANCE_THRESHOLD)
        self.sl_soft.setVisible(mode == AlphaMode.LUMINANCE_THRESHOLD)
        self.mask_drop.setVisible(mode == AlphaMode.MASK_IMAGE)


class ExportBar(QFrame):
    """Bottom workstation bar for preview quality, export resolution/format, and batch export."""

    previewResolutionChanged = Signal(int)
    exportSingleRequested = Signal(int, object, str)
    exportAllRequested = Signal(int, object, str)

    def __init__(self, state: ForgeState, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setObjectName("ExportBar")
        layout = QHBoxLayout(self)
        layout.setContentsMargins(12, 8, 12, 8)
        layout.setSpacing(10)

        layout.addWidget(QLabel("Viewport"))
        self.preview_combo = QComboBox()
        for label, val in PREVIEW_RESOLUTIONS.items():
            self.preview_combo.addItem(label, val)
        self.preview_combo.setCurrentIndex(1)  # 1024 px default
        self.preview_combo.currentIndexChanged.connect(
            lambda: self.previewResolutionChanged.emit(self.preview_combo.currentData())
        )
        layout.addWidget(self.preview_combo)

        layout.addWidget(QLabel("Export Res"))
        self.res_combo = QComboBox()
        for label, val in EXPORT_RESOLUTIONS.items():
            self.res_combo.addItem(label, val)
        self.res_combo.setCurrentIndex(1)  # 2K default
        layout.addWidget(self.res_combo)

        layout.addWidget(QLabel("Format"))
        self.fmt_combo = QComboBox()
        for fmt in ExportFormat:
            self.fmt_combo.addItem(fmt.value, fmt)
        layout.addWidget(self.fmt_combo)

        layout.addWidget(QLabel("Prefix"))
        self.prefix_edit = QLineEdit("textureforge_mat")
        self.prefix_edit.setFixedWidth(150)
        layout.addWidget(self.prefix_edit)

        self.status_lbl = QLabel("")
        self.status_lbl.setObjectName("MutedLabel")
        layout.addWidget(self.status_lbl, 1)

        self.btn_export_one = QPushButton("Export Current Map")
        self.btn_export_one.clicked.connect(
            lambda: self.exportSingleRequested.emit(
                self.res_combo.currentData(),
                self.fmt_combo.currentData(),
                self.prefix_edit.text().strip() or "texture",
            )
        )
        layout.addWidget(self.btn_export_one)

        self.btn_export_all = QPushButton("Export All Maps")
        self.btn_export_all.setObjectName("PrimaryButton")
        self.btn_export_all.clicked.connect(
            lambda: self.exportAllRequested.emit(
                self.res_combo.currentData(),
                self.fmt_combo.currentData(),
                self.prefix_edit.text().strip() or "texture",
            )
        )
        layout.addWidget(self.btn_export_all)

    def set_prefix(self, prefix: str) -> None:
        clean = "".join(c if (c.isalnum() or c in "-_") else "_" for c in prefix).strip("_")
        if clean:
            self.prefix_edit.setText(clean)

    def set_status(self, text: str, success: bool = True) -> None:
        self.status_lbl.setObjectName("StatusSuccess" if (success and text) else "MutedLabel")
        self.status_lbl.style().unpolish(self.status_lbl)
        self.status_lbl.style().polish(self.status_lbl)
        self.status_lbl.setText(text)
