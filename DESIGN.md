# Design System — TextureForge

## Surface Mode
**Operate** (Professional desktop creative workstation). Clarity, scanability, restrained visual hierarchy, familiar dark tool affordances, and responsive 60 FPS canvas feedback lead. Chrome recedes so the texture canvas and 3D PBR sphere lead.

## Color Tokens

| Token | Hex | Role |
| :--- | :--- | :--- |
| `bg.canvas` | `#111419` | Root window and 2D/3D viewport background |
| `bg.chrome` | `#161a21` | Top bar, map selector bar, bottom export bar |
| `bg.sidebar` | `#151920` | Left control dock |
| `bg.card` | `#1a1f27` | Collapsible parameter sections & channel slot cards |
| `bg.input` | `#12161c` | ComboBoxes, line edits, thumbnails |
| `border.subtle` | `#252b36` | Pane dividers and quiet separators |
| `border.card` | `#2c3442` | Interactive control borders |
| `accent.primary` | `#0ea5e9` | Active map pill, primary CTA (`Export All Maps`), slider fill |
| `accent.focus` | `#38bdf8` | Keyboard focus rings, active tab highlight, split divider |
| `text.primary` | `#e6edf3` | Primary labels and headings (contrast >= 12:1 on canvas) |
| `text.secondary` | `#9aa5b5` | Numeric readouts and hints (contrast >= 6:1 on chrome) |
| `semantic.gpu` | `#34d399` | GPU Active status badge & export completion confirmation |
| `semantic.cpu` | `#fbbf24` | CPU Fallback status badge |

## Typography
- **UI Sans**: `"Segoe UI", "Inter", sans-serif` at `12px` base (`15px` bold header wordmark, `11px` compact HUD/pills).
- **Measurements & Data**: `"Consolas", "Cascadia Mono", monospace` (`#NumericReadout`) strictly for slider readouts, pixel dimensions, zoom percentages, and millisecond timings so numbers stay tabular during 60 FPS scrubbing.

## Component & State Contract
Every interactive widget implements explicit styling across:
1. **Default** — Crisp `1px` border (`#2c3442`), dark neutral surface.
2. **Hover** — Elevated border (`#414d63`) and subtle surface lift (`#2a3241`).
3. **Focus** — Distinct `#38bdf8` focus border for keyboard accessibility.
4. **Checked / Active** — `#0ea5e9` / translucent cyan tint with `#7dd3fc` or `#ffffff` high-contrast text.
5. **Disabled** — Muted `#171b22` fill and `#556070` text (never ambiguously clickable).

## Layout & Craft Rules
- Fixed horizontal split: `340–450px` scrollable left parameter sidebar + flexible center GPU viewport + `1`-row bottom export bar.
- Equal padding and optical alignment across top bar, sidebar cards, and export dock; zero single-side accent stripes or nested decorative cards.
