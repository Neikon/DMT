# Flatpak apps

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
flatpak remote-add --user --if-not-exists --from dmt \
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
[Wayland smoke script](../tools/gallery/smoke-wayland.sh) shows the launch flags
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

## Qt Quick and Kirigami in Flatpak

For KDE Flatpaks with the matching DMT style extension installed and DMT selected through `kdeglobals`, use:

```sh
flatpak run --unset-env=QT_STYLE_OVERRIDE --env=QT_QPA_PLATFORMTHEME=kde \
  --env=QT_QUICK_CONTROLS_STYLE=org.neikon.dmt \
  --env=QML_IMPORT_PATH=/usr/share/runtime/lib/plugins/DMT/qml \
  --env=QT_PLUGIN_PATH=/usr/share/runtime/lib/plugins/DMT:/app/lib/plugins:/usr/share/runtime/lib/plugins \
  --filesystem=xdg-config/dmtrc:ro APP_ID
```

Reopen the app after changing the opacity.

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

There is no single command that makes every Flatpak use DMT. The closest
global setup is two grants, plus a per-app style selection for Qt:

1. **Host settings for all Flatpaks.** Omit `APP_ID` so the read-only
   `dmtrc` grant applies to all current and future Flatpaks for this user.
   It only exposes settings to apps with a runtime-compatible DMT plugin
   (bundled or from the style extension); it does not enable DMT where the
   plugin is absent, and it does not select the Qt style:

   ```sh
   flatpak override --user --filesystem=xdg-config/dmtrc:ro
   ```

2. **GTK / libadwaita colors for all Flatpaks.** Grant only the CSS files
   globally (drop `kde_window_geometry.css` if your generated `gtk.css`
   does not import it). Do not grant `settings.ini` globally: libadwaita
   logs a nonfatal warning that `gtk-application-prefer-dark-theme` is
   unsupported when it sees the file, though it still follows the portal
   scheme:

   ```sh
   flatpak override --user \
     --filesystem=xdg-config/gtk-4.0/gtk.css:ro \
     --filesystem=xdg-config/gtk-4.0/colors.css:ro \
     --filesystem=xdg-config/gtk-4.0/kde_window_geometry.css:ro
   ```

3. **Qt style, per KDE app.** The global `dmtrc` grant alone is not enough:
   select DMT for each Qt Widgets app on a KDE 6.10/6.11 runtime, as
   described above:

   ```sh
   flatpak override --user --env=QT_STYLE_OVERRIDE=DMT \
     --filesystem=xdg-config/dmtrc:ro APP_ID
   ```

   This documentation sets no global `QT_STYLE_OVERRIDE`. Non-KDE runtimes
   do not use the KStyle extension.

Each global grant masks the app’s per-app copy of the file. A per-app
override can take precedence over the global one. Reopen apps after
applying or revoking a grant.

Plain GTK 4 apps in dark mode still need `settings.ini` for the dark base, as in the per-app grant above. Grant it to a confirmed plain GTK 4 app only, not globally:

```sh
flatpak override --user --filesystem=xdg-config/gtk-4.0/settings.ini:ro io.github.Neikon.DMT.Gallery.Flatpak.Gtk4
```

Only the plain GTK 4 gallery is confirmed to need it. Do not infer this from runtime for other apps; verify a plain GTK 4 app in dark mode first. If a previous global `settings.ini` grant is still in place, remove only that global grant and keep the CSS grants:

```sh
flatpak override --user --nofilesystem=xdg-config/gtk-4.0/settings.ini
```

After removing the global grant, an app whose per-app `settings.ini` is a verified empty (0-byte) placeholder may log `Failed to parse … missing the Settings group`. Move only such an empty placeholder aside; never remove a real per-app `settings.ini`.

Revoke the global grants by negating each path individually — do not use `--reset`, which would also clear unrelated global overrides:

```sh
flatpak override --user --nofilesystem=xdg-config/dmtrc

flatpak override --user \
  --nofilesystem=xdg-config/gtk-4.0/gtk.css \
  --nofilesystem=xdg-config/gtk-4.0/colors.css \
  --nofilesystem=xdg-config/gtk-4.0/kde_window_geometry.css \
  --nofilesystem=xdg-config/gtk-4.0/settings.ini
```
