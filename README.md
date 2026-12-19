# Yet Another Magic Lamp (Plasma 6.6+)

<div align="center">
  <a href="https://youtu.be/i8tt4JLWGy8">
    <img src="https://github.com/user-attachments/assets/722d7e18-38ae-42f1-ae0c-9ba5e278e6c2" alt="Demo" />
  </a>
</div>

adapted to work without artifacts with refraction-provider [bb-dx-plus](https://github.com/slynobody/kwin-effects-better-blur-dx-plus)

## Yet Another Magic Lamp (Plasma 6.8 = tested target. 6.6 & 6.7 should still work, no longer tested)
- window minimization effect for KWin (when window is minimized, it'll get sucked down into the dock/panel
- smoother, more „curvy“ animation
- [bb-dx-plus](https://github.com/slynobody/kwin-effects-better-blur-dx-plus)-api-support
- multi-monitor support — correctly identifying the target panel when minimizing, regardless of which screen the window is on or how panels are distributed across displays.
- loads of configuration options

### Features

- **Presets** — ten ready-made looks (Classic, Genie, Soft, Fast, Springy, Jelly, Ghost, Silk, Whirlwind, Smoke) or your own custom combination
- **Animation options** — shape curve, motion profile, spring on restore, fade, neck wave, neck curve, and separate durations for bump, stretch and squash
- **Settings page** — every option comes with a description; English, German, Russian and Ukrainian, switchable on the page
- **Multi-monitor aware** — finds the right panel across screens; with no visible panel (e.g. auto-hidden), windows minimize to the bottom center of the screen

### Installation

#### Quick install

Clone the repository and run the install script — it will check and install all required dependencies automatically, then build and install the effect.

```yaml
git clone https://github.com/slynobody/kwin-effects-yet-another-magic-lamp-rld-dx-plus.git
cd kwin-effects-yet-another-magic-lamp-rld-dx-plus
chmod +x ./install.sh
./install.sh
```

Supports Arch Linux, Debian, Fedora, openSUSE Tumbleweed and NixOS (user-level install into the nix profile), as well as most distributions based on these.

Alternatively, download `auto_install_yet-another-magic-lamp.sh` from the [latest release](https://github.com/koryboc/kwin-effects-yet-another-magic-lamp-reloaded/releases/latest) and run it — it clones the repository and runs `install.sh` for you.

> **Note:** The install script always tracks the dependencies of the latest supported Plasma version. On older Plasma versions it may install packages that are not strictly needed, and future changes could break the build there.

| Plasma | Dependency differences |
|--------|------------------------|
| 6.6    | Vulkan headers are installed but not needed |
| 6.7    | None — Vulkan headers are required from this version on |
| 6.8    | None |

#### Build from source

You will need the following dependencies to build this effect:
* CMake
* any C++20 enabled compiler
* Qt 6: Core, DBus, Gui, Widgets
* KWin (Plasma 6.6 or later)
* KDE Frameworks 6:
    - Config
    - ConfigWidgets
    - CoreAddons
    - Extra CMake Modules
    - KCMUtils
    - WindowSystem
* libdrm
* Vulkan headers

On Arch Linux → Manjaro, EndeavourOS, Garuda Linux, CachyOS

```yaml
sudo pacman -S \
    base-devel \
    cmake \
    extra-cmake-modules \
    kwin \
    kconfig \
    kconfigwidgets \
    kcmutils \
    kcoreaddons \
    kwindowsystem \
    qt6-base \
    libdrm \
    vulkan-headers
```

On Fedora → Kinoite, Bazzite, Nobara

```yaml
sudo dnf install \
    cmake \
    extra-cmake-modules \
    kwin-devel \
    kf6-kconfig-devel \
    kf6-kconfigwidgets-devel \
    kf6-kcmutils-devel \
    kf6-kcoreaddons-devel \
    kf6-kwindowsystem-devel \
    qt6-qtbase-devel \
    libdrm-devel \
    libepoxy-devel \
    vulkan-headers
```

On openSUSE Tumbleweed

```yaml
sudo zypper install \
    gcc-c++ \
    cmake \
    kf6-extra-cmake-modules \
    kwin6-devel \
    kf6-kconfig-devel \
    kf6-kconfigwidgets-devel \
    kf6-kcmutils-devel \
    kf6-kcoreaddons-devel \
    kf6-kwindowsystem-devel \
    qt6-base-devel \
    qt6-declarative-devel \
    libdrm-devel \
    libepoxy-devel \
    vulkan-headers
```

On Debian → Kubuntu, KDE neon, MX Linux, Nitrux

> **Note:** This effect requires KWin 6.6 or later. Building on Debian-based distributions may
> fail if the KWin version available in the repositories does not meet this requirement.

```yaml
sudo apt install \
    build-essential \
    cmake \
    extra-cmake-modules \
    kwin-dev \
    libkf6config-dev \
    libkf6configwidgets-dev \
    libkf6coreaddons-dev \
    libkf6kcmutils-dev \
    libkf6windowsystem-dev \
    qt6-base-dev \
    libdrm-dev \
    libvulkan-dev
```

After you installed all the required dependencies, you can build
the effect:

```yaml
git clone https://github.com/koryboc/kwin-effects-yet-another-magic-lamp-reloaded.git
cd kwin-effects-yet-another-magic-lamp-reloaded
mkdir build && cd build
cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr
make
sudo make install
```


#### Building the effect against older Plasma versions

This fork targets **Plasma 6.6 and later** exclusively. For older Plasma (5.x) releases, use the original repository by [zzag](https://github.com/zzag/kwin-effects-yet-another-magic-lamp), which provides dedicated branches per Plasma version.

**Step 1** — Clone the original repository:

```yaml
git clone https://github.com/zzag/kwin-effects-yet-another-magic-lamp.git
cd kwin-effects-yet-another-magic-lamp
```

**Step 2** — Check out the branch matching your Plasma version:

```yaml
git checkout Plasma/5.27
```

Replace `5.27` with your target version (e.g. `5.24`, `5.23`).


### Using the effect

Open **System Settings** and navigate to:

**Animations** → **Window minimize**

Select **"Yet Another Magic Lamp"** and click **Apply**. Click the configure button next to it to pick a preset or fine-tune the animation; changes apply immediately.


# Disclaimer
1. Use at your own risk!
2. This is for educational and research purposes only!
3. No responsibility taken for any local customizations of the git!
> 
<a href="https://artsandculture.google.com/experiment/viola-the-bird/nAEJVwNkp-FnrQ?cp=e30."><img src="https://images.pling.com/img/00/00/78/78/79/2160403/proxy-image1.jpeg"/></a>


### Contributing

Contributions are welcome. For suggestions or ideas, please open an issue. For code contributions, run `clang-format` before submitting a pull request. Translations into further languages are welcome as well — see `src/kcm/Presets.h`.
