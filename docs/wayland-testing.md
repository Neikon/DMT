# DMT visual and Flatpak testing

Run these checks in a Plasma Wayland session in the Bazzite VM. Use its Distrobox containers for native build dependencies. Keep a single DMT revision, wallpaper, display scale, palette mode and set of opacity values across the comparison. Record the toolkit and runtime versions as they can differ between a system app and its Flatpak.

## Set up the matrix

Build the [native galleries](../tools/gallery/README.md) in the VM. Install them under `$HOME/.local/opt/dmt-gallery` or set `DMT_GALLERY_BIN_DIR` to the directory containing the commands. Build and install the gallery Flatpaks with the instructions in the same README.

| Toolkit | Native command | Flatpak app ID |
| --- | --- | --- |
| GTK 4 | `dmt-gallery-gtk` | `io.github.Neikon.DMT.Gallery.Flatpak.Gtk4` |
| GTK 4 + libadwaita | `dmt-gallery-gtk --adwaita` | `io.github.Neikon.DMT.Gallery.Flatpak.Adwaita` |
| Qt Widgets | `dmt-gallery-widgets` | `io.github.Neikon.DMT.Gallery.Flatpak.Widgets` |
| Qt Quick | `dmt-gallery-quick` | `io.github.Neikon.DMT.Gallery.Flatpak.Quick` |
| Qt Quick + Kirigami | `dmt-gallery-quick --kirigami` | `io.github.Neikon.DMT.Gallery.Flatpak.Kirigami` |

For changes affecting any of these surfaces, run `tools/gallery/smoke-wayland.sh` across all ten cells. The script checks real Wayland windows and the Flatpak socket permissions, and exercises DMT both natively and inside the Qt Flatpaks. This is a startup check. Follow it with the relevant visual checks below.

## Compare the appearance and behavior

Repeat the relevant interactions in **both installation types for every toolkit**. Mark a case as not applicable when the gallery uses a different type of UI surface.

1. **Color and controls.** Inspect the window and header, form fields, focused and disabled controls, selected rows, and scrollbars. Switch between Overview and History. Use Tab or Shift+Tab to check visible focus. For palette changes, test with different wallpaper colors and compare the selected mode and the resulting colors after reopening each app.
2. **Transparency and Veil.** Put a detailed wallpaper or another window behind the gallery. Compare content, header and popup opacity, then try the Options menu, accent dropdown, Pinned tooltip and Save workspace dialog. Check the blur bounds, whether the control that opened a popup remains sharp, and rapid tooltip transitions. Record whether the surface is a separate Wayland popup or window, or an overlay drawn inside the app. KWin sees different surfaces in those cases.
3. **Settings changes.** Exercise Apply, Cancel and reverting the setting in DMT Settings. Where the application needs a restart, repeat the comparison after reopening it. Also confirm settings and files for unrelated apps are unaffected.

## Distinguish sandbox defaults from DMT integration

- First launch the Flatpaks with their default sandbox. Note the style, palette and GTK CSS actually available there. The sandboxed Qt apps include a DMT plugin compiled against the KDE SDK, so you can then opt into the test style with `flatpak run --env=QT_STYLE_OVERRIDE=DMT APP_ID`. Compare it with the same DMT revision natively. Avoid loading the system's Qt plugin into a different Flatpak runtime.
- For an equivalent-configuration comparison, put a **copy** of the VM's DMT configuration in the gallery's own `~/.var/app/APP_ID/config`. Qt may need `dmtrc` and `kdeglobals`. GTK may need the generated `gtk-4.0/gtk.css` and any relative imports such as `colors.css` and `kde_window_geometry.css`. Check the GTK theme and color preference also. A copy of the CSS can change the controls while leaving a different base theme in the sandbox. Back up existing files in the individual gallery sandbox, check what the copied CSS imports, and restore them after the test. This is a controlled comparison, separate from checking what reaches a default sandbox automatically. Keep host directory access and X11 sockets out of the test.
- Record the commit, app ID, native or Flatpak installation, toolkit/runtime and style, baseline or copied configuration, reproduction steps and result. For visual regressions capture matching screenshots or a short clip. Mark blocked or skipped checks by cell and explain the blocker.

For a suspected regression in a specific application such as Dolphin, Konsole or Zen, repeat the reported workflow in that application after the gallery checks.
