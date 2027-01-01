# DMT · Darkly Material Tokamak

DMT is a KDE Plasma 6 theme and a maintained fork of Darkly. It brings Tokamak-inspired surfaces and Material 3 palettes to Qt controls, window decorations, and the Plasma panel. DMT Dark and DMT Light support wallpaper-derived colors, optional GTK and libadwaita theming, and the Veil effect around dialogs and popups.

| DMT Dark | DMT Light |
| --- | --- |
| ![DMT Dark on Bazzite Wayland](docs/dmt-dark.webp) | ![DMT Light on Bazzite Wayland](docs/dmt-light.webp) |

See [Installation](#installation) and [Configuration](#configuration) below, or the linked guides: [Installation guide](docs/installation.md) · [Configuration guide](docs/configuration.md) · [Flatpak guide](docs/flatpak.md) · [Project](docs/project.md).

## Installation

Download the RPM for Fedora 45 (x86_64) or the DEB for Debian 13 (amd64) from [GitHub Releases](https://github.com/Neikon/DMT/releases). Merged PRs publish development prereleases with only the Fedora RPM and the Flatpak bundles; stable releases, published manually as `vYY.MM.DD.minor`, also include the Debian DEB and a COPR build.

When builds and tests pass, GitHub publishes the prerelease packages for the versioned snapshot of the merged PR, alongside `SHA256SUMS`.

- **Fedora:** `sudo dnf install ./dmt-*.rpm`
- **Debian:** `sudo apt install ./dmt_*.deb`
- **Bazzite:** `sudo rpm-ostree install ./dmt-*.rpm`, then reboot.

**Fedora via COPR** (Fedora 45):

```bash
sudo dnf copr enable -y neikon/dmt
sudo dnf install -y dmt
#In Bazzite
# sudo rpm-ostree install dmt

sudo dnf upgrade -y dmt
```

The `-y` flags accept automatically; without them, `dnf` asks `Is this ok [y/N]` the first time a COPR repo is enabled, which is expected and safe to answer `y` to.

Build from source, or remove a previous source install: see the [Installation guide](docs/installation.md) for prerequisites, the source build, COPR notes and restoration.

### Flatpak Qt apps

DMT publishes a shared style extension, `org.kde.KStyle.DMT`, for KDE 6.10 and 6.11 (x86_64 only). It contains only the Qt plugin (`dmt6.so`); the native style, decorations, Plasma theme and GTK colors are installed separately. Check your app's runtime, then install the matching branch:

```sh
flatpak remote-add --user --if-not-exists --from dmt \
  https://neikon.github.io/DMT/dmt.flatpakrepo
flatpak install --user dmt org.kde.KStyle.DMT//6.11
```

Use `//6.10` for apps on `org.kde.Platform//6.10`. A 6.11 build does not load in a 6.10 app and vice versa.

The extension alone does not force DMT on any app: each app still needs its own style selection, and the native style is installed separately. See the [Flatpak guide](docs/flatpak.md) for selecting the style, reading host settings, and revoking grants.

## Configuration

1. Sign out and sign back in to load DMT's Qt plugins.
2. In **System Settings → Colors & Themes → Global Theme**, choose **DMT Dark** or **DMT Light**. Open **DMT Settings** from the application launcher, or run `dmt-settings6`.
3. Use the **Preset** selector in **DMT Settings** for the full setup: Global Theme alone cannot apply DMT style settings, KWin effects or the panel layout. A preset applies those, keeps your pinned apps, and backs up overwritten config files under `~/.local/share/dmt/`. The presets are DMT, DMT Frosty (translucent), DMT Tokamak (mostly opaque, translucent title bar and tabs) and DMT Material (opaque, Material 3 palette), in either Dark or Light mode.
4. In **Desktop Effects**, enable **Blur** for Frost, keeping only one blur effect active. If you already use **Better Blur DX**, keep only that blur effect active. For the experimental window animations and Veil, enable **DMT Motion** and turn off **Maximize**, **Squash**, and **Dialog Parent** to avoid duplicate effects.

Enable **Use DMT colors in GTK and libadwaita apps** in **DMT Settings → General** before sharing any GTK CSS with Flatpaks, so `gtk.css` and `colors.css` exist. For Flatpaks, use only the read-only global grants below — no global `QT_STYLE_OVERRIDE` and no global `settings.ini`:

**Global Qt settings** (all Flatpaks, no `APP_ID`, no style selection):

```sh
flatpak override --user --filesystem=xdg-config/dmtrc:ro
```

**Global GTK / libadwaita CSS** (optional, all Flatpaks, no `APP_ID`, no `settings.ini`):

```sh
flatpak override --user \
  --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
  --filesystem=xdg-config/gtk-4.0/colors.css:ro
```

**One Qt Widgets app on KDE 6.10/6.11** (replace `APP_ID`, then reopen the app):

```sh
flatpak override --user --env=QT_STYLE_OVERRIDE=DMT \
  --filesystem=xdg-config/dmtrc:ro APP_ID
```

The global `dmtrc` grant only exposes host settings to apps with a runtime-compatible DMT plugin; it does not select the Qt style. The CSS grants mask each app's per-app copy of those files. Reopen apps after applying or revoking a global grant.

Details: [Configuration guide](docs/configuration.md) for activation, palettes and opacity, and [Qt Quick and Kirigami](docs/configuration.md#qt-quick-and-kirigami-opacity) for native Quick apps. For [Qt Quick and Kirigami in Flatpak](docs/flatpak.md#qt-quick-and-kirigami-in-flatpak), revocations and CSS exceptions, see the [Flatpak guide](docs/flatpak.md), in particular [Global opt-in](docs/flatpak.md#global-opt-in-all-flatpaks) and [GTK 4 and libadwaita](docs/flatpak.md#gtk-4-and-libadwaita).

## Acknowledgements

Thanks to the maintainers and contributors whose code, design references, and tools helped shape DMT.

- **[Darkly](https://github.com/Bali10050/Darkly)** is the upstream codebase. DMT retains its [license](COPYING) and [author credits](AUTHORS). Thanks to Bali10050 and the Darkly contributors for the code and fixes, and to KairikiFedora for translation updates.
- **[KDE Plasma and KWin](https://kde.org/plasma-desktop/)** provide the desktop, theming, and compositor infrastructure that DMT builds on.
- **[Tokamak](https://nicco.love/tokamak/design/)** is the main design inspiration for Pastel, Wells, Frost, Glaze, Veil, and motion. Thanks to **[tokamak-session](https://github.com/o-abuawad/tokamak-session)** for making the experimental session available to study. DMT implements its own Veil and motion effects for KWin.
- **[Material 3 Expressive](https://m3.material.io/blog/building-with-m3-expressive)** informed the tonal palettes and controls. DMT bundles **[Material Color Utilities](https://github.com/material-foundation/material-color-utilities)** for its Material 3 wallpaper palettes under the [bundled license](colors/material/LICENSE). **[KDE Material You Colors](https://github.com/luisbocanegra/kde-material-you-colors)** was a reference for wallpaper-driven palettes on Plasma.
- **[Flowtunes](https://www.flowtunes.app/)** was a visual reference for softly shadowed controls and the floating panel. **[Blur my Shell](https://github.com/aunetx/blur-my-shell)** was a reference for tuning translucency and blur.
- **[Better Blur DX](https://github.com/xarblu/kwin-effects-better-blur-dx)** provides optional per-window blur rules for apps that do not request background blur themselves.
