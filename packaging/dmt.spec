# dmt.spec — COPR package for DMT (Fedora).
#
# Source: a tarball named dmt-<version>.tar.gz produced by CI from the
# merged commit (see .github/workflows/dmt-release.yml, copr job).
# Keep Version in sync with the VERSION file; the CI job fails if they
# drift. Build flags mirror ci/build-package.sh (Qt 6 only since #102).
%global _hardened_build 1

Name:           dmt
Version:        27.01.01.3
Release:        1%{?dist}
Summary:        Darkly Material Tokamak theme for KDE Plasma 6
License:        GPL-2.0-or-later
URL:            https://github.com/Neikon/DMT
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  gettext
BuildRequires:  extra-cmake-modules
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  kdecoration-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-kcolorscheme-devel
BuildRequires:  kf6-kconfig-devel
BuildRequires:  kf6-kguiaddons-devel
BuildRequires:  kf6-ki18n-devel
BuildRequires:  kf6-kiconthemes-devel
BuildRequires:  kf6-kwindowsystem-devel
BuildRequires:  kf6-kcmutils-devel
BuildRequires:  kf6-kirigami-devel
BuildRequires:  kf6-frameworkintegration-devel

Requires:       plasma-workspace
Recommends:     kde-gtk-config

%description
DMT is a KDE Plasma 6 theme and a maintained fork of Darkly. It brings
Tokamak-inspired surfaces and Material 3 palettes to Qt controls,
window decorations, and the Plasma panel.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DKDE_INSTALL_USE_QT_SYS_PATHS=ON \
    -DBUILD_QT6=ON \
    -DBUILD_TESTING=ON \
    -DWITH_DECORATIONS=ON
%cmake_build

%install
%cmake_install
install -Dm 0644 COPYING %{buildroot}%{_datadir}/licenses/%{name}/COPYING

%check
QT_QPA_PLATFORM=offscreen ctest --test-dir redhat-linux-build/kstyle6 --output-on-failure --no-tests=error
QT_QPA_PLATFORM=offscreen ctest --test-dir redhat-linux-build/colors/material --output-on-failure --no-tests=error

%files
%license %{_datadir}/licenses/%{name}/COPYING
%{_bindir}/dmt-settings6
%{_bindir}/dmt-material-colors
%{_datadir}/applications/io.github.Neikon.DMT.Settings.desktop
%{_datadir}/applications/dmtstyleconfig.desktop
%{_datadir}/applications/kcm_dmtdecoration.desktop
%{_datadir}/color-schemes/*.colors
%{_datadir}/kstyle/themes/dmt.themerc
%{_datadir}/kwin/effects/dmtmotion
%{_datadir}/plasma/desktoptheme/dmt
%{_datadir}/plasma/look-and-feel/io.github.Neikon.DMT.dark
%{_datadir}/plasma/look-and-feel/io.github.Neikon.DMT.light
%{_datadir}/dmt/variants/
%{_datadir}/icons/DMT-Tokamak\ Light
%{_datadir}/icons/DMT-Tokamak\ Dark
%{_datadir}/icons/hicolor/scalable/apps/dmt-settings.svgz
%{_sysconfdir}/xdg/autostart/dmt-material-colors.desktop
%{_libdir}/qt6/plugins/styles/dmt6.so
%{_libdir}/qt6/plugins/kstyle_config/
%{_libdir}/qt6/plugins/org.kde.kdecoration3/org.kde.dmt.so
%{_libdir}/qt6/plugins/org.kde.kdecoration3.kcm/
%{_libdir}/qt6/plugins/kf6/kirigami/platform/org.neikon.dmt.so
%{_libdir}/qt6/qml/org/neikon/dmt/
%{_libdir}/qt6/qml/org/kde/kirigami/styles/org.neikon.dmt/
%{_libdir}/cmake/Darkly/
%{_datadir}/locale/*/LC_MESSAGES/darkly_style_config.mo
%{_datadir}/locale/*/LC_MESSAGES/darkly_kwin_deco.mo
%{_datadir}/licenses/%{name}/material-color-utilities.LICENSE

%changelog
* Wed Dec 30 2026 Neikon <1765319+Neikon@users.noreply.github.com> - 0.1.0-1
- Restart versioning as the DMT fork (previously 0.6.2).
- Initial COPR package.
