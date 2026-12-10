# ultrawide-ambientlight

A lightweight Windows utility that renders real-time ambient lighting effects in the black bar areas (pillarbox or letterbox) of games and video content.

By illuminating otherwise static black bars with dynamic colors from your content, it enhances immersion and helps reduce the risk of uneven display wear or burn-in on OLED monitors.

Supports borderless fullscreen games and non-DRM fullscreen videos in media players or browsers, in both **SDR** and **HDR**.

### Common Scenarios
- 16:9 games or videos on a 21:9 ultrawide display
- 21:9 content on a 32:9 super-ultrawide display
- 21:9 ultrawide movies on a standard 16:9 display
- 4:3 retro games on widescreen or ultrawide displays

---

## Features

- **Three Ambient Lighting Effects**:
  - **Blur**: Classic downsampled Gaussian blur with optional mirroring, stretch, and zoom.
  - **Reflective Surface**: Crisp mirror reflection near the content border that progressively transitions into frosted-glass diffusion toward the outer bezel.
  - **Virtual Ambilight LED**: Multi-zone virtual LED glow around the screen edges with multi-tap border color averaging.
- **Automatic Black-Bar Detection**: Automatically detects pillarbox and letterbox regions with smooth transitions and hysteresis to prevent flicker.
- **HDR & High-Precision Pipeline**: Native HDR support and 16-bit floating-point temporal color smoothing to eliminate banding during slow transitions.
- **Output Dithering**: Optional triangular-PDF Interleaved Gradient Noise (IGN) dithering pass to remove subtle dark-gradient banding.
- **Overlay-Friendly Vignette & Light Peek**: Keep HUD elements, FPS counters, or subtitles inside black bars visible.
- **Multi-Display & System Tray**: Pick which monitor to target and keep the app quietly running in the background.

---

## Usage

1. Launch `ambientlight.exe` (no installation required).
2. Choose **Auto Detect** (recommended) or select a manual resolution/aspect ratio preset.
3. Start your game in **borderless fullscreen**, or play video content in fullscreen in a media player or browser.
4. Press **Esc** or click the **system tray icon** to show or hide the configuration window at any time.
5. Leave the program running in the background when using Auto Detect mode.

### Optional Install (UI Access Overlay)

`ambientlight.exe` works out of the box without setup. However, some video players or always-on-top windows block standard overlays.

To work around this, you can optionally run `setup.bat` (requires Administrator privileges), which installs the `uiAccess="true"` build (`ambientlight_a.exe`):
- Generates and trusts a local self-signed certificate (`CN=ambientlightDev`) and signs `ambientlight_a.exe`.
- Installs `ambientlight_a.exe` and `config.ini` to `Program Files\ultrawide-ambientlight`.
- Creates an **AmbientLight** shortcut in the Start Menu.

To uninstall later, run `sign_and_install.ps1 -Uninstall` from an elevated PowerShell prompt to remove the installed directory and local certificate.

---

## Screenshots

![screenshot](images/screen1.png)
![screenshot](images/screen2.png)
![screenshot](images/screen3.png)
![screenshot](images/screen4.png)

---

## Configuration

All settings can be adjusted live in the UI and are automatically saved to `config.ini`.

### Game / Content Resolution
- **Display**: Choose the target monitor (shown on multi-monitor setups).
- **HDR Support**: Process and present ambient effects in HDR format when available.
- **Auto Detect**: Automatically detects active content boundaries and black bars.
  - **Light Peek**: Preserves bright highlights (such as small UI elements or subtitles) inside detected black-bar regions.
  - **Detection Brightness / Detection Ratio**: Thresholds controlling how dark and how much of a region must be black to be classified as a black bar.
  - **Detection Interval**: How frequently (in ms) black-bar detection runs.
  - **Symmetric**: Forces detected black bars on opposite sides to match the smaller side.
  - **Reserved Area**: Excludes a centered region (specified in pixels or aspect ratio, e.g. `16, 9`) from black-bar detection.
  - **Inner Detection / Scale to fit screen** *(experimental)*: Detects nested black bars and optionally scales the inner video region to fill the screen (intended for video playback only).
  - *Additional `config.ini` tuning*: `AutoDetectionJitterTolerance` and `AutoDetectionConfirmCount` control hysteresis when black-bar dimensions change.
- **Manual Mode** *(when Auto Detect is off)*: Select a preset (`FHD`, `QHD`, `WFHD`, `WQHD`, `16:9`, `21:9`, `4:3`, `Custom`) or enter a custom resolution/aspect ratio directly.

### Effects
- **Effect**: Choose between **Blur**, **Reflective Surface**, and **Virtual Ambilight LED**:
  - **Blur**: Configure **Passes**, **Samples**, **Downsampling Levels**, **Zoom**, **Stretch**, and **Mirrored**.
  - **Reflective Surface**: Configure **Clear Reflection Zone**, **Diffusion Strength**, **Diffusion Falloff**, and **Stretch**.
  - **Virtual Ambilight LED**: Configure **LED Zones**, **Cone Spread**, **Distance Falloff**, **Saturation**, and **Sample Depth**.
- **Vignette**: Enable/disable and tune **Intensity**, **Radius**, and **Smoothness** to darken or keep corners semi-transparent so overlays (e.g. FPS counters) remain legible.
- **Misc**:
  - **Frame rate**: Rendering frame rate for the ambient effect.
  - **Transition**: Temporal color smoothing duration in milliseconds (`0` disables smoothing; `300–1000 ms` is a good starting range).
  - **Dithering / Dither Strength**: Applies triangular-PDF dithering on final output to reduce gradient banding.

### UI
- **Show in taskbar**: Toggle whether the app appears in the Windows taskbar.
- **Auto open settings**: Automatically open the configuration window when the app receives focus.
- **UI Scale**: Adjust the interface scaling factor.

---

## Building from Source

### Prerequisites
- Windows 10/11
- Visual Studio with C++20 support (MSVC)
- CMake 3.10+
- Windows SDK (for `fxc` HLSL shader compiler and DirectX 11 headers/libraries)

### Build Steps
```powershell
cmake -B build
cmake --build build --config Release
```

The build produces:
- `ambientlight.exe` — standard executable
- `ambientlight_a.exe` — executable linked with `uiAccess="true"` (for rendering above elevated/always-on-top windows when signed and installed)

---

## Third-Party Libraries
- [inipp](https://github.com/mcmtroffaes/inipp)
- [DirectXTK](https://github.com/microsoft/DirectXTK)
- [Dear ImGui](https://github.com/ocornut/imgui)
