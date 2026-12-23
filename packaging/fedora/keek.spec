%global app_id io.github._0xKa.keek

Name:           keek
Version:        1.7.0
Release:        1%{?dist}
Summary:        Instant file previews for KDE's Dolphin

License:        GPL-3.0-only
URL:            https://github.com/0xKa/keek
Source0:        %{url}/releases/download/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.25
BuildRequires:  desktop-file-utils
BuildRequires:  extra-cmake-modules
BuildRequires:  gcc-c++
BuildRequires:  kf6-rpm-macros
BuildRequires:  ninja-build
BuildRequires:  cmake(KF6Archive) >= 6.23
BuildRequires:  cmake(KF6Config) >= 6.23
BuildRequires:  cmake(KF6CoreAddons) >= 6.23
BuildRequires:  cmake(KF6KIO) >= 6.23
BuildRequires:  cmake(KF6SyntaxHighlighting) >= 6.23
BuildRequires:  cmake(KF6WindowSystem) >= 6.23
BuildRequires:  cmake(Qt6Core) >= 6.8
BuildRequires:  cmake(Qt6Multimedia)
BuildRequires:  cmake(Qt6Pdf)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(md4c)

BuildRequires:  dbus-daemon
BuildRequires:  diffutils
BuildRequires:  kf6-kirigami
BuildRequires:  procps-ng
BuildRequires:  qqc2-breeze-style
BuildRequires:  qt6-qtimageformats
BuildRequires:  qt6-qtsvg

Requires:       dbus-common
Requires:       dolphin
Requires:       hicolor-icon-theme
Requires:       kf6-kirigami%{?_isa}
Requires:       qqc2-breeze-style%{?_isa}
Requires:       qt6-qtmultimedia%{?_isa}
Requires:       qt6-qtpdf%{?_isa}
Requires:       qt6-qtsvg%{?_isa}
Requires:       systemd
Recommends:     kio-extras
Recommends:     qt6-qtimageformats%{?_isa}

%description
Keek is a quick file previewer for KDE's Dolphin file manager. Select a file,
press Space, and a popup shows its contents. It previews images, PDFs, text,
code, Markdown, tables, audio, video, archives and folders.

After installing, open Keek from the application menu to use Space for
previews in Dolphin.

%prep
%autosetup

%build
%cmake_kf6 -G Ninja -DBUILD_TESTING=ON -DCMAKE_SKIP_INSTALL_RPATH=ON
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_kf6_datadir}/applications/%{app_id}.desktop
%ctest -j1 --no-tests=error -R '^(renderers|listing|shortcut|controller|selection|search|markdown|table|zoom|cli)$'

%files
%license LICENSE
%doc CHANGELOG.md README.md
%{_kf6_bindir}/keek
%{_kf6_bindir}/keekd
%{_libexecdir}/keek-dolphin-shortcut
%{_kf6_datadir}/applications/%{app_id}.desktop
%{_kf6_datadir}/dbus-1/services/%{app_id}.service
%{_kf6_datadir}/icons/hicolor/scalable/apps/%{app_id}.svg
%{_kf6_datadir}/keek/
%{_kf6_datadir}/kio/servicemenus/keek.desktop

%changelog
* Wed Dec 23 2026 Reda Hilal - 1.7.0-1
- First package
