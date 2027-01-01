# DMT visual and Flatpak testing

Run these checks in a Plasma Wayland session in the Bazzite VM. Use its Distrobox containers for native build dependencies. Keep a single DMT revision, wallpaper, display scale, palette mode and set of opacity values across the comparison. Record the toolkit and runtime versions as they can differ between a system app and its Flatpak.

## Run from the host over SSH

The host runs Git and editing. Start here for every graphical check, even if the host also reports a Wayland display. Connect while Plasma is open in the VM. Run the remaining commands in the VM's Bash session.

```bash
ssh -t -o BatchMode=yes -p 2223 neikon@127.0.0.1 bash -l
```

For a non-interactive command runner, use the same SSH target with a remote command and omit `-t`. Start with this probe to confirm that SSH reaches the VM and the gallery is present.

```bash
ssh -o BatchMode=yes -o ConnectTimeout=5 -p 2223 neikon@127.0.0.1 \
    'hostname; loginctl list-sessions; ls "$HOME/.local/opt/dmt-gallery/bin"'
```

```bash
export XDG_RUNTIME_DIR="/run/user/$(id -u)"
export DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
WAYLAND_DISPLAY=$(systemctl --user show-environment | sed -n 's/^WAYLAND_DISPLAY=//p')
export WAYLAND_DISPLAY
test -n "$WAYLAND_DISPLAY" && test -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
```

If the socket check fails, check the desktop session with `loginctl list-sessions` and `loginctl show-session SESSION_ID -p Type -p State`. The current Bazzite setup uses `wayland-1`. Run the gallery matrix from Bazzite itself. Its GTK 4 and libadwaita typelibs can be available even when the Fedora Distrobox lacks them.

For a single interactive check on an existing build, create a capture directory with `scratch=$(mktemp -d "$HOME/dmt-wayland.XXXXXX")`, then go to [Capture and interact with the VM desktop](#capture-and-interact-with-the-vm-desktop). Record the gallery and plugin you use. For a PR or a requested SHA, use the build procedure below to tie the result to that revision.

### Build the PR revision

Set `pr` to the PR number and `sha` to the full head SHA under review. Fetch the PR in the VM and check that its head still matches before creating a detached worktree.

```bash
repo="$HOME/Proyectos/DMT"
git -C "$repo" fetch origin "refs/pull/${pr:?Set the PR number}/head" || exit 1
test "$(git -C "$repo" rev-parse FETCH_HEAD)" = "${sha:?Set the full PR head SHA}" || exit 1
scratch=$(mktemp -d "$HOME/dmt-wayland.XXXXXX")
git -C "$repo" worktree add --detach "$scratch/source" "$sha" || exit 1
```

For native packaging checks, use the VM's Distroboxes. The packaging script runs the existing CTest suites before producing the packages.

```bash
distrobox enter darkly-f45 -- "$scratch/source/ci/build-package.sh" rpm \
    "$scratch/build-rpm" "$scratch/packages" || exit 1
distrobox enter dmt-debian13 -- "$scratch/source/ci/build-package.sh" deb \
    "$scratch/build-deb" "$scratch/packages" || exit 1
```

### Reload a KWin script effect

KWin 6.8 has no `loadScript` D-Bus method, and `reconfigure` does not re-run a script effect. To test a changed effect script (for example `motion/dmtmotion/contents/code/main.js`), replace the compositor after installing the new file:

```bash
effect="$HOME/.local/share/kwin/effects/dmtmotion/contents/code/main.js"
cp "$effect" "$scratch/main.js.orig"   # back up the installed version first
cp "$scratch/source/motion/dmtmotion/contents/code/main.js" "$effect"
diff -q "$scratch/source/motion/dmtmotion/contents/code/main.js" "$effect" || exit 1

export XDG_RUNTIME_DIR="/run/user/$(id -u)"
export DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
old=$(pgrep -x kwin_wayland | head -1)
( busctl --user call org.kde.KWin /KWin org.kde.KWin replace >/dev/null 2>&1 & )
for ((i = 0; i < 30; i++)); do sleep 1; pid=$(pgrep -x kwin_wayland | head -1); [[ -n "$pid" && "$pid" != "$old" ]] && break; done
test -S "$XDG_RUNTIME_DIR/wayland-1" || exit 1
```

Restore the backup only if the PR has not merged yet; after a merge, leave the VM on the merged revision (see [github-workflow.md](github-workflow.md#vm-gui-checks)).

### Install the galleries and select the test plugin

Build and install the [native galleries](../tools/gallery/README.md#run-locally) from `$scratch/source`. The smoke script uses `$HOME/.local/opt/dmt-gallery/bin` by default. Set `DMT_GALLERY_BIN_DIR` if you installed them elsewhere.

Build the five Flatpaks from the same worktree. Check the [runtime and SDK prerequisites](../tools/gallery/README.md#build-the-flatpak-variants) first. Use a separate Flatpak installation for this run: `FLATPAK_USER_DIR` isolates installation and overrides, but apps with the same IDs still share per-app data under `~/.var/app/APP_ID`, so reuse those IDs without editing their config and treat that data as shared. If SSH interrupts the build, run it as a transient `systemd-run --user` service and check its exit status and log before installing. The galleries bundle no DMT plugin and set no plugin path; install them first and record a baseline launch of each with no style selection and no extension installed. The baseline passes no style-selection flags at all (`QT_STYLE_OVERRIDE`, `QT_QUICK_CONTROLS_STYLE`), so the `QStyle` and Quick `Controls:` style each reports are whatever the platform and runtime defaults choose on this machine — do not assume them. A baseline run with a pre-existing global GTK grant still counts as a baseline for the Qt cases; note any such grant.

```bash
"$scratch/source/tools/gallery/build-flatpaks.sh" "$scratch/bundles" \
    > "$scratch/flatpak-build.log" 2>&1 || exit 1
export FLATPAK_USER_DIR="$scratch/flatpak-user"
for bundle in "$scratch"/bundles/*.flatpak; do
    flatpak install --user --noninteractive --bundle "$bundle" || exit 1
done
# Baseline: no extension, no style-selection flags. Only the Wayland backend
# is set; record each app's reported QStyle / Controls: style.
for variant in Gtk4 Adwaita Widgets Quick Kirigami; do
    flatpak run --env=QT_QPA_PLATFORM=wayland --env=GDK_BACKEND=wayland \
        "io.github.Neikon.DMT.Gallery.Flatpak.$variant" --smoke || exit 1
done
```

Then build the shared style extension from the same worktree and SHA and install it into the same isolated installation. The DMT comparison uses only this extension plus launch flags, matching an external app: no bundled plugin, no injected `QT_PLUGIN_PATH`.

```bash
env -u FLATPAK_USER_DIR "$scratch/source/flatpak/build-dmt-style.sh" 6.11 "$scratch/style-bundles" \
    > "$scratch/style-build.log" 2>&1 || exit 1
flatpak install --user --noninteractive --bundle \
    "$scratch/style-bundles/org.kde.KStyle.DMT-6.11-x86_64.flatpak" || exit 1
```

Extract the Fedora RPM from this run and point native Qt at its plugin directory before launching any native gallery. Use the VM's Qt when it matches the RPM's ABI. If it differs, run the native Qt cases in the matching Distrobox with the same Wayland session.

```bash
prefix="$scratch/rpm-prefix"
mkdir -p "$prefix" || exit 1
(
    set -o pipefail
    cd "$prefix" || exit 1
    rpm2cpio "$scratch"/packages/*.rpm | cpio -idmu --quiet
) || exit 1
export QT_PLUGIN_PATH="$prefix/usr/lib64/qt6/plugins"
test -f "$QT_PLUGIN_PATH/styles/dmt6.so" || exit 1
```

### Run the ten startup checks

```bash
"$scratch/source/tools/gallery/smoke-wayland.sh" > "$scratch/wayland-smoke.log" 2>&1
result=$?
cat "$scratch/wayland-smoke.log"
printf 'Smoke exit status: %s\n' "$result"
```

The script checks Wayland windows and the Flatpak socket permissions. It is the DMT-selected phase and uses no `QT_STYLE_OVERRIDE` for any Qt case. For all three Qt variants it selects the KDE platform theme (`QT_QPA_PLATFORMTHEME=kde`, plus `QT_QUICK_CONTROLS_STYLE=org.kde.desktop` for Quick and Kirigami) against a private `kdeglobals` fixture: a copy of the current readable `kdeglobals` with only `[KDE] widgetStyle=DMT` added by `kwriteconfig6` in the copy, so the current palette is preserved and the host file is never edited. Native cases use the fixture as `XDG_CONFIG_HOME`; Flatpak Qt cases read it through a one-shot, read-only `xdg-config/kdeglobals` grant. It requires `kwriteconfig6`, the RPM plugin path for native Qt and the installed `org.kde.KStyle.DMT` extension for the Flatpaks. Expect `GdkWaylandDisplay` for GTK and `wayland · QStyle: dmt` for Qt. The style name identifies DMT. The RPM and bundle build paths establish which SHA was tested. Save the build and smoke logs with that SHA. On a fresh SSH connection, restore `scratch` and the relevant environment variables, including `QT_PLUGIN_PATH` for native Qt and `FLATPAK_USER_DIR` for the isolated bundles. The style name alone does not prove which file was loaded: confirm the path instead — check the app files contain no `dmt6.so`, then run with `--env=QT_DEBUG_PLUGINS=1` and record the `dmt6.so` path Qt reports (it should be under the runtime extension mount, not `/app`), or inspect the process `/proc/<pid>/maps`. Removing the extension must return the baseline style. For manual Quick and Kirigami comparisons, record the default `Controls:` style before using the same launch settings as the smoke script.

| Toolkit | Native command | Flatpak app ID |
| --- | --- | --- |
| GTK 4 | `dmt-gallery-gtk` | `io.github.Neikon.DMT.Gallery.Flatpak.Gtk4` |
| GTK 4 + libadwaita | `dmt-gallery-gtk --adwaita` | `io.github.Neikon.DMT.Gallery.Flatpak.Adwaita` |
| Qt Widgets | `dmt-gallery-widgets` | `io.github.Neikon.DMT.Gallery.Flatpak.Widgets` |
| Qt Quick | `dmt-gallery-quick` | `io.github.Neikon.DMT.Gallery.Flatpak.Quick` |
| Qt Quick + Kirigami | `dmt-gallery-quick --kirigami` | `io.github.Neikon.DMT.Gallery.Flatpak.Kirigami` |

## Compare the appearance and behavior

Repeat the relevant interactions in **both installation types for every toolkit**. Mark a case as not applicable when the gallery uses a different type of UI surface.

1. **Color and controls.** Inspect the window and header, form fields, focused and disabled controls, selected rows, and scrollbars. Switch between Overview and History. Use Tab or Shift+Tab to check visible focus. For palette changes, test with different wallpaper colors and compare the selected mode and the resulting colors after reopening each app.
2. **Transparency and Veil.** Put a detailed wallpaper or another window behind the gallery. Compare content, header and popup opacity, then try the Options menu, accent dropdown, Pinned tooltip and Save workspace dialog. Check the blur bounds, whether the control that opened a popup remains sharp, and rapid tooltip transitions. Record whether the surface is a separate Wayland popup or window, or an overlay drawn inside the app. KWin sees different surfaces in those cases.
3. **Settings changes.** Exercise Apply, Cancel and reverting the setting in DMT Settings. Where the application needs a restart, repeat the comparison after reopening it. Also confirm settings and files for unrelated apps are unaffected.

## Distinguish sandbox defaults from DMT integration

- First launch the Flatpaks with their default sandbox, before installing the style extension and without any style selection. Note the style, palette and GTK CSS actually available there. Then install the branch-matched `org.kde.KStyle.DMT` extension from the same revision and opt into the test style with `flatpak run --env=QT_STYLE_OVERRIDE=DMT APP_ID`. The galleries contain no bundled plugin, so a `QStyle: dmt` result here is consistent with the extension being loaded — confirm the actual `dmt6.so` path with `QT_DEBUG_PLUGINS=1` or `/proc/<pid>/maps` as above, since the style name alone does not show where the plugin came from. Compare it with the same DMT revision natively. Avoid loading the system's Qt plugin into a different Flatpak runtime.
- For Qt settings, prefer the read-only one-shot grant `flatpak run --filesystem=xdg-config/dmtrc:ro APP_ID` so the sandbox reads the host `dmtrc` without copying or editing per-app config; verify the mount with `cat "$XDG_CONFIG_HOME/dmtrc"` and `/proc/self/mountinfo` inside the sandbox. This grant exposes only `dmtrc`, not `kdeglobals`, so it is not equivalent palette configuration.
- For GTK 4 and libadwaita, prefer the read-only one-shot grant documented in the [Flatpak guide](flatpak.md#gtk-4-and-libadwaita): `gtk.css`, `colors.css` and (when the generated `gtk.css` imports it) `kde_window_geometry.css` under `xdg-config/gtk-4.0`, each `:ro`, plus `settings.ini` for plain GTK 4 in dark mode. Verify the mounts are read-only in `/proc/self/mountinfo` inside the sandbox and that the entry colors match the native run. Entry colors alone do not prove the window base: in the dark gallery test, CSS-only plain GTK 4 matched the native entry colors but rendered a light window background around dark controls, while adding `settings.ini` fixed it. libadwaita matched natively with CSS only in both light and dark, so check `Adw.StyleManager` and do not grant `settings.ini` there. Relaunch without the flags to confirm the sandbox baseline returns, and check `flatpak override --user --show APP_ID` is empty when no persistent override was intended.
- For the light comparison, record the VM’s current color scheme and back up `~/.config/kdeglobals`, `~/.config/dmtrc` and the files under `~/.config/gtk-4.0/` with a `sha256sum` manifest. Switch to a light DMT scheme in the VM’s Plasma session, for example with `QT_QPA_PLATFORM=wayland plasma-apply-colorscheme DMTLightMaterial`. Verify the native probe reports `gtk-interface-color-scheme=LIGHT` and `Adw.StyleManager` light before probing baseline, CSS-only and CSS-plus-`settings.ini` runs and capturing Options menus. The portal's raw `color-scheme` read 2 (light) in the light session and 1 (dark) in the dark session, but confirm with the GTK/Adw probes rather than the portal alone. Reapply the recorded scheme and check the files against the manifest. Restore any differences from the backup and verify again. Only fall back to a controlled **copy** in the gallery's own `~/.var/app/APP_ID/config` when the grant cannot be used: Qt may need `dmtrc` and `kdeglobals`, and a CSS copy can change controls while leaving a different base theme. Back up existing files, check imports, and restore them after the test. Keep host directory access and X11 sockets out of the test.
- Record the commit, app ID, native or Flatpak installation, toolkit/runtime and style, baseline or copied configuration, reproduction steps and result. For visual regressions capture matching screenshots or a short clip. Mark blocked or skipped checks by cell and explain the blocker.

For a suspected regression in a specific application such as Dolphin, Konsole or Zen, repeat the reported workflow in that application after the gallery checks.

## Capture and interact with the VM desktop

Drive one gallery at a time through the active Wayland session. Coordinate with anyone else using the desktop before sending input. Use `ydotool` inside the VM for input and Spectacle over SSH for captures. A second SPICE connection can disconnect the existing Virt-Manager viewer.

### Start the virtual pointer

Run the following inside the SSH session, with the Wayland environment and `scratch` directory from above. The desktop user needs write access to `/dev/uinput`. If that check fails, use the VM console or report the input test as blocked.

```bash
test -w /dev/uinput || exit 1
export YDOTOOL_SOCKET="$XDG_RUNTIME_DIR/dmt-ydotool-check.sock"
systemd-run --user --unit=dmt-ydotool-check ydotoold \
    --socket-path="$YDOTOOL_SOCKET" --socket-perm=0600
for ((i = 0; i < 20; i++)); do
    test -S "$YDOTOOL_SOCKET" && break
    sleep 0.1
done
test -S "$YDOTOOL_SOCKET" || exit 1
sed -n '/Name="ydotoold virtual device"/,+4p' /proc/bus/input/devices
```

In the output, find the `eventN` entry on the virtual device's `Handlers=` line. If the socket is ready but the device is missing, wait a second and rerun `sed` so KWin has time to register it. Set `device` below to the reported entry. It can change each time the daemon starts. If more than one device appears, identify the one created by this daemon before proceeding.

```bash
device=event6  # Replace with the eventN from this run.
object="/org/kde/KWin/InputDevice/$device"
interface=org.kde.KWin.InputDevice
busctl --user get-property org.kde.KWin "$object" "$interface" name
```

Continue only if the name is `ydotoold virtual device`. Save its previous settings and select the flat profile at speed zero. This applies only to the virtual device.

```bash
speed=$(busctl --user get-property org.kde.KWin "$object" "$interface" pointerAcceleration)
adaptive=$(busctl --user get-property org.kde.KWin "$object" "$interface" pointerAccelerationProfileAdaptive)
busctl --user set-property org.kde.KWin "$object" "$interface" pointerAccelerationProfileFlat b true
busctl --user set-property org.kde.KWin "$object" "$interface" pointerAcceleration d 0
```

### Aim, click and drag

On the VM's single 1280×800 display at scale 1, flat relative moves at speed zero matched screenshot pixels. KWin's default adaptive profile made the same move travel too far, and `ydotool mousemove --absolute` did not reach the requested coordinate on this setup. Use `kscreen-doctor -o` to check geometry and scale if the setup has changed.

Move into the top-left corner to establish a known origin. Then move by the target's pixel coordinates from a fresh screenshot. The loop below covers this VM's resolution. Verify the pointer tip with Spectacle's `-p` option before sending a click.

```bash
spectacle -b -n -f -p -o "$scratch/layout.png"
# Choose x and y from layout.png. These are example coordinates.
x=710
y=140
for ((i = 0; i < 16; i++)); do
    ydotool mousemove -x -120 -y -120
done
ydotool mousemove -x "$x" -y "$y"
sleep 0.3
spectacle -b -n -f -p -o "$scratch/before.png"
```

Copy the capture to the host with `scp -P 2223 neikon@127.0.0.1:/absolute/path/to/before.png .` and inspect it at its original size. If the pointer is off target, correct its position using relative deltas and capture again. For a verified target, `ydotool click 0xC0` sends a left click. Capture the result to confirm that the intended control responded.

To test window dragging, open Qt Widgets with DMT and set `WindowDragMode=WD_FULL` in the `[Style]` section of a private `dmtrc`. Launch with `XDG_CONFIG_HOME` pointing to that test config directory. Aim at an empty section of the **toolbar**, below the menu bar and away from buttons. Drag in two steps to cross Qt's drag threshold before measuring the actual window movement.

```bash
(
    trap 'ydotool click 0x80' EXIT
    ydotool click 0x40
    sleep 0.2
    ydotool mousemove -x 25 -y 12
    sleep 0.2
    ydotool mousemove -x 125 -y 68
    sleep 0.2
)
sleep 0.3
spectacle -b -n -f -p -o "$scratch/after.png"
```

Compare the window edges in both captures. A click test can use the **Options** button in the gallery and check that its menu opens. Recalculate coordinates after dragging. If click or drag still misses after calibration, use the VM console. A successful `ydotool` exit only confirms that it sent input.

This sequence was verified on Bazzite with Plasma Wayland and the native Qt Widgets gallery. The toolbar drag moved the window, and a separate calibrated click opened **Options**. Virt-Manager recorded no new viewer disconnect during the test.

Restore the virtual device settings and stop the transient daemon when done. Remove its dedicated test socket after the service stops so the next run can use the socket check to detect readiness.

```bash
busctl --user set-property org.kde.KWin "$object" "$interface" pointerAcceleration d "${speed#d }"
if [ "$adaptive" = 'b true' ]; then
    busctl --user set-property org.kde.KWin "$object" "$interface" pointerAccelerationProfileAdaptive b true
fi
systemctl --user stop dmt-ydotool-check && rm -f -- "$YDOTOOL_SOCKET"
```

## Pitfalls from live VM checks

- **Discover `eventN` every run.** The `ydotoold virtual device` handler changes between daemon starts (observed `event6` → `event5`). Always read it from `/proc/bus/input/devices` after starting the daemon; never reuse a previous session's value.
- **Verify captures changed.** Compare `md5sum` of each capture against the previous one before claiming an interaction worked; identical hashes mean the desktop did not change.
- **Preserve evidence before deleting `scratch`.** Copy captures and logs to a SHA-named evidence directory outside `$scratch` before `git worktree remove` / `rm -rf "$scratch"`; the scratch directory is ephemeral.
- **Kill test processes by PID, not `pkill -f`.** `pkill -f` matches its own remote `bash -c` line when the pattern appears in the command, killing the cleanup itself. Use `pgrep -x <name>` (exact name) or list PIDs and `kill` them individually. Note `pgrep -x` cannot match process names longer than 15 characters (for example `dmt-gallery-widgets`); use `pgrep -f` or `ps` for those.
- **Do not rely on Alt+Tab / Meta+Tab or `wmctrl` to activate windows.** Key-switching via `ydotool key` and `wmctrl` (native Wayland windows are not in the X window list) did not raise windows in this setup. Open the target window **after** the background windows so it starts on top, or record the interaction as blocked.
- **Check daemon state at the start.** `dmt-ydotool-check` may still be running from a previous session (`systemd-run` reports “already loaded”); check `systemctl --user is-active dmt-ydotool-check` before starting it, and stop it at the end of every run.
