"""Main application window for TextureForge."""

from __future__ import annotations

from pathlib import Path
from typing import Optional

from PySide6.QtCore import Qt
from PySide6.QtGui import QDragEnterEvent, QDropEvent, QKeyEvent
from PySide6.QtWidgets import (
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QMainWindow,
    QMessageBox,
    QSplitter,
    QTabWidget,
    QVBoxLayout,
    QWidget,
)

from textureforge import APP_NAME, APP_VERSION
from textureforge.engine.base import make_default_sample_image
from textureforge.engine.export import (
    FORMAT_EXTENSIONS,
    export_all_maps,
    export_single_map,
    load_image_rgba,
)
from textureforge.params import ExportFormat, ForgeState, InputMode, MapType
from textureforge.ui.panels import (
    AlphaPanel,
    ChannelPackerTab,
    ExportBar,
    ImageToPBRTab,
    ProceduralTab,
)
from textureforge.ui.viewport import ViewportHost
from textureforge.ui.widgets import is_supported_image_file


class MainWindow(QMainWindow):
    """Top-level TextureForge studio window."""

    def __init__(self, force_cpu: bool = False, parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self.setWindowTitle(f"{APP_NAME} {APP_VERSION}")
        self.resize(1440, 880)
        self.setMinimumSize(1080, 700)
        self.setAcceptDrops(True)

        self.state = ForgeState()
        self._last_export_dir = str(Path.cwd())

        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        # Header Bar
        header = QFrame()
        header.setObjectName("TopBar")
        h_layout = QHBoxLayout(header)
        h_layout.setContentsMargins(14, 7, 14, 7)
        h_layout.setSpacing(10)

        title_lbl = QLabel("TEXTUREFORGE")
        title_lbl.setObjectName("AppTitle")
        h_layout.addWidget(title_lbl)

        sub_lbl = QLabel("GPU-Accelerated PBR & Seamless Procedural Studio")
        sub_lbl.setObjectName("MutedLabel")
        h_layout.addWidget(sub_lbl)

        h_layout.addStretch(1)

        self.backend_badge = QLabel("Initializing OpenGL 3.3+...")
        self.backend_badge.setObjectName("BadgeGPU")
        h_layout.addWidget(self.backend_badge)
        root.addWidget(header)

        # Workspace Splitter (Left Controls | Center Viewport)
        splitter = QSplitter(Qt.Orientation.Horizontal)
        splitter.setHandleWidth(2)

        sidebar = QFrame()
        sidebar.setObjectName("SidebarPanel")
        sidebar.setMinimumWidth(340)
        sidebar.setMaximumWidth(450)
        sb_layout = QVBoxLayout(sidebar)
        sb_layout.setContentsMargins(8, 8, 8, 8)
        sb_layout.setSpacing(8)

        self.mode_tabs = QTabWidget()
        self.tab_image = ImageToPBRTab(self.state)
        self.tab_proc = ProceduralTab(self.state)
        self.tab_packer = ChannelPackerTab(self.state)

        self.mode_tabs.addTab(self.tab_image, "Image to PBR")
        self.mode_tabs.addTab(self.tab_proc, "Procedural")
        self.mode_tabs.addTab(self.tab_packer, "Channel Packer")
        self.mode_tabs.currentChanged.connect(self._on_mode_tab_changed)
        sb_layout.addWidget(self.mode_tabs, 1)

        self.alpha_panel = AlphaPanel(self.state)
        sb_layout.addWidget(self.alpha_panel)

        splitter.addWidget(sidebar)

        self.viewport = ViewportHost(self.state, force_cpu=force_cpu)
        splitter.addWidget(self.viewport)
        splitter.setStretchFactor(0, 0)
        splitter.setStretchFactor(1, 1)
        splitter.setSizes([380, 1060])
        root.addWidget(splitter, 1)

        # Bottom Export Bar
        self.export_bar = ExportBar(self.state)
        root.addWidget(self.export_bar)

        # Populate starter sample preview thumbnail
        self.tab_image.drop_zone.set_preview("Built-in Sample Pattern", make_default_sample_image(128))

        # Wire Signals
        self.viewport.backendReady.connect(self._on_backend_ready)
        self.viewport.imageDropped.connect(self._load_source_image)
        self.tab_image.imageDropped.connect(self._load_source_image)
        self.tab_image.stateChanged.connect(self._on_state_changed)
        self.tab_proc.stateChanged.connect(self._on_state_changed)
        self.tab_packer.stateChanged.connect(self._on_state_changed)
        self.tab_packer.customFileSelected.connect(self._load_packer_custom_image)

        self.alpha_panel.stateChanged.connect(self._on_state_changed)
        self.alpha_panel.maskDropped.connect(self._load_mask_image)
        self.alpha_panel.maskCleared.connect(self._clear_mask_image)

        self.export_bar.previewResolutionChanged.connect(self._on_preview_res_changed)
        self.export_bar.exportSingleRequested.connect(self._export_single)
        self.export_bar.exportAllRequested.connect(self._export_all)

    def keyPressEvent(self, event: QKeyEvent) -> None:
        key = event.key()
        map_keys = {
            Qt.Key.Key_1: MapType.ALBEDO,
            Qt.Key.Key_2: MapType.NORMAL,
            Qt.Key.Key_3: MapType.ROUGHNESS,
            Qt.Key.Key_4: MapType.HEIGHT,
            Qt.Key.Key_5: MapType.AO,
            Qt.Key.Key_6: MapType.ALPHA,
            Qt.Key.Key_7: MapType.PACKED,
        }
        if key in map_keys:
            self.viewport.set_active_map(map_keys[key])
            return
        if key == Qt.Key.Key_R:
            self.viewport.reset_view()
            return
        if key == Qt.Key.Key_V:
            self.viewport._btn_3d.toggle()
            return
        super().keyPressEvent(event)

    def _on_backend_ready(self, backend) -> None:
        info = backend.info
        self.backend_badge.setText(info.label)
        self.backend_badge.setObjectName("BadgeGPU" if info.is_gpu else "BadgeCPU")
        self.backend_badge.style().unpolish(self.backend_badge)
        self.backend_badge.style().polish(self.backend_badge)
        self.viewport.request_render()

    def _on_mode_tab_changed(self, index: int) -> None:
        if index == 0:
            self.state.input_mode = InputMode.IMAGE_TO_PBR
            self.tab_image.pbr_controls.sync_from_state()
            if self.state.viewport.active_map == MapType.PACKED:
                self.viewport.set_active_map(MapType.ALBEDO)
        elif index == 1:
            self.state.input_mode = InputMode.PROCEDURAL
            self.tab_proc.pbr_controls.sync_from_state()
            if self.state.viewport.active_map == MapType.PACKED:
                self.viewport.set_active_map(MapType.HEIGHT)
        else:
            self.state.input_mode = InputMode.CHANNEL_PACKER
            self.viewport.set_active_map(MapType.PACKED)
        self.viewport.request_render()

    def _on_state_changed(self) -> None:
        self.viewport.request_render()

    def _on_preview_res_changed(self, res: int) -> None:
        self.state.preview_resolution = res
        self.viewport.request_render()

    def _load_source_image(self, path: str) -> None:
        try:
            rgba = load_image_rgba(path)
        except Exception as exc:
            QMessageBox.warning(self, "Image Load Error", f"Could not open image:\n{exc}")
            return

        if self.viewport.backend is not None:
            with self.viewport.backend_context():
                self.viewport.backend.set_source_image(rgba)
        p = Path(path)
        self.tab_image.drop_zone.set_preview(p.name, rgba)
        self.export_bar.set_prefix(p.stem)
        self.mode_tabs.setCurrentIndex(0)
        self.viewport.request_render()
        self.export_bar.set_status(f"Loaded {p.name} ({rgba.shape[1]}×{rgba.shape[0]})")

    def _load_mask_image(self, path: str) -> None:
        try:
            rgba = load_image_rgba(path)
        except Exception as exc:
            QMessageBox.warning(self, "Mask Load Error", f"Could not open mask image:\n{exc}")
            return

        if self.viewport.backend is not None:
            with self.viewport.backend_context():
                self.viewport.backend.set_mask_image(rgba)
        self.alpha_panel.mask_drop.set_preview(Path(path).name, rgba)
        self.viewport.request_render()

    def _clear_mask_image(self) -> None:
        if self.viewport.backend is not None:
            with self.viewport.backend_context():
                self.viewport.backend.set_mask_image(None)
        self.viewport.request_render()

    def _load_packer_custom_image(self, slot_key: str, path: str) -> None:
        try:
            rgba = load_image_rgba(path)
        except Exception as exc:
            QMessageBox.warning(self, "Channel Image Error", f"Could not open image:\n{exc}")
            return
        if self.viewport.backend is not None:
            with self.viewport.backend_context():
                self.viewport.backend.set_packer_custom_image(slot_key, rgba)
        self.viewport.request_render()

    def _export_single(self, resolution: int, fmt: ExportFormat, prefix: str) -> None:
        backend = self.viewport.backend
        if backend is None:
            return
        active = self.state.viewport.active_map
        ext = FORMAT_EXTENSIONS[fmt]
        default_name = str(Path(self._last_export_dir) / f"{prefix}_{active.value}{ext}")
        path, _ = QFileDialog.getSaveFileName(
            self,
            f"Export {active.value} Map",
            default_name,
            f"{fmt.value} (*{ext})",
        )
        if not path:
            return
        self._last_export_dir = str(Path(path).parent)
        try:
            with self.viewport.backend_context():
                report = export_single_map(backend, self.state, active, path, resolution, fmt)
            self.export_bar.set_status(
                f"Exported {Path(path).name} ({resolution}px) — GPU {report.render_ms:.0f}ms, total {report.total_ms:.0f}ms"
            )
        except Exception as exc:
            QMessageBox.critical(self, "Export Error", f"Failed to export map:\n{exc}")

    def _export_all(self, resolution: int, fmt: ExportFormat, prefix: str) -> None:
        backend = self.viewport.backend
        if backend is None:
            return
        folder = QFileDialog.getExistingDirectory(
            self, "Select Output Folder for PBR Map Batch", self._last_export_dir
        )
        if not folder:
            return
        self._last_export_dir = folder
        try:
            with self.viewport.backend_context():
                report = export_all_maps(backend, self.state, folder, prefix, resolution, fmt)
            self.export_bar.set_status(
                f"Exported 5 maps ({resolution}px {fmt.value}) — Render {report.render_ms:.0f}ms, total {report.total_ms:.0f}ms"
            )
        except Exception as exc:
            QMessageBox.critical(self, "Batch Export Error", f"Failed to export maps:\n{exc}")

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
                self._load_source_image(url.toLocalFile())
                event.acceptProposedAction()
                return
        event.ignore()

    def closeEvent(self, event) -> None:
        self.viewport.cleanup()
        super().closeEvent(event)
