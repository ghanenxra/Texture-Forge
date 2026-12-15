"""Modern dark workstation QSS theme for TextureForge."""

DARK_STYLESHEET = """
QMainWindow, QWidget {
    background-color: #111419;
    color: #e6edf3;
    font-family: "Segoe UI", "Inter", sans-serif;
    font-size: 12px;
}

QFrame#TopBar, QFrame#ExportBar {
    background-color: #161a21;
    border-bottom: 1px solid #252b36;
}

QFrame#ExportBar {
    border-top: 1px solid #252b36;
    border-bottom: none;
}

QFrame#SidebarPanel {
    background-color: #151920;
    border-right: 1px solid #252b36;
}

QFrame#FloatingHud {
    background-color: rgba(18, 22, 29, 218);
    border: 1px solid #2d3545;
    border-radius: 8px;
}

QLabel#AppTitle {
    font-size: 15px;
    font-weight: 700;
    color: #f0f6fc;
    letter-spacing: 0.4px;
}

QLabel#BadgeGPU {
    background-color: rgba(16, 185, 129, 34);
    color: #34d399;
    border: 1px solid rgba(16, 185, 129, 95);
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 11px;
    font-weight: 600;
}

QLabel#BadgeCPU {
    background-color: rgba(245, 158, 11, 34);
    color: #fbbf24;
    border: 1px solid rgba(245, 158, 11, 95);
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 11px;
    font-weight: 600;
}

QLabel#MutedLabel {
    color: #8b95a7;
    font-size: 11px;
}

QLabel#NumericReadout {
    font-family: "Consolas", "Cascadia Mono", monospace;
    color: #9aa5b5;
    font-size: 11px;
}

QLabel#StatusSuccess {
    color: #34d399;
    font-size: 11px;
    font-weight: 500;
}

QLabel#SplitBadge {
    background-color: rgba(17, 20, 25, 215);
    color: #e6edf3;
    border: 1px solid #2d3748;
    border-radius: 4px;
    padding: 3px 8px;
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 0.5px;
}

QTabWidget::pane {
    border: none;
    background-color: #151920;
}

QTabBar::tab {
    background-color: #1a1f28;
    color: #9aa5b5;
    border: 1px solid #252b36;
    padding: 7px 12px;
    margin-right: 4px;
    border-radius: 6px;
    font-weight: 600;
}

QTabBar::tab:hover {
    background-color: #212733;
    color: #e6edf3;
    border-color: #364152;
}

QTabBar::tab:selected {
    background-color: #1f2937;
    color: #7dd3fc;
    border: 1px solid #38bdf8;
}

QScrollArea {
    border: none;
    background-color: transparent;
}

QScrollBar:vertical {
    background: #13171d;
    width: 8px;
    margin: 0px;
}

QScrollBar::handle:vertical {
    background: #2c3442;
    min-height: 24px;
    border-radius: 4px;
}

QScrollBar::handle:vertical:hover {
    background: #3b4659;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}

QFrame#SectionCard {
    background-color: #1a1f27;
    border: 1px solid #262d39;
    border-radius: 7px;
}

QPushButton#SectionHeader {
    background-color: #1e242e;
    color: #dce4ee;
    border: none;
    border-radius: 6px;
    padding: 7px 10px;
    text-align: left;
    font-weight: 600;
    font-size: 12px;
}

QPushButton#SectionHeader:hover {
    background-color: #252c38;
    color: #ffffff;
}

QFrame#DropZone {
    background-color: #171c24;
    border: 1.5px dashed #334155;
    border-radius: 8px;
}

QFrame#DropZone[dragActive="true"] {
    background-color: rgba(56, 189, 248, 22);
    border: 1.5px dashed #38bdf8;
}

QPushButton {
    background-color: #222834;
    color: #dce4ee;
    border: 1px solid #313949;
    border-radius: 5px;
    padding: 5px 11px;
    font-weight: 500;
}

QPushButton:hover {
    background-color: #2a3241;
    border-color: #414d63;
}

QPushButton:pressed {
    background-color: #1c212b;
}

QPushButton:checked {
    background-color: rgba(56, 189, 248, 42);
    color: #7dd3fc;
    border-color: #38bdf8;
}

QPushButton:focus {
    border-color: #38bdf8;
}

QPushButton:disabled {
    background-color: #161a21;
    color: #525d6d;
    border-color: #212732;
}

QPushButton#PrimaryButton {
    background-color: #0284c7;
    color: #ffffff;
    border: 1px solid #38bdf8;
    font-weight: 600;
    padding: 6px 14px;
}

QPushButton#PrimaryButton:hover {
    background-color: #0ea5e9;
}

QPushButton#PrimaryButton:pressed {
    background-color: #0369a1;
}

QPushButton#PrimaryButton:disabled {
    background-color: #193142;
    color: #64748b;
    border-color: #244054;
}

QPushButton#MapPill {
    background-color: #1b2029;
    color: #9aa5b5;
    border: 1px solid #28303e;
    border-radius: 5px;
    padding: 4px 11px;
    font-weight: 600;
    font-size: 11px;
}

QPushButton#MapPill:hover {
    color: #e6edf3;
    background-color: #232a36;
}

QPushButton#MapPill:focus {
    border-color: #38bdf8;
}

QPushButton#MapPill:checked {
    background-color: #0ea5e9;
    color: #ffffff;
    border-color: #38bdf8;
}

QComboBox, QLineEdit, QDoubleSpinBox, QSpinBox {
    background-color: #12161c;
    color: #e6edf3;
    border: 1px solid #2c3442;
    border-radius: 5px;
    padding: 4px 8px;
    min-height: 22px;
}

QComboBox:hover, QLineEdit:hover, QDoubleSpinBox:hover {
    border-color: #3f4b5e;
}

QComboBox:focus, QLineEdit:focus, QDoubleSpinBox:focus {
    border-color: #38bdf8;
}

QComboBox:disabled, QLineEdit:disabled, QDoubleSpinBox:disabled {
    background-color: #161a21;
    color: #525d6d;
    border-color: #212732;
}

QComboBox QAbstractItemView {
    background-color: #181c23;
    color: #e6edf3;
    border: 1px solid #323b4a;
    selection-background-color: #0284c7;
}

QCheckBox {
    spacing: 7px;
    color: #d5dde8;
}

QCheckBox::indicator {
    width: 15px;
    height: 15px;
    border-radius: 4px;
    border: 1px solid #3b4659;
    background-color: #12161c;
}

QCheckBox::indicator:checked {
    background-color: #0ea5e9;
    border-color: #38bdf8;
}

QCheckBox:focus {
    color: #7dd3fc;
}

QCheckBox:disabled {
    color: #525d6d;
}

QSlider::groove:horizontal {
    border: none;
    height: 4px;
    background: #272f3d;
    border-radius: 2px;
}

QSlider::sub-page:horizontal {
    background: #0ea5e9;
    border-radius: 2px;
}

QSlider::handle:horizontal {
    background: #e6edf3;
    border: 2px solid #38bdf8;
    width: 12px;
    height: 12px;
    margin: -5px 0;
    border-radius: 7px;
}

QSlider::handle:horizontal:hover {
    background: #ffffff;
    border-color: #7dd3fc;
}

QSlider::handle:horizontal:disabled {
    background: #3b4454;
    border-color: #4c5669;
}
"""
