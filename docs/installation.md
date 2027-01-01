# Installation

## Install from a package

Download the RPM for Fedora 45 (x86_64) or the DEB for Debian 13 (amd64) from [GitHub Releases](https://github.com/Neikon/DMT/releases). Development prereleases include the Fedora RPM and the Flatpak bundles from the versioned snapshot of the merged PR. Stable releases, published manually as `vYY.MM.DD.minor`, also include the Debian DEB and a COPR build. GitHub packages include `SHA256SUMS`.

- Fedora desktop. Run `sudo dnf install ./dmt-*.rpm`.
- Debian desktop. Run `sudo apt install ./dmt_*.deb`.
- Bazzite. Run `sudo rpm-ostree install ./dmt-*.rpm` in the Bazzite session and reboot into the new deployment.

### Fedora via COPR

On Fedora 45, DMT is also published to the `Neikon/dmt` COPR project, so `dnf` can install and upgrade it:

```bash
sudo dnf copr enable -y Neikon/dmt
sudo dnf install -y dmt
sudo dnf upgrade -y dmt
```

The `-y` flags accept automatically; without them, `dnf` asks `Is this ok [y/N]` the first time a COPR repo is enabled, which is expected and safe to answer `y` to.

The COPR build uses [`packaging/dmt.spec`](../packaging/dmt.spec) and runs the same CTest suites as CI. It is submitted only for published stable releases, after the GitHub release assets have been uploaded; merged-PR prereleases do not submit to COPR. The GitHub release RPM remains published as a fallback (and for direct `rpm-ostree` installs). On Bazzite, installing from an enabled COPR repo with `rpm-ostree` has not been verified yet; use the direct `rpm-ostree install ./dmt-*.rpm` flow above until it is.

If you already installed DMT from source, [uninstall that copy](#restore-and-uninstall) first so Plasma loads the packaged plugins.

## Build from source

Build with Qt 6 and KDE Frameworks development headers compatible with the target Plasma installation. On an immutable system such as Bazzite, run the installer in a Distrobox that shares the desktop user's home. Use a Fedora image matching the Bazzite release. The other prerequisites are a C++20 compiler, CMake, Extra CMake Modules, and the development packages for Qt Base, Qt Declarative, KDecoration and the KDE Frameworks listed in [CMakeLists.txt](../CMakeLists.txt).

```bash
git clone --branch DMT-main https://github.com/Neikon/DMT.git DMT
cd DMT
./install.sh
```

The installer builds and installs DMT under `~/.local/opt/dmt` and registers its assets for the current Plasma user. Set `DMT_BUILD_DIR` to reuse an out-of-tree build directory and `DMT_BUILD_JOBS` to change the build parallelism.

## Restore and uninstall

Choose another **Global Theme** and restore your desktop effects. If you enabled DMT's GTK palette, turn it off in **DMT Settings → General** before removing DMT.

- **Source installation.** Run `./uninstall.sh` from the DMT checkout.
- **Fedora or Debian package.** Remove `dmt` with your package manager, then sign out and back in.
- **Bazzite package.** Run `sudo rpm-ostree uninstall dmt` in Bazzite and reboot.

After removing a source installation, sign out and back in to unload the Qt plugins. DMT keeps its settings in `~/.config/dmtrc`.

If you built the old **Floating Titlebar** effect manually, disable it in **Desktop Effects** and use that build's uninstall procedure to remove its plugin. Sign out and back in to unload it. DMT now uses the standard titlebar decoration.
