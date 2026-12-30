# DMT screenshots

Representative captures of DMT's visible behavior, taken in the Bazzite VM
(Plasma 6.8.4, Wayland `wayland-1`, 1280×800, scale 1) from revision
`ecdc1f8e9dfba1891772860d88a73c1e96fd0473` (DMT-main). Dark captures use the
`DMTDarkMaterial` scheme; light captures use `DMTLightMaterial`. The VM was
restored to `DMTDarkMaterial` afterwards and the config backups verified with
`sha256sum`.

Native Qt captures ran against the RPM built from the same revision
(`QT_PLUGIN_PATH` pointed at the extracted RPM, `kdeglobals` fixture with
`widgetStyle=DMT`). Flatpak captures used the `org.kde.KStyle.DMT` 6.11
extension built from the same revision, with read-only `kdeglobals` /
`gtk-4.0` grants. The test galleries are only-for-testing fixtures
(see `tools/gallery/README.md`).

| File | Shows | Variant | Install |
| --- | --- | --- | --- |
| `widgets-dark-native.png` | Qt Widgets: Wells, Glaze, Frost, toolbar, tabs | Dark | Native |
| `widgets-light-native.png` | Qt Widgets, light palette (Pastel) | Light | Native |
| `quick-dark-native.png` | Qt Quick Controls via `org.kde.desktop` | Dark | Native |
| `quick-light-native.png` | Qt Quick Controls, light palette | Light | Native |
| `kirigami-dark-native.png` | Kirigami window, responsive form | Dark | Native |
| `gtk-dark-native.png` | GTK 4 header bar and controls | Dark | Native |
| `adwaita-dark-native.png` | GTK 4 + libadwaita | Dark | Native |
| `veil-menu-dark-native.png` | Options popup menu (Frost/Veil) over Qt Widgets | Dark | Native |
| `widgets-dark-flatpak.png` | Qt Widgets via style extension | Dark | Flatpak |
| `quick-dark-flatpak.png` | Qt Quick via style extension | Dark | Flatpak |
| `kirigami-dark-flatpak.png` | Kirigami via style extension | Dark | Flatpak |
| `gtk-dark-flatpak.png` | GTK 4 with read-only CSS grants | Dark | Flatpak |
| `adwaita-dark-flatpak.png` | libadwaita with read-only CSS grants | Dark | Flatpak |
| `panel-light-native.png` | Plasma panel, light palette | Light | Native |

Regenerate following `docs/wayland-testing.md` (build the RPM and galleries
from the target revision, run the smoke checks, then capture with Spectacle).
