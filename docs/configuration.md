# Configuration

## Activate

1. Sign out and sign back in to load DMT's Qt plugins.
2. In **System Settings → Colors & Themes → Global Theme**, choose **DMT Dark** or **DMT Light**. DMT also appears individually in **Application Style**, **Plasma Style**, and **Window Decorations**. Open **DMT Settings** from the application launcher, or run `dmt-settings6`.
3. Plasma's Global Theme cannot apply DMT style settings, KWin effects or panel settings (its engine only handles the color scheme, widget style, icons, Plasma Style and window decoration). Use the **Preset** selector above the tabs in **DMT Settings** instead: choosing DMT, DMT Frosty (translucent), DMT Tokamak (mostly opaque, translucent title bar and tabs, Tokamak palette) or DMT Material (opaque, Material 3 palette) there — in either Dark or Light mode, selected next to it — applies every style option, the KWin effects and the Plasma panel layout (your pinned apps are kept; overwritten config files are backed up under `~/.local/share/dmt/`). The same extras are also available from the checkout as `python3 tools/dmt-apply-variant.py <variant>` and `python3 tools/dmt-apply-panel.py`.
4. In **Desktop Effects**, use **Blur** for Frost. If you already use **Better Blur DX**, keep only that blur effect active. To try the experimental window animations and Veil, enable **DMT Motion** and turn off **Maximize**, **Squash**, and **Dialog Parent** to avoid duplicate effects. KWin may disable animation effects on software renderers. In **DMT Settings → Animations**, clear **Enable Veil** to keep DMT Motion without the blur around menus, tooltips, and dialogs.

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

For a local installation outside Qt's default paths, add the installation's QML directory to `QML_IMPORT_PATH` and its Qt plugins directory to `QT_PLUGIN_PATH`. For KDE Flatpaks, see [Qt Quick and Kirigami in Flatpak](flatpak.md#qt-quick-and-kirigami-in-flatpak).

Reopen the app after changing the opacity.

## Plasma panel opacity

With **DMT** selected in **Plasma Style**, open **DMT Settings → Transparency → Plasma** and adjust **Panel background** (default 90%), **Popup background** (default 100%) and **Control backgrounds** (default 100%) from 0% to 100%. Click **Apply** to update all Plasma panels. The popup background is shared by panel popups, tooltips and the Kickoff launcher; tooltips keep a minimum 45% tint. Control backgrounds cover buttons, fields, switches and sliders without changing the popup background; switch and slider state indicators stay visible when control backgrounds are transparent. The sliders change the background fills. KWin's active blur effect controls the blur behind them. DMT replaces the current custom opacity variant each time you apply a different value. The defaults 90%/100%/100% restore the original DMT Plasma style and remove the custom variant.

Plasma may take a moment to redraw the panel after applying a change. If it still shows the old opacity, right-click the panel, enter **Edit Mode**, then exit. Signing out and back in also refreshes the panel.

## GTK and libadwaita colors

In **DMT Settings → General**, select **Use DMT colors in GTK and libadwaita apps**. It uses Plasma’s GTK color export and follows the current Plasma palette, including Pastel and Material 3. Reopen GTK apps after toggling the option or changing colors if they keep a cached palette. Flatpaks need the read-only opt-in under [Flatpak apps and DMT settings](flatpak.md#flatpak-apps-and-dmt-settings) and may use their own stylesheet.

In **DMT Settings → Transparency → GTK and libadwaita**, set the opacity of window backgrounds, header bars, menus and popovers, cards and grouped rows, buttons and indicators, fields and selectors, tabs, and selections. **100%** is the default for each control and applies no additional transparency. The GTK 4 scrollbar track follows the window opacity, and its thumb follows the button setting with a minimum opacity for visibility. Text and state marks keep their normal opacity. Apps with their own opaque surfaces may cover the tinted background. **Blur GTK and Qt Quick popup backgrounds** adds `backdrop-filter` to translucent popovers and dialogs: GTK 4.24 and newer forward it to the compositor, while GTK 4.22 filters it in-app. The compositor controls background blur for other surfaces. Apps that do not request it can use Better Blur DX’s optional per-window rules. Reopen GTK apps after changing the setting.

Clear the checkbox to remove DMT’s GTK color and opacity rules. Existing GTK stylesheets and Plasma’s own GTK integration are preserved. Turn the option off before uninstalling if you want to remove the user color rules.

## Blur in Konsole and other apps

DMT uses KWin's built-in **Blur** effect for Frost. An app with a translucent background also needs to request blur for its own window. DMT Motion supplies Veil separately.

- **Konsole.** Open **Edit Current Profile → Appearance**, edit the active color scheme, and enable **Blur background** alongside background transparency. Bazzite's Vapor scheme has 90% opacity and leaves its blur setting disabled.
- **Zen Browser.** In `about:config`, set `zen.widget.linux.transparency` and `browser.tabs.allow_transparent_browser` to `true`. For a translucent sidebar, also set `zen.theme.acrylic-sidebar` to `true`. Restart Zen. Opaque page backgrounds still cover the desktop.

With Zen 1.28b (Flatpak) on Bazzite Wayland, a transparent test page showed the desktop clearly. The browser never sent a blur request to KWin during the test, so the background stayed sharp. To blur behind Zen or similar apps, **Better Blur DX** is an optional replacement for KWin's built-in Blur. Its force-blur rules let you target individual translucent windows.

Use one blur effect at a time. When switching between **Blur** and **Better Blur DX**, disable the current effect and click **Apply** before enabling the other. If blur extends outside a floating panel after switching effects, disable both, click **Apply**, then enable your chosen effect. [KWin floating panel issue](https://bugs.kde.org/show_bug.cgi?id=517396) · [Better Blur DX compatibility](https://github.com/xarblu/kwin-effects-better-blur-dx#incompatibility-with-other-effects)
