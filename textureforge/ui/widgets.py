"""Reusable dark-themed controls for TextureForge."""

from __future__ import annotations

from pathlib import Path
from typing import Callable, Optional, Tuple

import numpy as np
from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QColor, QDragEnterEvent, QDropEvent, QImage, QPixmap
from PySide6.QtWidgets import (
    QColorDialog,
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSizePolicy,
    QSlider,
    QVBoxLayout,
    QWidget,
)

SUPPORTED_EXTENSIONS = {".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp", ".tif", ".tiff"}


def is_supported_image_file(path: str | Path) -> bool:
    return Path(path).suffix.lower() in SUPPORTED_EXTENSIONS


class LabeledSlider(QWidget):
    """High-precision slider with numeric readout and double-click reset."""

    valueChanged = Signal(float)

    def __init__(
        self,
        label: str,
        min_val: float,
        max_val: float,
        default_val: float,
        decimals: int = 2,
        integer_step: bool = False,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self._min = float(min_val)
        self._max = float(max_val)
        self._default = float(default_val)
        self._decimals = decimals
        self._integer_step = integer_step
        self._steps = int(round(self._max - self._min)) if integer_step else 1000

        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 2, 0, 2)
        layout.setSpacing(3)

        top = QHBoxLayout()
        top.setContentsMargins(0, 0, 0, 0)
        self._title = QLabel(label)
        self._title.setToolTip("Double-click to reset to default")
        self._readout = QLabel()
        self._readout.setObjectName("NumericReadout")
        self._readout.setMinimumWidth(44)
        self._readout.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
        top.addWidget(self._title)
        top.addStretch(1)
        top.addWidget(self._readout)
        layout.addLayout(top)

        self._slider = QSlider(Qt.Orientation.Horizontal)
        self._slider.setRange(0, self._steps)
        self._slider.setSingleStep(1)
        self._slider.valueChanged.connect(self._on_slider_changed)
        layout.addWidget(self._slider)

        self.set_value(default_val, emit=False)

    def value(self) -> float:
        raw = self._slider.value()
        if self._integer_step:
            return float(self._min + raw)
        t = raw / float(max(1, self._steps))
        return self._min + t * (self._max - self._min)

    def set_value(self, val: float, emit: bool = False) -> None:
        clamped = max(self._min, min(self._max, float(val)))
        if self._integer_step:
            tick = int(round(clamped - self._min))
        else:
            span = max(1e-7, self._max - self._min)
            tick = int(round(((clamped - self._min) / span) * self._steps))
        self._slider.blockSignals(True)
        self._slider.setValue(tick)
        self._slider.blockSignals(False)
        self._update_readout(clamped)
        if emit:
            self.valueChanged.emit(clamped)

    def _update_readout(self, val: float) -> None:
        if self._integer_step or self._decimals == 0:
            self._readout.setText(f"{int(round(val))}")
        else:
            self._readout.setText(f"{val:.{self._decimals}f}")

    def _on_slider_changed(self, _tick: int) -> None:
        val = self.value()
        self._update_readout(val)
        self.valueChanged.emit(val)

    def mouseDoubleClickEvent(self, event) -> None:
        self.set_value(self._default, emit=True)
        super().mouseDoubleClickEvent(event)


class CollapsibleSection(QFrame):
    """Dark bordered accordion panel containing a vertical layout for controls."""

    def __init__(
        self,
        title: str,
        expanded: bool = True,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self.setObjectName("SectionCard")
        self._title = title
        self._expanded = expanded

        outer = QVBoxLayout(self)
        outer.setContentsMargins(6, 6, 6, 6)
        outer.setSpacing(6)

        self._header = QPushButton()
        self._header.setObjectName("SectionHeader")
        self._header.clicked.connect(self.toggle)
        outer.addWidget(self._header)

        self._body = QWidget()
        self.body_layout = QVBoxLayout(self._body)
        self.body_layout.setContentsMargins(6, 2, 6, 4)
        self.body_layout.setSpacing(6)
        outer.addWidget(self._body)

        self.set_expanded(expanded)

    def set_expanded(self, expanded: bool) -> None:
        self._expanded = expanded
        self._body.setVisible(expanded)
        arrow = "▾" if expanded else "▸"
        self._header.setText(f"{arrow}  {self._title}")

    def toggle(self) -> None:
        self.set_expanded(not self._expanded)

    def add_widget(self, widget: QWidget) -> None:
        self.body_layout.addWidget(widget)

    def add_layout(self, layout) -> None:
        self.body_layout.addLayout(layout)


class ColorSwatchButton(QPushButton):
    """Clickable color swatch opening QColorDialog and emitting normalized RGB."""

    colorChanged = Signal(tuple)

    def __init__(
        self,
        label: str,
        initial: Tuple[float, float, float] = (0.5, 0.5, 0.5),
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self._label = label
        self._rgb = tuple(float(c) for c in initial)
        self.clicked.connect(self._pick_color)
        self._refresh_style()

    def rgb(self) -> Tuple[float, float, float]:
        return self._rgb

    def set_rgb(self, rgb: Tuple[float, float, float], emit: bool = False) -> None:
        self._rgb = tuple(max(0.0, min(1.0, float(c))) for c in rgb)
        self._refresh_style()
        if emit:
            self.colorChanged.emit(self._rgb)

    def _refresh_style(self) -> None:
        r, g, b = [int(round(c * 255)) for c in self._rgb]
        lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
        fg = "#111419" if lum > 135 else "#f8fafc"
        self.setText(f"{self._label}  #{r:02X}{g:02X}{b:02X}")
        self.setStyleSheet(
            f"background-color: rgb({r},{g},{b}); color: {fg}; "
            f"border: 1px solid #3b4659; border-radius: 5px; padding: 5px 8px; font-weight: 600;"
        )

    def _pick_color(self) -> None:
        r, g, b = [int(round(c * 255)) for c in self._rgb]
        chosen = QColorDialog.getColor(QColor(r, g, b), self, f"Select {self._label}")
        if chosen.isValid():
            self.set_rgb((chosen.redF(), chosen.greenF(), chosen.blueF()), emit=True)


class DropZoneWidget(QFrame):
    """Drag-and-drop image selector with thumbnail preview and browse button."""

    fileDropped = Signal(str)
    cleared = Signal()

    def __init__(
        self,
        title: str = "Drop Image Here",
        subtitle: str = "PNG, JPG, WEBP, TGA",
        allow_clear: bool = False,
        parent: Optional[QWidget] = None,
    ) -> None:
        super().__init__(parent)
        self.setObjectName("DropZone")
        self.setAcceptDrops(True)
        self.setMinimumHeight(76)

        row = QHBoxLayout(self)
        row.setContentsMargins(10, 8, 10, 8)
        row.setSpacing(10)

        self._thumb = QLabel()
        self._thumb.setFixedSize(56, 56)
        self._thumb.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._thumb.setStyleSheet(
            "background-color: #111419; border: 1px solid #2b3341; border-radius: 5px;"
        )
        self._thumb.setText("IMG")
        row.addWidget(self._thumb)

        info = QVBoxLayout()
        info.setSpacing(2)
        self._title_lbl = QLabel(title)
        self._title_lbl.setStyleSheet("font-weight: 600; color: #e2e8f0;")
        self._sub_lbl = QLabel(subtitle)
        self._sub_lbl.setObjectName("MutedLabel")
        info.addWidget(self._title_lbl)
        info.addWidget(self._sub_lbl)

        btns = QHBoxLayout()
        btns.setSpacing(6)
        self._browse_btn = QPushButton("Browse...")
        self._browse_btn.setSizePolicy(QSizePolicy.Policy.Maximum, QSizePolicy.Policy.Fixed)
        self._browse_btn.clicked.connect(self._browse)
        btns.addWidget(self._browse_btn)

        self._clear_btn: Optional[QPushButton] = None
        if allow_clear:
            self._clear_btn = QPushButton("Clear")
            self._clear_btn.setSizePolicy(QSizePolicy.Policy.Maximum, QSizePolicy.Policy.Fixed)
            self._clear_btn.clicked.connect(self._on_clear)
            self._clear_btn.setVisible(False)
            btns.addWidget(self._clear_btn)

        btns.addStretch(1)
        info.addLayout(btns)
        row.addLayout(info, 1)

    def set_preview(self, name: str, rgba: Optional[np.ndarray]) -> None:
        if rgba is None:
            self._thumb.setPixmap(QPixmap())
            self._thumb.setText("NONE")
            self._title_lbl.setText("No Custom Image")
            self._sub_lbl.setText("Drop PNG, JPG, WEBP or browse")
            if self._clear_btn is not None:
                self._clear_btn.setVisible(False)
            return

        h, w = rgba.shape[:2]
        self._title_lbl.setText(name)
        self._sub_lbl.setText(f"{w} × {h} px")
        arr8 = np.clip(rgba * 255.0, 0.0, 255.0).astype(np.uint8)
        arr8 = np.ascontiguousarray(arr8)
        qimg = QImage(arr8.data, w, h, w * 4, QImage.Format.Format_RGBA8888)
        pix = QPixmap.fromImage(qimg).scaled(
            54,
            54,
            Qt.AspectRatioMode.KeepAspectRatio,
            Qt.TransformationMode.SmoothTransformation,
        )
        self._thumb.setText("")
        self._thumb.setPixmap(pix)
        if self._clear_btn is not None:
            self._clear_btn.setVisible(True)

    def _browse(self) -> None:
        path, _ = QFileDialog.getOpenFileName(
            self,
            "Open Texture Image",
            "",
            "Images (*.png *.jpg *.jpeg *.webp *.tga *.bmp *.tif *.tiff)",
        )
        if path:
            self.fileDropped.emit(path)

    def _on_clear(self) -> None:
        self.set_preview("", None)
        self.cleared.emit()

    def dragEnterEvent(self, event: QDragEnterEvent) -> None:
        if event.mimeData().hasUrls():
            for url in event.mimeData().urls():
                if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                    self.setProperty("dragActive", True)
                    self.style().unpolish(self)
                    self.style().polish(self)
                    event.acceptProposedAction()
                    return
        event.ignore()

    def dragLeaveEvent(self, event) -> None:
        self.setProperty("dragActive", False)
        self.style().unpolish(self)
        self.style().polish(self)
        super().dragLeaveEvent(event)

    def dropEvent(self, event: QDropEvent) -> None:
        self.setProperty("dragActive", False)
        self.style().unpolish(self)
        self.style().polish(self)
        for url in event.mimeData().urls():
            if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                self.fileDropped.emit(url.toLocalFile())
                event.acceptProposedAction()
                return
        event.ignore()
