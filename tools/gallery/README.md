# DMT test galleries

The three gallery programs cover five toolkit variants. Each window uses the toolkit's own controls and your session's theme and palette. The sample workspace does not write settings or project files.

**Only for testing:** these galleries are fixtures for visual verification, not user-facing DMT apps. They are built separately from the DMT theme and are not shipped in the RPM, DEB, or Flatpak style extension packages. Run them as part of the test battery in the Bazzite VM (see [DMT visual and Flatpak testing](../../docs/wayland-testing.md)), not as a shipped feature.

| Gallery | Command | What it exercises |
| --- | --- | --- |
| GTK 4 | `dmt-gallery-gtk` | GTK header bar, notebook, fields and popover menu |
| GTK 4 + libadwaita | `dmt-gallery-gtk --adwaita` | Adwaita header bar, view switcher, preferences rows and alert dialog |
| Qt Widgets | `dmt-gallery-widgets` | Qt widget primitives, toolbar, tabs, table and message box |
| Qt Quick | `dmt-gallery-quick` | Qt Quick Controls, popups and modal dialog |
| Kirigami | `dmt-gallery-quick --kirigami` | The same Quick controls in a Kirigami window, plus a responsive form and inline message |

The **Options** menu and **Save workspace** dialog exercise popup and dialog rendering. Use the Qt Widgets gallery to check Veil around a separate modal window. Quick and Adwaita include dialogs drawn inside the app. Hover over **Pinned** to test a tooltip. The **History** tab has enough entries to exercise scrolling and selection. Leave a second window behind the gallery when checking transparency.

The Qt Quick modes choose no Quick style in app code: the platform, `QT_QUICK_CONTROLS_STYLE`, or the user setting applies, as for an ordinary app. The smoke output logs the style that actually loaded. To compare styles externally, launch the same gallery with `QT_QUICK_CONTROLS_STYLE=Fusion` or `QT_QUICK_CONTROLS_STYLE=org.kde.desktop`. The app likewise uses the configured system QStyle, which you can override for one run with `QT_STYLE_OVERRIDE=DMT` when DMT is installed and discoverable. Qt would otherwise derive the Quick style name from the `QStyle` name and look for a nonexistent `DMT` Quick style; the DMT style plugin defaults Quick Controls to `org.neikon.dmt` in that case, while an explicit `QT_QUICK_CONTROLS_STYLE` or a platform theme (e.g. KDE's `org.kde.desktop`, as `smoke-wayland.sh` uses) still wins.

## Run locally

Build the Qt apps with a C++ compiler, CMake and the Qt 6.8 or newer development modules for Widgets, Quick and Quick Controls. For the Quick apps, install the Qt Quick Controls and KDE desktop style QML modules. The Kirigami mode also needs the Kirigami QML module. The GTK app uses Python 3, PyGObject, GTK 4.10 or newer and, in Adwaita mode, libadwaita 1.5 or newer.

From the DMT repository root:

```sh
cmake -S tools/gallery -B build-gallery -DCMAKE_BUILD_TYPE=Release
cmake --build build-gallery
./build-gallery/dmt-gallery-widgets
./build-gallery/dmt-gallery-quick
./build-gallery/dmt-gallery-quick --kirigami
./tools/gallery/gtk.py
./tools/gallery/gtk.py --adwaita
```

With a graphical session available, pass `--smoke` to open a window briefly and exit. Run `cmake --install build-gallery --prefix "$HOME/.local/opt/dmt-gallery"` to install the commands where the Wayland smoke script looks for them. These tools build separately from the DMT theme and its RPM and DEB packages.

## Build the Flatpak variants

Install the GNOME 51 runtime and the KDE 6.11 runtime and SDK from Flathub if they are missing. For PR testing, use the [isolated installation in the Wayland guide](../../docs/wayland-testing.md#install-the-galleries-and-select-the-test-plugin). To install the galleries for regular use, run these commands from the repository root.

```sh
flatpak install --user flathub org.gnome.Platform//51 org.kde.Platform//6.11 org.kde.Sdk//6.11
tools/gallery/build-flatpaks.sh "$HOME/dmt-gallery-flatpaks"
for bundle in "$HOME"/dmt-gallery-flatpaks/*.flatpak; do
    flatpak install --user --reinstall "$bundle"
done
```

The build produces five individual Flatpak launcher entries. The Qt apps bundle no DMT plugin and set no plugin path; they are ordinary apps on the KDE runtime, so a default launch uses the runtime's default styles. To compare against DMT, install the shared `org.kde.KStyle.DMT` extension built from the same revision (see [Flatpak Qt apps: install the DMT style extension](../../docs/flatpak.md#flatpak-qt-apps-install-the-dmt-style-extension)) and select it at launch with `QT_STYLE_OVERRIDE=DMT`, exactly as an external app would. These test bundles use a Wayland-only sandbox without host file access. See the [Wayland testing checklist](../../docs/wayland-testing.md) for the baseline and DMT-selected runs.

With the extension installed and DMT selected, the Qt sandboxes still see only their own `dmtrc`, not the host `~/.config/dmtrc`. To test with your host settings, use the read-only per-app opt-in documented in [Flatpak apps and DMT settings](../../docs/flatpak.md#flatpak-apps-and-dmt-settings), for example `flatpak run --env=QT_STYLE_OVERRIDE=DMT --filesystem=xdg-config/dmtrc:ro io.github.Neikon.DMT.Gallery.Flatpak.Widgets`. When DMT was selected and the host `dmtrc` was granted, `ButtonHeight=17` (default 5) made the Pinned, Options and Save workspace buttons 12 px taller in Qt Widgets, Qt Quick and Kirigami, both natively and sandboxed. That measurement used `Controls: org.kde.desktop`, selected externally for the comparison; it bridges some controls through DMT, so do not expect every `dmtrc` setting to affect every Quick control, and do not infer the default Quick style from it.

The GTK 4 and Adwaita sandboxes likewise do not see the host `~/.config/gtk-4.0/`. Use the read-only opt-in documented in [GTK 4 and libadwaita](../../docs/flatpak.md#gtk-4-and-libadwaita), for example `flatpak run --filesystem=xdg-config/gtk-4.0/gtk.css:ro --filesystem=xdg-config/gtk-4.0/colors.css:ro --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro --filesystem=xdg-config/gtk-4.0/settings.ini:ro io.github.Neikon.DMT.Gallery.Flatpak.Gtk4`. The `kde_window_geometry.css` grant is needed only when the generated `gtk.css` imports it. The plain GTK 4 gallery needed the `settings.ini` grant for its dark base; without it the controls recolor but the window background stays light. The libadwaita gallery used only the CSS files in both light and dark.
