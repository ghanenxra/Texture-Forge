"""Live GPU-accelerated (ModernGL) and CPU-fallback interactive viewport."""

from __future__ import annotations

from contextlib import contextmanager
import math
from typing import Iterator, Optional

import moderngl
import numpy as np
from PySide6.QtCore import Qt, QTimer, Signal
from PySide6.QtGui import QDragEnterEvent, QDropEvent, QImage, QPainter, QPixmap
from PySide6.QtOpenGLWidgets import QOpenGLWidget
from PySide6.QtWidgets import (
    QButtonGroup,
    QCheckBox,
    QFrame,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSlider,
    QStackedWidget,
    QVBoxLayout,
    QWidget,
)

from textureforge.engine.base import RenderTimings, TextureBackend
from textureforge.engine.cpu_backend import CPUBackend
from textureforge.engine.gpu_backend import GPUBackend
from textureforge.params import ForgeState, MapType
from textureforge.ui.widgets import is_supported_image_file


class _InteractiveCanvasMixin:
    """Shared 2D zoom/pan, split-screen drag, 3D orbit, and file drop logic."""

    def _init_interaction(self, state: ForgeState) -> None:
        self._state = state
        self._last_pos = None
        self._drag_mode: Optional[str] = None

    def _handle_drag_enter(self, event: QDragEnterEvent) -> None:
        if event.mimeData().hasUrls():
            for url in event.mimeData().urls():
                if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                    event.acceptProposedAction()
                    return
        event.ignore()

    def _handle_drop(self, event: QDropEvent, emit_fn) -> None:
        for url in event.mimeData().urls():
            if url.isLocalFile() and is_supported_image_file(url.toLocalFile()):
                emit_fn(url.toLocalFile())
                event.acceptProposedAction()
                return
        event.ignore()

    def _handle_mouse_press(self, event, width: int, height: int) -> None:
        self._last_pos = event.position()
        nx = event.position().x() / max(1.0, float(width))
        vp = self._state.viewport

        if not vp.view_3d and vp.split_enabled and abs(nx - vp.split_pos) < 0.025:
            self._drag_mode = "split"
            return

        if vp.view_3d:
            if (
                event.button() == Qt.MouseButton.RightButton
                or (event.modifiers() & Qt.KeyboardModifier.ShiftModifier)
            ):
                self._drag_mode = "light"
            else:
                self._drag_mode = "orbit"
        else:
            if event.button() in (Qt.MouseButton.LeftButton, Qt.MouseButton.MiddleButton):
                self._drag_mode = "pan"

    def _handle_mouse_move(
        self, event, width: int, height: int, widget: QWidget, notify_fn
    ) -> None:
        vp = self._state.viewport
        pos = event.position()
        nx = pos.x() / max(1.0, float(width))

        if self._drag_mode is None:
            if not vp.view_3d and vp.split_enabled and abs(nx - vp.split_pos) < 0.02:
                widget.setCursor(Qt.CursorShape.SplitHCursor)
            elif vp.view_3d:
                widget.setCursor(Qt.CursorShape.OpenHandCursor)
            else:
                widget.setCursor(Qt.CursorShape.ArrowCursor)
            return

        if self._last_pos is None:
            self._last_pos = pos
            return

        dx = pos.x() - self._last_pos.x()
        dy = pos.y() - self._last_pos.y()
        self._last_pos = pos

        if self._drag_mode == "split":
            vp.split_pos = max(0.05, min(0.95, nx))
        elif self._drag_mode == "pan":
            aspect = float(width) / max(1.0, float(height))
            vp.pan_x += (dx / max(1.0, float(width))) * aspect / 0.88
            vp.pan_y -= (dy / max(1.0, float(height))) / 0.88
        elif self._drag_mode == "orbit":
            vp.sphere_yaw += dx * 0.009
            vp.sphere_pitch = max(-1.45, min(1.45, vp.sphere_pitch + dy * 0.009))
        elif self._drag_mode == "light":
            vp.light_azimuth += dx * 0.01
            vp.light_elevation = max(-1.2, min(1.4, vp.light_elevation - dy * 0.01))

        widget.update()
        notify_fn()

    def _handle_mouse_release(self, widget: QWidget) -> None:
        self._drag_mode = None
        widget.setCursor(Qt.CursorShape.ArrowCursor)

    def _handle_wheel(self, event, width: int, height: int, widget: QWidget, notify_fn) -> None:
        delta = event.angleDelta().y()
        if delta == 0:
            return
        vp = self._state.viewport
        factor = math.pow(1.15, delta / 120.0)

        if vp.view_3d:
            vp.sphere_zoom = max(1.5, min(6.0, vp.sphere_zoom / factor))
        else:
            nx = event.position().x() / max(1.0, float(width))
            ny = 1.0 - (event.position().y() / max(1.0, float(height)))
            aspect = float(width) / max(1.0, float(height))
            cx = (nx - 0.5) * aspect / 0.88
            cy = (ny - 0.5) / 0.88
            old_zoom = vp.zoom
            new_zoom = max(0.15, min(16.0, old_zoom * factor))
            ratio = new_zoom / max(0.05, old_zoom)
            vp.pan_x = cx - (cx - vp.pan_x) * ratio
            vp.pan_y = cy - (cy - vp.pan_y) * ratio
            vp.zoom = new_zoom

        widget.update()
        notify_fn()


class GPUViewportWidget(QOpenGLWidget, _InteractiveCanvasMixin):
    """OpenGL 3.3+ ModernGL QOpenGLWidget rendering 2D maps and 3D PBR Sphere."""

    gpuReady = Signal(object)
    gpuFailed = Signal(str)
    frameRendered = Signal(object)
    imageDropped = Signal(str)
    viewChanged = Signal()

    def __init__(
        self, state: ForgeState, force_cpu: bool = False, parent: Optional[QWidget] = None
    ) -> None:
        super().__init__(parent)
        self._init_interaction(state)
        self._force_cpu = force_cpu
        self._gpu: Optional[GPUBackend] = None
        self._failed = False
        self.setAcceptDrops(True)
        self.setMouseTracking(True)

    @property
    def backend(self) -> Optional[GPUBackend]:
        return self._gpu

    def initializeGL(self) -> None:
        if self._failed:
            return
        if self._force_cpu:
            self._failed = True
            self.gpuFailed.emit("CPU fallback forced via CLI")
            return
        try:
            ctx = moderngl.create_context()
            if ctx.version_code < 330:
                raise RuntimeError(f"OpenGL {ctx.version_code} < 330")
            self._gpu = GPUBackend(ctx=ctx)
            self.gpuReady.emit(self._gpu)
        except Exception as exc:
            self._failed = True
            self._gpu = None
            self.gpuFailed.emit(str(exc))

    def paintGL(self) -> None:
        if self._gpu is None or self._failed:
            return
        qt_fbo = self._gpu.ctx.detect_framebuffer()
        fb_w, fb_h = qt_fbo.size
        timings = self._gpu.draw_viewport(qt_fbo, fb_w, fb_h, self._state)
        self.frameRendered.emit(timings)

    def cleanup(self) -> None:
        if self._gpu is not None:
            try:
                self.makeCurrent()
                self._gpu.release()
            except Exception:
                pass
            finally:
                self._gpu = None
                try:
                    self.doneCurrent()
                except Exception:
                    pass

    def dragEnterEvent(self, event: QDragEnterEvent) -> None:
        self._handle_drag_enter(event)

    def dropEvent(self, event: QDropEvent) -> None:
        self._handle_drop(event, self.imageDropped.emit)

    def mousePressEvent(self, event) -> None:
        self._handle_mouse_press(event, self.width(), self.height())

    def mouseMoveEvent(self, event) -> None:
        self._handle_mouse_move(
            event, self.width(), self.height(), self, self.viewChanged.emit
        )

    def mouseReleaseEvent(self, _event) -> None:
        self._handle_mouse_release(self)

    def wheelEvent(self, event) -> None:
        self._handle_wheel(event, self.width(), self.height(), self, self.viewChanged.emit)


class SoftwareViewportWidget(QWidget, _InteractiveCanvasMixin):
    """NumPy/OpenCV QPainter fallback viewport when OpenGL 3.3+ is unavailable."""

    frameRendered = Signal(object)
    imageDropped = Signal(str)
    viewChanged = Signal()

    def __init__(self, state: ForgeState, cpu: CPUBackend, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._init_interaction(state)
        self._cpu = cpu
        self.setAcceptDrops(True)
        self.setMouseTracking(True)

    def paintEvent(self, _event) -> None:
        painter = QPainter(self)
        painter.fillRect(self.rect(), Qt.GlobalColor.black)
        w, h = max(64, self.width()), max(64, self.height())

        import time
        t0 = time.perf_counter()
        rgb = self._cpu.render_software_preview(w, h, self._state)
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        ih, iw = rgb.shape[:2]
        rgb_c = np.ascontiguousarray(rgb)
        qimg = QImage(rgb_c.data, iw, ih, iw * 3, QImage.Format.Format_RGB888)
        pix = QPixmap.fromImage(qimg)

        if self._state.viewport.view_3d:
            painter.drawPixmap(0, 0, pix)
        else:
            side = int(min(w, h) * 0.88 * self._state.viewport.zoom)
            cx = int(w * 0.5 + self._state.viewport.pan_x * h * 0.88)
            cy = int(h * 0.5 - self._state.viewport.pan_y * h * 0.88)
            scaled = pix.scaled(
                max(16, side),
                max(16, side),
                Qt.AspectRatioMode.KeepAspectRatio,
                Qt.TransformationMode.SmoothTransformation,
            )
            painter.drawPixmap(cx - scaled.width() // 2, cy - scaled.height() // 2, scaled)

        painter.end()
        self.frameRendered.emit(
            RenderTimings(pipeline_ms=elapsed_ms, resolution=self._state.preview_resolution)
        )

    def dragEnterEvent(self, event: QDragEnterEvent) -> None:
        self._handle_drag_enter(event)

    def dropEvent(self, event: QDropEvent) -> None:
        self._handle_drop(event, self.imageDropped.emit)

    def mousePressEvent(self, event) -> None:
        self._handle_mouse_press(event, self.width(), self.height())

    def mouseMoveEvent(self, event) -> None:
        self._handle_mouse_move(
            event, self.width(), self.height(), self, self.viewChanged.emit
        )

    def mouseReleaseEvent(self, _event) -> None:
        self._handle_mouse_release(self)

    def wheelEvent(self, event) -> None:
        self._handle_wheel(event, self.width(), self.height(), self, self.viewChanged.emit)


class ViewportHost(QWidget):
    """Complete center viewport panel with map bar, GL/CPU canvas, and contextual HUD."""

    backendReady = Signal(object)
    imageDropped = Signal(str)
    mapSelected = Signal(object)

    def __init__(
        self, state: ForgeState, force_cpu: bool = False, parent: Optional[QWidget] = None
    ) -> None:
        super().__init__(parent)
        self._state = state
        self._backend: Optional[TextureBackend] = None
        self._cpu_widget: Optional[SoftwareViewportWidget] = None
        self._last_ms = 0.0

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Top Map & Viewport Controls Bar
        top_bar = QFrame()
        top_bar.setObjectName("TopBar")
        top_layout = QHBoxLayout(top_bar)
        top_layout.setContentsMargins(10, 6, 10, 6)
        top_layout.setSpacing(6)

        self._map_group = QButtonGroup(self)
        self._map_group.setExclusive(True)
        self._map_buttons = {}
        for mt in MapType:
            btn = QPushButton(mt.value)
            btn.setObjectName("MapPill")
            btn.setCheckable(True)
            btn.setChecked(mt == state.viewport.active_map)
            btn.clicked.connect(lambda _chk, m=mt: self.set_active_map(m))
            self._map_group.addButton(btn)
            self._map_buttons[mt] = btn
            top_layout.addWidget(btn)

        top_layout.addStretch(1)

        self._btn_tile = QPushButton("Tile: 1×1")
        self._btn_tile.setToolTip("Cycle seamless tiling check (1×1, 2×2, 3×3)")
        self._btn_tile.clicked.connect(self._cycle_tile)
        top_layout.addWidget(self._btn_tile)

        self._btn_split = QPushButton("Split Compare")
        self._btn_split.setCheckable(True)
        self._btn_split.setToolTip("Toggle draggable Before / After comparison slider")
        self._btn_split.toggled.connect(self._on_split_toggled)
        top_layout.addWidget(self._btn_split)

        self._btn_3d = QPushButton("3D Sphere")
        self._btn_3d.setCheckable(True)
        self._btn_3d.setToolTip("Toggle interactive 3D PBR Sphere lighting preview")
        self._btn_3d.toggled.connect(self._on_3d_toggled)
        top_layout.addWidget(self._btn_3d)

        self._btn_reset = QPushButton("Reset View")
        self._btn_reset.clicked.connect(self.reset_view)
        top_layout.addWidget(self._btn_reset)

        root.addWidget(top_bar)

        # Stacked Canvas (GPU OpenGL 3.3+ or CPU Software fallback)
        self._stack = QStackedWidget()
        self._gpu_widget = GPUViewportWidget(state, force_cpu=force_cpu)
        self._gpu_widget.gpuReady.connect(self._on_gpu_ready)
        self._gpu_widget.gpuFailed.connect(self._on_gpu_failed)
        self._gpu_widget.frameRendered.connect(self._on_frame_rendered)
        self._gpu_widget.imageDropped.connect(self.imageDropped.emit)
        self._gpu_widget.viewChanged.connect(self._update_hud_labels)
        self._stack.addWidget(self._gpu_widget)

        # Split-screen labels floating cleanly over the canvas when split compare is active
        self._split_before_lbl = QLabel("BEFORE", self._stack)
        self._split_before_lbl.setObjectName("SplitBadge")
        self._split_before_lbl.setAttribute(Qt.WidgetAttribute.WA_TransparentForMouseEvents)
        self._split_before_lbl.setVisible(False)
        self._split_after_lbl = QLabel("AFTER", self._stack)
        self._split_after_lbl.setObjectName("SplitBadge")
        self._split_after_lbl.setAttribute(Qt.WidgetAttribute.WA_TransparentForMouseEvents)
        self._split_after_lbl.setVisible(False)

        root.addWidget(self._stack, 1)

        # Bottom Contextual HUD Bar
        hud = QFrame()
        hud.setObjectName("ExportBar")
        hud_layout = QHBoxLayout(hud)
        hud_layout.setContentsMargins(10, 5, 10, 5)
        hud_layout.setSpacing(10)

        self._hint_lbl = QLabel("Drag: Pan • Wheel: Zoom • Drop image anywhere to load")
        self._hint_lbl.setObjectName("MutedLabel")
        hud_layout.addWidget(self._hint_lbl)

        # Channel Isolate pills (shown when viewing Packed map in 2D)
        self._iso_container = QWidget()
        iso_layout = QHBoxLayout(self._iso_container)
        iso_layout.setContentsMargins(0, 0, 0, 0)
        iso_layout.setSpacing(4)
        iso_lbl = QLabel("Channel:")
        iso_lbl.setObjectName("MutedLabel")
        iso_layout.addWidget(iso_lbl)
        self._iso_group = QButtonGroup(self)
        self._iso_group.setExclusive(True)
        for label, code in (("RGBA", -1), ("R", 0), ("G", 1), ("B", 2), ("A", 3)):
            b = QPushButton(label)
            b.setObjectName("MapPill")
            b.setCheckable(True)
            b.setChecked(code == -1)
            b.clicked.connect(lambda _chk, c=code: self._set_isolate_channel(c))
            self._iso_group.addButton(b)
            iso_layout.addWidget(b)
        self._iso_container.setVisible(False)
        hud_layout.addWidget(self._iso_container)

        # 3D PBR controls (shown when 3D Sphere active)
        self._pbr3d_container = QWidget()
        pbr_layout = QHBoxLayout(self._pbr3d_container)
        pbr_layout.setContentsMargins(0, 0, 0, 0)
        pbr_layout.setSpacing(8)

        pbr_layout.addWidget(QLabel("Disp"))
        self._disp_slider = QSlider(Qt.Orientation.Horizontal)
        self._disp_slider.setRange(0, 200)
        self._disp_slider.setValue(int(state.viewport.disp_strength * 1000))
        self._disp_slider.setFixedWidth(85)
        self._disp_slider.valueChanged.connect(self._on_disp_changed)
        pbr_layout.addWidget(self._disp_slider)

        pbr_layout.addWidget(QLabel("Metallic"))
        self._metal_slider = QSlider(Qt.Orientation.Horizontal)
        self._metal_slider.setRange(0, 100)
        self._metal_slider.setValue(int(state.viewport.metallic * 100))
        self._metal_slider.setFixedWidth(85)
        self._metal_slider.valueChanged.connect(self._on_metal_changed)
        pbr_layout.addWidget(self._metal_slider)

        self._chk_spin = QCheckBox("Auto-Spin")
        self._chk_spin.toggled.connect(self._on_spin_toggled)
        pbr_layout.addWidget(self._chk_spin)

        self._pbr3d_container.setVisible(False)
        hud_layout.addWidget(self._pbr3d_container)

        hud_layout.addStretch(1)
        self._zoom_lbl = QLabel("100%")
        self._zoom_lbl.setObjectName("NumericReadout")
        hud_layout.addWidget(self._zoom_lbl)

        self._perf_lbl = QLabel("Ready")
        self._perf_lbl.setObjectName("NumericReadout")
        hud_layout.addWidget(self._perf_lbl)

        root.addWidget(hud)

        self._spin_timer = QTimer(self)
        self._spin_timer.setInterval(16)  # ~60 FPS
        self._spin_timer.timeout.connect(self._on_spin_tick)

    @property
    def backend(self) -> Optional[TextureBackend]:
        return self._backend

    @contextmanager
    def backend_context(self) -> Iterator[None]:
        """Ensure QOpenGLWidget context is current during GPU uploads/exports."""
        if isinstance(self._backend, GPUBackend):
            self._gpu_widget.makeCurrent()
            try:
                yield
            finally:
                self._gpu_widget.doneCurrent()
        else:
            yield

    def _on_gpu_ready(self, gpu: GPUBackend) -> None:
        self._backend = gpu
        self.backendReady.emit(gpu)

    def _on_gpu_failed(self, reason: str) -> None:
        cpu = CPUBackend(reason=reason)
        self._backend = cpu
        self._cpu_widget = SoftwareViewportWidget(self._state, cpu)
        self._cpu_widget.frameRendered.connect(self._on_frame_rendered)
        self._cpu_widget.imageDropped.connect(self.imageDropped.emit)
        self._cpu_widget.viewChanged.connect(self._update_hud_labels)
        self._stack.addWidget(self._cpu_widget)
        self._stack.setCurrentWidget(self._cpu_widget)
        self.backendReady.emit(cpu)

    def request_render(self) -> None:
        if isinstance(self._backend, GPUBackend):
            self._backend.mark_dirty()
            self._gpu_widget.update()
        elif self._cpu_widget is not None:
            self._cpu_widget.update()

    def request_repaint(self) -> None:
        if isinstance(self._backend, GPUBackend):
            self._gpu_widget.update()
        elif self._cpu_widget is not None:
            self._cpu_widget.update()

    def set_active_map(self, map_type: MapType) -> None:
        self._state.viewport.active_map = map_type
        btn = self._map_buttons.get(map_type)
        if btn is not None and not btn.isChecked():
            btn.setChecked(True)
        self._update_hud_labels()
        self.request_repaint()
        self.mapSelected.emit(map_type)

    def _cycle_tile(self) -> None:
        nxt = {1: 2, 2: 3, 3: 1}.get(self._state.viewport.tile_repeat, 1)
        self._state.viewport.tile_repeat = nxt
        self._btn_tile.setText(f"Tile: {nxt}×{nxt}")
        self.request_repaint()

    def _on_split_toggled(self, checked: bool) -> None:
        self._state.viewport.split_enabled = checked
        if checked and self._state.viewport.view_3d:
            self._btn_3d.setChecked(False)
        self._update_hud_labels()
        self.request_repaint()

    def _on_3d_toggled(self, checked: bool) -> None:
        self._state.viewport.view_3d = checked
        if checked and self._state.viewport.split_enabled:
            self._btn_split.setChecked(False)
        self._update_hud_labels()
        self.request_repaint()

    def _set_isolate_channel(self, code: int) -> None:
        self._state.viewport.isolate_channel = code
        self.request_repaint()

    def _on_disp_changed(self, v: int) -> None:
        self._state.viewport.disp_strength = v / 1000.0
        self.request_repaint()

    def _on_metal_changed(self, v: int) -> None:
        self._state.viewport.metallic = v / 100.0
        self.request_repaint()

    def _on_spin_toggled(self, checked: bool) -> None:
        self._state.viewport.auto_rotate = checked
        if checked:
            self._spin_timer.start()
        else:
            self._spin_timer.stop()

    def _on_spin_tick(self) -> None:
        if self._state.viewport.view_3d:
            self._state.viewport.sphere_yaw += 0.012
            self.request_repaint()

    def reset_view(self) -> None:
        vp = self._state.viewport
        if vp.view_3d:
            vp.sphere_yaw = 0.35
            vp.sphere_pitch = 0.25
            vp.sphere_zoom = 3.3
            vp.light_azimuth = 0.7
            vp.light_elevation = 0.65
        else:
            vp.zoom = 1.0
            vp.pan_x = 0.0
            vp.pan_y = 0.0
            vp.split_pos = 0.5
        self._update_hud_labels()
        self.request_repaint()

    def _update_hud_labels(self) -> None:
        vp = self._state.viewport
        self._pbr3d_container.setVisible(vp.view_3d)
        self._iso_container.setVisible(not vp.view_3d and vp.active_map == MapType.PACKED)
        self._btn_tile.setEnabled(not vp.view_3d)
        self._btn_split.setEnabled(not vp.view_3d)

        if vp.view_3d:
            self._hint_lbl.setText("Drag: Orbit • Shift/Right Drag: Light • Wheel: Zoom")
            self._zoom_lbl.setText(f"Dist {vp.sphere_zoom:.1f}")
        elif vp.split_enabled:
            self._hint_lbl.setText(
                f"Split: Before (Left) vs {vp.active_map.value} (Right) • Drag cyan divider"
            )
            self._zoom_lbl.setText(f"{int(round(vp.zoom * 100))}%")
        else:
            self._hint_lbl.setText("Drag: Pan • Wheel: Zoom • Drop PNG/JPG/WEBP onto canvas")
            self._zoom_lbl.setText(f"{int(round(vp.zoom * 100))}%")

        show_split = (not vp.view_3d) and vp.split_enabled
        self._split_before_lbl.setVisible(show_split)
        self._split_after_lbl.setVisible(show_split)
        if show_split:
            self._split_after_lbl.setText(f"AFTER · {vp.active_map.value.upper()}")
            self._split_before_lbl.adjustSize()
            self._split_after_lbl.adjustSize()
            self._position_split_badges()

    def _position_split_badges(self) -> None:
        self._split_before_lbl.move(12, 12)
        x_right = max(12, self._stack.width() - self._split_after_lbl.width() - 12)
        self._split_after_lbl.move(x_right, 12)
        self._split_before_lbl.raise_()
        self._split_after_lbl.raise_()

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        if self._split_before_lbl.isVisible():
            self._position_split_badges()

    def _on_frame_rendered(self, timings: RenderTimings) -> None:
        self._last_ms = timings.pipeline_ms
        self._perf_lbl.setText(f"Preview {timings.resolution}px • {timings.pipeline_ms:.1f} ms")

    def cleanup(self) -> None:
        self._spin_timer.stop()
        self._gpu_widget.cleanup()
        if self._backend is not None and not isinstance(self._backend, GPUBackend):
            self._backend.release()
