# DMT · Darkly Material Tokamak

DMT is a KDE Plasma 6 theme and a maintained fork of Darkly. It brings Tokamak-inspired surfaces and Material 3 palettes to Qt controls, window decorations, and the Plasma panel. DMT Dark and DMT Light support wallpaper-derived colors, optional GTK and libadwaita theming, and the Veil effect around dialogs and popups.

| DMT Dark | DMT Light |
| --- | --- |
| ![DMT Dark on Bazzite Wayland](docs/dmt-dark.webp) | ![DMT Light on Bazzite Wayland](docs/dmt-light.webp) |

## Install from a package

Download the RPM for Fedora 45 (x86_64) or the DEB for Debian 13 (amd64) from [GitHub Releases](https://github.com/Neikon/DMT/releases). DMT currently publishes development prereleases only. When the builds and tests pass, PRs that change more than documentation publish the packages for the commit merged into `DMT-main`, alongside `SHA256SUMS`.

- Fedora desktop. Run `sudo dnf install ./dmt-*.rpm`.
- Debian desktop. Run `sudo apt install ./dmt_*.deb`.
- Bazzite. Run `sudo rpm-ostree install ./dmt-*.rpm` in the Bazzite session and reboot into the new deployment.

### Fedora via COPR

On Fedora 45, DMT is also published to the `Neikon/dmt` COPR project, so `dnf` can install and upgrade it:

```bash
sudo dnf copr enable Neikon/dmt
sudo dnf install dmt
sudo dnf upgrade dmt
```

The COPR build uses [`packaging/dmt.spec`](packaging/dmt.spec) and runs the same CTest suites as CI. The GitHub release RPM remains published as a fallback (and for direct `rpm-ostree` installs). On Bazzite, installing from an enabled COPR repo with `rpm-ostree` has not been verified yet; use the direct `rpm-ostree install ./dmt-*.rpm` flow above until it is.

If you already installed DMT from source, [uninstall that copy](#restore-and-uninstall) first so Plasma loads the packaged plugins.

## Build from source

Build with Qt 6 and KDE Frameworks development headers compatible with the target Plasma installation. On an immutable system such as Bazzite, run the installer in a Distrobox that shares the desktop user's home. Use a Fedora image matching the Bazzite release. The other prerequisites are a C++20 compiler, CMake, Extra CMake Modules, and the development packages for Qt Base, Qt Declarative, KDecoration and the KDE Frameworks listed in [CMakeLists.txt](CMakeLists.txt).

```bash
git clone --branch DMT-main https://github.com/Neikon/DMT.git DMT
cd DMT
./install.sh
```

The installer builds and installs DMT under `~/.local/opt/dmt` and registers its assets for the current Plasma user. Set `DMT_BUILD_DIR` to reuse an out-of-tree build directory and `DMT_BUILD_JOBS` to change the build parallelism.

## Activate

1. Sign out and sign back in to load DMT's Qt plugins.
2. In **System Settings → Colors & Themes → Global Theme**, choose **DMT Dark** or **DMT Light**. DMT also appears individually in **Application Style**, **Plasma Style**, and **Window Decorations**. Open **DMT Settings** from the application launcher, or run `dmt-settings6`.
3. Plasma's Global Theme cannot apply DMT style settings, KWin effects or panel settings (its engine only handles the color scheme, widget style, icons, Plasma Style and window decoration). Use the **Preset** selector above the tabs in **DMT Settings** instead: choosing DMT, DMT Frosty (translucent), DMT Tokamak (mostly opaque, translucent title bar and tabs, Tokamak palette) or DMT Material (opaque, Material 3 palette) there — in either Dark or Light mode, selected next to it — applies every style option, the KWin effects and the Plasma panel layout (your pinned apps are kept; overwritten config files are backed up under `~/.local/share/dmt/`). The same extras are also available from the checkout as `python3 tools/dmt-apply-variant.py <variant>` and `python3 tools/dmt-apply-panel.py`.
4. In **Desktop Effects**, use **Blur** for Frost. If you already use **Better Blur DX**, keep only that blur effect active. To try the experimental window animations and Veil, enable **DMT Motion** and turn off **Maximize**, **Squash**, and **Dialog Parent** to avoid duplicate effects. KWin may disable animation effects on software renderers. In **DMT Settings → Animations**, clear **Enable Veil** to keep DMT Motion without the blur around menus, tooltips, and dialogs.

## Restore and uninstall

Choose another **Global Theme** and restore your desktop effects. If you enabled DMT's GTK palette, turn it off in **DMT Settings → General** before removing DMT.

- **Source installation.** Run `./uninstall.sh` from the DMT checkout.
- **Fedora or Debian package.** Remove `dmt` with your package manager, then sign out and back in.
- **Bazzite package.** Run `sudo rpm-ostree uninstall dmt` in Bazzite and reboot.

After removing a source installation, sign out and back in to unload the Qt plugins. DMT keeps its settings in `~/.config/dmtrc`.

If you built the old **Floating Titlebar** effect manually, disable it in **Desktop Effects** and use that build's uninstall procedure to remove its plugin. Sign out and back in to unload it. DMT now uses the standard titlebar decoration.

## Wallpaper colors

With DMT Dark or DMT Light selected, open **DMT Settings → General → Color palette**, choose a mode and click **Apply**.

- **Fixed DMT** keeps the original surface colors and uses Plasma’s accent setting for highlights.
- **Tokamak Pastel** uses Plasma’s wallpaper accent to tint the DMT surfaces, including window backgrounds, headers, menus, and the panel.
- **Material 3** extracts a seed from the wallpaper on Plasma’s first screen and uses Google’s Tonal Spot algorithm to generate the light or dark palette. DMT maps the separate surface, container, accent and text roles to the Plasma color scheme. It checks for wallpaper changes while the mode is active. Leaving Material 3 restores Plasma’s accent settings, with wallpaper accent enabled when you choose Pastel.

Material 3 reads local wallpaper images, including Plasma wallpaper packages, or a solid color when the wallpaper plugin exposes one. Plugins that do not expose an image or a color use the Material fallback. [Material 3 color sources](https://m3.material.io/styles/color/dynamic/choosing-a-source)

## Qt Widgets background opacity

In **DMT Settings → Transparency → Qt Widgets**, adjust the backgrounds of standard windows and dialogs separately from lists, trees, and tables, including their alternating rows, headers, and table grid lines. The same section has independent controls for button fills, fields and selectors, tabs and their strip, and item selection fills. The controls adjust the painted backgrounds while keeping text and icons at their normal opacity. Reopen Qt Widgets apps after applying a change. At **100%**, each control restores the previous appearance for that surface. Standard dialogs at 100% retain the existing menu opacity behavior. Dolphin and Konsole use their own settings. App-drawn content can still cover the translucent background. Enable a blur effect in KWin to blur what shows through.

## Qt Quick and Kirigami opacity

The optional `org.neikon.dmt` Qt Quick Controls style uses the same **Window and dialog background** setting for standard windows, pages and dialogs. Standard menus, combo-box popups, popups and tooltips use **Context Menu** opacity. KDE's `org.kde.desktop` controls delegate button, input, tab, selection and supported view backgrounds to the DMT widget plugin. These settings also apply to the corresponding standard Qt Quick Controls inside Kirigami apps. Standard Quick toolbars use **Toolbar** opacity, group outlines use **List, tree and table background**, and indicator fills use **Button backgrounds**. Kirigami's standard application header uses **Toolbar** opacity, and its inline messages use **List, tree and table background**. In the **Connected** tab style, the active tab is outlined. To join that outline to its page, assign the sibling page container to the DMT TabBar's `connectedPane` property, as in the gallery. App-defined backgrounds can still paint their own surfaces. Select DMT as the KDE widget style first, then launch the app with:

```sh
env -u QT_STYLE_OVERRIDE QT_QPA_PLATFORMTHEME=kde \
  QT_QUICK_CONTROLS_STYLE=org.neikon.dmt APP
```

Enable **Blur GTK and Qt Quick popup backgrounds** in **DMT Settings → Transparency** to blur the background behind translucent combo-box popups and dialogs that stay inside the window. Popups in separate or native windows fall back to the translucent tint; enable KWin **Blur** for those surfaces. Reopen the app after changing the setting. Veil is unchanged.

Clear **Use the DMT switch design in Qt Quick and Kirigami** in **DMT Settings → General** to use KDE's stock switch instead; reopen the app to apply it.

For a local installation outside Qt's default paths, add the installation's QML directory to `QML_IMPORT_PATH` and its Qt plugins directory to `QT_PLUGIN_PATH`. For KDE Flatpaks with the matching DMT style extension installed and DMT selected through `kdeglobals`, use:

```sh
flatpak run --unset-env=QT_STYLE_OVERRIDE --env=QT_QPA_PLATFORMTHEME=kde \
  --env=QT_QUICK_CONTROLS_STYLE=org.neikon.dmt \
  --env=QML_IMPORT_PATH=/usr/share/runtime/lib/plugins/DMT/qml \
  --env=QT_PLUGIN_PATH=/usr/share/runtime/lib/plugins/DMT:/app/lib/plugins:/usr/share/runtime/lib/plugins \
  --filesystem=xdg-config/dmtrc:ro APP_ID
```

Reopen the app after changing the opacity.

## Plasma panel opacity

With **DMT** selected in **Plasma Style**, open **DMT Settings → Transparency → Plasma** and adjust **Panel background** (default 90%), **Popup background** (default 100%) and **Control backgrounds** (default 100%) from 0% to 100%. Click **Apply** to update all Plasma panels. The popup background is shared by panel popups, tooltips and the Kickoff launcher; tooltips keep a minimum 45% tint. Control backgrounds cover buttons, fields, switches and sliders without changing the popup background; switch and slider state indicators stay visible when control backgrounds are transparent. The sliders change the background fills. KWin's active blur effect controls the blur behind them. DMT replaces the current custom opacity variant each time you apply a different value. The defaults 90%/100%/100% restore the original DMT Plasma style and remove the custom variant.

Plasma may take a moment to redraw the panel after applying a change. If it still shows the old opacity, right-click the panel, enter **Edit Mode**, then exit. Signing out and back in also refreshes the panel.

## GTK and libadwaita colors

In **DMT Settings → General**, select **Use DMT colors in GTK and libadwaita apps**. It uses Plasma’s GTK color export and follows the current Plasma palette, including Pastel and Material 3. Reopen GTK apps after toggling the option or changing colors if they keep a cached palette. Flatpaks need the read-only opt-in under [Flatpak apps and DMT settings](#flatpak-apps-and-dmt-settings) and may use their own stylesheet.

In **DMT Settings → Transparency → GTK and libadwaita**, set the opacity of window backgrounds, header bars, menus and popovers, cards and grouped rows, buttons and indicators, fields and selectors, tabs, and selections. **100%** is the default for each control and applies no additional transparency. The GTK 4 scrollbar track follows the window opacity, and its thumb follows the button setting with a minimum opacity for visibility. Text and state marks keep their normal opacity. Apps with their own opaque surfaces may cover the tinted background. **Blur GTK and Qt Quick popup backgrounds** adds `backdrop-filter` to translucent popovers and dialogs: GTK 4.24 and newer forward it to the compositor, while GTK 4.22 filters it in-app. The compositor controls background blur for other surfaces. Apps that do not request it can use Better Blur DX’s optional per-window rules. Reopen GTK apps after changing the setting.

Clear the checkbox to remove DMT’s GTK color and opacity rules. Existing GTK stylesheets and Plasma’s own GTK integration are preserved. Turn the option off before uninstalling if you want to remove the user color rules.

## Flatpak Qt apps: install the DMT style extension

A Qt Flatpak does not need to bundle DMT itself. DMT publishes a shared style
extension, `org.kde.KStyle.DMT`, for KDE 6.10 and 6.11 (x86_64 only). It
contains only `dmt6.so` and installs into the `org.kde.KStyle` extension point
of the matching `org.kde.Platform` runtime, so any KDE-runtime Qt app can load
it. The extension is the **Qt plugin only**: it does not install window
decorations, the Plasma theme, GTK colors, or your settings. Selecting the
style and reading `dmtrc` are separate steps, covered below.

Check which runtime your app uses. Replace `APP_ID` with its Flatpak ID.

```sh
flatpak info --show-runtime APP_ID
```

Install from the signed [GitHub Pages repo](https://neikon.github.io/DMT/)
so `flatpak update` keeps it current. Add the remote once, then install the
branch matching your app's runtime:

```sh
flatpak remote-add --if-not-exists --from dmt \
  https://neikon.github.io/DMT/dmt.flatpakrepo
flatpak install --user dmt org.kde.KStyle.DMT//6.11
```

Use `//6.10` for apps on `org.kde.Platform//6.10`. A 6.11 build does not load
in a 6.10 app and vice versa; there is no build for KDE 6.9 or Qt 5, whose
Flathub KDE runtimes are end-of-life. Apps built on a custom Qt or a non-KDE
runtime do not use this extension. As a fallback, download the bundle from
[GitHub Releases](https://github.com/Neikon/DMT/releases) and check it against
`SHA256SUMS` in the same release:

```sh
flatpak install --user --bundle org.kde.KStyle.DMT-6.11-x86_64.flatpak
```

Then select DMT for one launch. The `--env` selects the plugin; the
read-only `dmtrc` grant is what lets it read your host settings:

```sh
flatpak run --env=QT_STYLE_OVERRIDE=DMT --filesystem=xdg-config/dmtrc:ro APP_ID
```

The command above targets Qt Widgets. For Qt Quick or Kirigami apps that try
to load a QML style named `DMT`, unset `QT_STYLE_OVERRIDE`. On KDE Platform,
the KDE platform theme can select DMT from `widgetStyle=DMT` in the `[KDE]`
group of `kdeglobals`. Select `org.kde.desktop` as the Quick Controls style
so it can delegate supported controls to the DMT widget plugin. The
[Wayland smoke script](tools/gallery/smoke-wayland.sh) shows the launch flags
with a temporary config file containing just that setting.

Create your settings natively first (DMT Settings writes `dmtrc`); the grant
only exposes a file that already exists. Without the grant, the app uses its
own per-app `dmtrc` (see [Flatpak apps and DMT settings](#flatpak-apps-and-dmt-settings)).
Installing the extension alone does not force DMT on any app — an app still
needs `QT_STYLE_OVERRIDE=DMT` or its own style selection, and controls that
use their own rendering or stylesheet may ignore some settings. The
`org.kde.desktop` Qt Quick style delegates some controls to the Qt widget style.

To make the same selection and read-only `dmtrc` access persistent for one
app, use a per-app override instead of the launch flags:

```sh
flatpak override --user --env=QT_STYLE_OVERRIDE=DMT \
  --filesystem=xdg-config/dmtrc:ro APP_ID
```

To stop using DMT in one app, run
`flatpak override --user --unset-env=QT_STYLE_OVERRIDE --nofilesystem=xdg-config/dmtrc APP_ID`.
If you no longer use the extension with any app on that branch, uninstall it
with `flatpak uninstall --user org.kde.KStyle.DMT//6.11` (or `//6.10`).
Avoid `flatpak override --user --reset APP_ID`, which removes every override
for the app. Re-check the override after an app update.

Build the bundles yourself from a checkout, after installing the matching
SDK and runtime:

```sh
flatpak install --user org.kde.Sdk//6.11 org.kde.Platform//6.11
flatpak/build-dmt-style.sh 6.11 "$HOME/dmt-style-bundles"
```

## Flatpak apps and DMT settings

The gallery apps bundle no DMT plugin: with the shared style extension installed and `QT_STYLE_OVERRIDE=DMT` selected at launch, the KDE 6.11 gallery apps tested report `QStyle: dmt` while still not seeing the host settings. Without the extension or the selection they use the runtime's default style. By default the sandbox only sees its own `~/.var/app/APP_ID/config/dmtrc`, which may be empty or stale, never the host `~/.config/dmtrc`. Selecting the plugin is not the same as loading your settings.

To use your host `dmtrc` for one launch, grant read-only access to that single file:

```sh
flatpak run --filesystem=xdg-config/dmtrc:ro APP_ID
```

The host file is mounted read-only at the sandbox’s `$XDG_CONFIG_HOME/dmtrc`, masking the per-app copy. The grant exposes only `dmtrc`; the app’s other permissions depend on its own manifest. In the gallery apps this left `kdeglobals` unreadable, and the app cannot write settings back. The grant only exposes a file that already exists — create your settings natively first (DMT Settings writes `dmtrc`).

Prerequisites and limits:

- The app needs a DMT plugin built for its runtime ABI from the matching [style extension](#flatpak-qt-apps-install-the-dmt-style-extension); the gallery apps no longer bundle one. Do not load the host’s Qt plugin into a Flatpak runtime.
- `QT_STYLE_OVERRIDE=DMT` selects the style; `dmtrc` only takes effect once the plugin is loaded. The gallery apps choose no style in app code, so their default `QStyle` and Quick `Controls:` style are whatever the platform or environment selects.
- Measured on the gallery controls with DMT selected externally and the host `dmtrc` granted, `ButtonHeight=17` (default 5) made the Pinned, Options and Save workspace buttons 12 px taller in Qt Widgets, Qt Quick and Kirigami, both natively and sandboxed. The Quick comparison selected `QT_QUICK_CONTROLS_STYLE=org.kde.desktop`, which bridges some controls through DMT; other Quick controls may render themselves, so do not expect every `dmtrc` setting to affect every Quick control.
- No host palette transfer was measured. The grant exposes only `dmtrc`, not `kdeglobals`, and DMT polishes the palette the app already has; a missing `kdeglobals` alone does not prove a palette mismatch.

To make the grant persistent for one app, use a user override instead of the flag:

```sh
flatpak override --user --filesystem=xdg-config/dmtrc:ro APP_ID
```

Revoke only this grant with `flatpak override --user --nofilesystem=xdg-config/dmtrc APP_ID` (it leaves a negation entry, which is fine, and preserves the app’s other overrides). Use `flatpak override --user --reset APP_ID` only when deliberately removing every override for that app. The grant is per app ID, so re-check it after an app update.

### GTK 4 and libadwaita

Enable **Use DMT colors in GTK and libadwaita apps** first, so `$XDG_CONFIG_HOME/gtk-4.0/gtk.css` contains the DMT rules and `colors.css` exists. For one launch, grant the GTK 4 files read-only. In the gallery tests, plain GTK 4 needed `settings.ini` for the dark base. The CSS files were sufficient for libadwaita, whose style manager followed the session’s light or dark scheme.

```sh
# Plain GTK 4
flatpak run \
  --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
  --filesystem=xdg-config/gtk-4.0/colors.css:ro \
  --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro \
  --filesystem=xdg-config/gtk-4.0/settings.ini:ro \
  APP_ID

# libadwaita: drop the settings.ini flag
flatpak run \
  --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
  --filesystem=xdg-config/gtk-4.0/colors.css:ro \
  --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro \
  APP_ID
```

Each file is mounted read-only at the sandbox’s `$XDG_CONFIG_HOME/gtk-4.0/`, masking the per-app copy. Grant `kde_window_geometry.css` only when your generated `gtk.css` imports it (the Plasma-generated file in the gallery test does) and `colors.css` whenever it imports that. For plain GTK 4, `settings.ini` carries `gtk-application-prefer-dark-theme`: in the gallery test, CSS alone recolored the controls but left a light window background around them in dark mode, and the appearance portal reporting dark was not enough on its own. Relaunching without the flags restores the sandbox baseline.

To make the grant persistent for one app, use the same flags with `flatpak override --user`, then revoke only the granted paths with `--nofilesystem=`:

```sh
flatpak override --user \
  --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
  --filesystem=xdg-config/gtk-4.0/colors.css:ro \
  --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro \
  --filesystem=xdg-config/gtk-4.0/settings.ini:ro \
  APP_ID

flatpak override --user \
  --nofilesystem=xdg-config/gtk-4.0/gtk.css \
  --nofilesystem=xdg-config/gtk-4.0/colors.css \
  --nofilesystem=xdg-config/gtk-4.0/kde_window_geometry.css \
  --nofilesystem=xdg-config/gtk-4.0/settings.ini \
  APP_ID
```

For a libadwaita-only grant, omit `settings.ini` from both commands. The grant exposes only files that already exist, never writes, and depends on the app’s own manifest for everything else. Apps with their own stylesheet may still override DMT colors. Reopen the app after changing the DMT palette or light/dark scheme.

### Global opt-in (all Flatpaks)

Omit `APP_ID` to make the GTK grant user-wide instead of per app. It then applies to all current and future Flatpaks for this user, and each file masks the app’s per-app copy. A per-app override can take precedence over the global one. Reopen apps after applying or revoking it.

Grant only the CSS files globally. Do not grant `settings.ini` globally: libadwaita logs a nonfatal warning that `gtk-application-prefer-dark-theme` is unsupported when it sees the file, though it still follows the portal scheme.

```sh
flatpak override --user \
  --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
  --filesystem=xdg-config/gtk-4.0/colors.css:ro \
  --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro
```

Grant `kde_window_geometry.css` only when your generated `gtk.css` imports it.

Plain GTK 4 apps in dark mode still need `settings.ini` for the dark base, as in the per-app grant above. Grant it to a confirmed plain GTK 4 app only, not globally:

```sh
flatpak override --user --filesystem=xdg-config/gtk-4.0/settings.ini:ro io.github.Neikon.DMT.Gallery.Flatpak.Gtk4
```

Only the plain GTK 4 gallery is confirmed to need it. Do not infer this from runtime for other apps; verify a plain GTK 4 app in dark mode first. If a previous global `settings.ini` grant is still in place, remove only that global grant and keep the CSS grants:

```sh
flatpak override --user --nofilesystem=xdg-config/gtk-4.0/settings.ini
```

After removing the global grant, an app whose per-app `settings.ini` is a verified empty (0-byte) placeholder may log `Failed to parse … missing the Settings group`. Move only such an empty placeholder aside; never remove a real per-app `settings.ini`.

Revoke the global GTK grant by negating each path individually — do not use `--reset`, which would also clear unrelated global overrides:

```sh
flatpak override --user \
  --nofilesystem=xdg-config/gtk-4.0/gtk.css \
  --nofilesystem=xdg-config/gtk-4.0/colors.css \
  --nofilesystem=xdg-config/gtk-4.0/kde_window_geometry.css \
  --nofilesystem=xdg-config/gtk-4.0/settings.ini
```

The Qt `dmtrc` grant is a separate, optional global override. It only exposes host settings to apps with a runtime-compatible DMT plugin (bundled or from the style extension); it does not enable DMT where the plugin is absent, and this documentation sets no global `QT_STYLE_OVERRIDE`:

```sh
flatpak override --user --filesystem=xdg-config/dmtrc:ro

flatpak override --user --nofilesystem=xdg-config/dmtrc
```

## Blur in Konsole and other apps

DMT uses KWin's built-in **Blur** effect for Frost. An app with a translucent background also needs to request blur for its own window. DMT Motion supplies Veil separately.

- **Konsole.** Open **Edit Current Profile → Appearance**, edit the active color scheme, and enable **Blur background** alongside background transparency. Bazzite's Vapor scheme has 90% opacity and leaves its blur setting disabled.
- **Zen Browser.** In `about:config`, set `zen.widget.linux.transparency` and `browser.tabs.allow_transparent_browser` to `true`. For a translucent sidebar, also set `zen.theme.acrylic-sidebar` to `true`. Restart Zen. Opaque page backgrounds still cover the desktop.

With Zen 1.28b (Flatpak) on Bazzite Wayland, a transparent test page showed the desktop clearly. The browser never sent a blur request to KWin during the test, so the background stayed sharp. To blur behind Zen or similar apps, **Better Blur DX** is an optional replacement for KWin's built-in Blur. Its force-blur rules let you target individual translucent windows.

Use one blur effect at a time. When switching between **Blur** and **Better Blur DX**, disable the current effect and click **Apply** before enabling the other. If blur extends outside a floating panel after switching effects, disable both, click **Apply**, then enable your chosen effect. [KWin floating panel issue](https://bugs.kde.org/show_bug.cgi?id=517396) · [Better Blur DX compatibility](https://github.com/xarblu/kwin-effects-better-blur-dx#incompatibility-with-other-effects)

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

The programs in [`tools/gallery/`](tools/gallery/README.md) are test-only fixtures, not user-facing DMT apps. They exercise GTK 4, Qt Widgets, Qt Quick, and Kirigami controls so visual behavior can be checked against the current DMT revision. They are built separately from the DMT theme and are not shipped in the RPM, DEB, or Flatpak style extension packages. Run them as part of the test battery in the Bazzite VM, following [DMT visual and Flatpak testing](docs/wayland-testing.md).

## Branches and upstream

- [`DMT-main`](https://github.com/Neikon/DMT/tree/DMT-main) is the default branch and the target for DMT contributions and package builds.
- [`Darkly-mirror`](https://github.com/Neikon/DMT/tree/Darkly-mirror) tracks the original Darkly `main`. For DMT packages or source installs, use `DMT-main`. Update the mirror from Darkly and review upstream fixes separately before bringing them into DMT.

The project moved from `Neikon/Darkly` to `Neikon/DMT`. For an older clone, use `https://github.com/Neikon/DMT.git` as its remote and switch to `DMT-main`.

## Credits and acknowledgements

Thanks to the maintainers and contributors whose code, design references, and tools helped shape DMT.

- **[Darkly](https://github.com/Bali10050/Darkly)** is the upstream codebase. DMT retains its [license](COPYING) and [author credits](AUTHORS). Thanks to Bali10050 and the Darkly contributors for the code and fixes, and to KairikiFedora for translation updates.
- **[KDE Plasma and KWin](https://kde.org/plasma-desktop/)** provide the desktop, theming, and compositor infrastructure that DMT builds on.
- **[Tokamak](https://nicco.love/tokamak/design/)** is the main design inspiration for Pastel, Wells, Frost, Glaze, Veil, and motion. Thanks to **[tokamak-session](https://github.com/o-abuawad/tokamak-session)** for making the experimental session available to study. DMT implements its own Veil and motion effects for KWin.
- **[Material 3 Expressive](https://m3.material.io/blog/building-with-m3-expressive)** informed the tonal palettes and controls. DMT bundles **[Material Color Utilities](https://github.com/material-foundation/material-color-utilities)** for its Material 3 wallpaper palettes under the [bundled license](colors/material/LICENSE). **[KDE Material You Colors](https://github.com/luisbocanegra/kde-material-you-colors)** was a reference for wallpaper-driven palettes on Plasma.
- **[Flowtunes](https://www.flowtunes.app/)** was a visual reference for softly shadowed controls and the floating panel. **[Blur my Shell](https://github.com/aunetx/blur-my-shell)** was a reference for tuning translucency and blur.
- **[Better Blur DX](https://github.com/xarblu/kwin-effects-better-blur-dx)** provides optional per-window blur rules for apps that do not request background blur themselves.
