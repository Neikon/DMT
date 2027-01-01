# Project

## Design coverage

| Tokamak idea | DMT implementation |
| --- | --- |
| **Pastel** | Light and dark palettes with optional wallpaper tint across the color scheme. The opacity of content and sidebars follows the DMT transparency settings. |
| **Wells** | Recessed fields, groups, and slider tracks with a hairline and soft inner shading. |
| **Frost** | Menus, tooltips, dialogs, headers, status bars, and Plasma surfaces use a 90% tint where their surface supports alpha. Blur and contrast depend on the compositor. |
| **Glaze** | Tonal hover, checked and pressed states, with a pointer-following highlight on push buttons and a distinct fill for primary actions. |
| **Veil** | A transparent KWin veil blurs and lightly desaturates the area around native dialogs, menus, drop-downs and tooltips. It fades with distance over 200 px. Modal dialogs also softly veil the rest of the blocked window. |
| **Timing and direction** | Widget state fades and stacked-page transitions follow KDE's animation speed. Widget motion uses a critically damped curve. Stacked pages move in index order, mirrored for right-to-left layouts. |
| **Arcs and origin** | DMT Motion uses staggered axes for window transitions and grows app popups from the pointer when it can infer their origin. KWin supplies the geometry for minimize and restore. |
| **Iconography** | DMT ships the Tokamak icon pack as `DMT-Tokamak Light` and `DMT-Tokamak Dark` (symbolic actions at 16, 22, 32, and 48 px, plus layered folders at 32, 48, 64, and 96 px). The Light global theme selects the light pack; the other themes select the dark pack. Missing icons fall back to Breeze, then Hicolor. |

The full Tokamak behavior also involves application and compositor changes. DMT leaves app-specific list reflow, touchpad gesture physics, and the Veil around ordinary active windows and popups drawn inside an application surface to those layers. The KWin popup effect approximates the origin and uses scaling without Tokamak's combined crop. Qt Quick coverage depends on the application's controls and the KDE platform integration.

## Verification

The Fedora 45 and Debian 13 package jobs build DMT and run its tests. The DMT Dark and DMT Light global themes were loaded in a Bazzite 45 VM with Plasma 6.8.4 on Wayland. The Qt tests cover application-style rendering and configuration, including the Qt Quick tool-button regression fix. DMT Motion was also exercised in the VM with animations temporarily enabled for its software renderer.

## Test galleries

The programs in [`tools/gallery/`](../tools/gallery/README.md) are test-only fixtures, not user-facing DMT apps. They exercise GTK 4, Qt Widgets, Qt Quick, and Kirigami controls so visual behavior can be checked against the current DMT revision. They are built separately from the DMT theme and are not shipped in the RPM, DEB, or Flatpak style extension packages. Run them as part of the test battery in the Bazzite VM, following [DMT visual and Flatpak testing](wayland-testing.md).

## Branches and upstream

- [`DMT-main`](https://github.com/Neikon/DMT/tree/DMT-main) is the default branch and the target for DMT contributions and package builds.
- [`Darkly-mirror`](https://github.com/Neikon/DMT/tree/Darkly-mirror) tracks the original Darkly `main`. For DMT packages or source installs, use `DMT-main`. Update the mirror from Darkly and review upstream fixes separately before bringing them into DMT.

The project moved from `Neikon/Darkly` to `Neikon/DMT`. For an older clone, use `https://github.com/Neikon/DMT.git` as its remote and switch to `DMT-main`.

Contributions follow [Contributing to DMT on GitHub](github-workflow.md).
