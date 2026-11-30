# Orbiter Qt Launcher

Choose an installed Orbiter runtime and launch a scenario from the same Qt Launchpad window. Switching runtimes loads that installation’s scenarios, saves, and flight settings. When the flight ends, the window returns to the scenario browser.

Each Orbiter runtime keeps its own launcher. Install this launcher alongside an existing runtime to browse flights across installations. You can fly stock scenarios right away and add spacecraft later.

## Install the Linux launcher

Download the `.deb` for **Ubuntu 26.04 LTS, x86-64 (amd64)** from the [launcher releases](https://github.com/dcajacob/orbiter-qt-launcher/releases). In the folder where you saved it, run the following command for version 0.1.0. APT installs the required Qt libraries and add-on tools.

```sh
sudo apt install ./orbiter-qt-launcher_0.1.0_amd64.deb
```

Open **Orbiter Qt Launcher** from your applications menu, or run `orbiter-qt-launcher` in a terminal. Install an Orbiter runtime separately if you do not already have one.

On Linux, **Flight settings → Video → Anti-aliasing** sets the sample count for
the selected flight configuration. The MSAA-capable runtimes default to 4×.
Choose Off (1×), 2×, 4× or 8×. The setting takes effect at the next flight.

## Choose a runtime

1. Use the **Runtime** dropdown to pick **OpenGL**, **Vulkan**, or **D3D9** (D3D9/DXVK on Linux). The dropdown shows one entry per installed renderer. On Windows it can also show **Classic Windows**.
2. If yours is missing, choose **Setup → Add runtime folder…** and select the Orbiter installation directory. If you have several installations with the same renderer, choose **Setup → Open simulator profile…** and select the profile for the one you want, such as `Launchpad profile.json`. Use **Setup → Refresh runtimes** after installing another runtime.
3. Open **Scenarios**, select a flight, and click **Launch Orbiter**. Switching runtimes changes the scenarios and saves you see.

The launcher discovers native installations through their profile files and Classic Windows through `Orbiter.exe`. You can also set `ORBITER_RUNTIME_PATH` to a list of install locations separated by your platform’s path separator.

```sh
orbiter-qt-launcher --list
orbiter-qt-launcher --search "/path/to/Orbiter" --list
orbiter-qt-launcher --add-location "/path/to/Orbiter"
```

## Install an add-on later

Return to **Add-ons** in the same window, select a spacecraft, and check the destination shown in the tab. Prebuilt packages work with specific engines. To add one to an existing runtime, choose a matching installation that your account can write to. You can use the package without compiling it or adding it to your other runtimes.

| What you want to fly | What to get | What to select in Add-ons |
| --- | --- | --- |
| Apollo 11 | The separately distributed NASSP 9 preview `.pyz` and its matching unified OpenGL runtime | **Project Apollo (NASSP)** → **Install NASSP** |
| Gemini VIII | Launchpad can download the pinned Gemini release, or you can supply the archive | **Gemini VIII** |
| Friendship 7 | The unpacked Project Mercury X native OpenGL preview folder | **Project Mercury X** |
| Crew Dragon, Falcon 9, Falcon Heavy, or Starship | Run the matching [SpaceX Linux installer](https://github.com/dcajacob/orbiter-spacex-linux-installer/releases/tag/v2026.11.27.2) and use its installed player folder as the package source | Select the spacecraft you want. The same source folder serves all four. |

For Gemini, Mercury, and the SpaceX spacecraft, click **Install** for the selected add-on if the engine matches. Otherwise, the tab offers **Install … with OpenGL runtime** or **Use compatible OpenGL runtime**. For NASSP, select its matching OpenGL installation first. After installation, click the mission's **Launch** button in **Add-ons**, or browse its flights under **Scenarios**.

For folder-based packages, **Verify or repair** checks the installed files. If one is missing and Launchpad needs the source, choose the original unpacked package folder when prompted. Launchpad resumes the repair and remembers the folder after success.

## Add Project Apollo (NASSP) to an existing Orbiter installation

Select your runtime, open **Add-ons**, and choose **Project Apollo (NASSP)**. The NASSP 9 preview supports the matching unified Ubuntu 26.04 x86-64 OpenGL installation. Launchpad shows the destination folder and checks the runtime before installing. You can keep Vulkan or D3D9/DXVK installed alongside it.

1. Put `NASSP-9-linux-x86_64-ubuntu26.04.pyz` in Downloads, or use **Choose package…** to pick it from another folder. Distributors can also place it in the `orbiter/addons` directory under an XDG data directory. This preview package is distributed separately and currently has no public GitHub release.
2. Click **Install NASSP**. Launchpad uses Python 3.12 or later to verify and install the package, preserving existing files and saves. A mismatch or a conflicting file is reported in the tab.
3. Click **Launch Apollo 11 — Lunar orbit** to fly immediately, or open **Scenarios** and choose another Apollo save. To use the optional Apollo instruments, enable **ApolloRTCCMFD** and **ProjectApolloMFD** under **Flight settings… → Modules** and click **Save**.

If Apollo is already present, **Verify or repair NASSP** checks the package and restores missing files. The same tab is available in both launchers built from this project.

## Add Gemini VIII and fly the Agena docking scenario

1. Open **Add-ons → Gemini VIII**. If the selected installation has the Gemini-compatible OpenGL engine, click **Install Gemini VIII**. If you have another engine (including the NASSP OpenGL build), click **Install Gemini with OpenGL runtime**. Launchpad installs the release in a separate user-owned folder and selects it as **OpenGL**. Your other installations keep their settings and saves.
2. Launchpad downloads and verifies the 3.7 GB release. For an offline install, use **Choose package…** and select the combined `Gemini-VIII-Linux-OpenGL-x86_64.tar.zst`, or select `.tar.zst.part01` with `.part02` in the same folder. Launchpad also checks Downloads and the XDG `orbiter/addons` directories for these files. Installation uses Python 3.11 or later and `zstd`. The release was tested on Ubuntu 26.04 x86-64 with OpenGL.
3. Click **Launch Gemini VIII — Docking** to open the docked Gemini–Agena scenario. For another point in the flight, open **Scenarios → Gemini VIII - Native Flight** and choose from 23 saves. **Earth 1962 → Gemini VIII** starts on the pad.

**Verify or repair Gemini VIII** checks installed add-on files and restores missing ones. If you already unpacked the release elsewhere, choose its `orbiter-profile.json` under **Setup → Open simulator profile…**. The same menu lets you switch back to a particular OpenGL installation. [Gemini VIII release and downloads](https://github.com/dcajacob/gemini4orbiter/releases/tag/gemini-viii-linux-opengl-20261123)

## Add Project Mercury X and launch Friendship 7

1. Open **Add-ons → Project Mercury X**. This preview uses the November 21 native Linux x86-64 OpenGL player package. If prompted, click **Choose package folder…** and select the unpacked folder containing `orbiter-profile.json`, `engine` and `resources`. Launchpad also looks for `ProjectMercuryX-native-linux-opengl-x86_64` in Downloads and in your XDG `orbiter/addons` directories. The native package is distributed separately and currently has no public binary release. [Project Mercury X native packaging](https://github.com/dcajacob/ProjectMercuryX/tree/HEAD/Native)
2. Click **Install Project Mercury X** to add the spacecraft, launch sites and scenarios to the selected compatible engine. With another engine, click **Install Mercury with OpenGL runtime** to create and select a separate OpenGL installation. Launchpad checks the package and preserves existing flights and settings.
3. Click **Launch Friendship 7** to start John Glenn’s Mercury-Atlas 6 scenario at Cape Canaveral. Open **Scenarios → Mercury - Native Linux Saves** for 15 checkpoints from ascent through splashdown. **Verify or repair Project Mercury X** restores missing add-on files from the package folder.

## Add Crew Dragon and launch Demo-2 at the ISS

1. Open **Add-ons → Crew Dragon**. Launchpad uses the native Ubuntu 26.04 x86-64 OpenGL player files. It checks the local add-on cache and `~/Games/Orbiter-SpaceX`. If your SpaceX installation lives elsewhere, click **Choose package folder…** and select the installed folder containing `orbiter-profile.json`, `engine`, and `resources`. The catalog matches the player built by the 2026.11.27.2 installer. [Download the matching SpaceX Linux installer](https://github.com/dcajacob/orbiter-spacex-linux-installer/releases/tag/v2026.11.27.2)
2. Click **Install Crew Dragon** if the selected OpenGL engine is compatible. Otherwise click **Install Crew Dragon with OpenGL runtime**. This creates a separate OpenGL installation with the Dragon capsule, ISS, recovery vessels, Cape scenery, and CrewDragonMFD. An existing installation keeps its settings. You can enable **CrewDragonMFD** under **Flight settings… → Modules**.
3. Click **Launch Demo-2 — Docked at ISS**. For Inspiration4, pad-abort recovery, splashdown, or Polaris EVA, open **Scenarios → SpaceX Verified Flights → Crew Dragon**.

The standalone install includes seven verified checkpoints, a showcase flight, and 15 original scenarios. Five additional pad scenarios use Falcon 9 or Falcon Heavy and are available in the full SpaceX profile. **Verify or repair Crew Dragon** restores missing files from the local package.

## Add Falcon 9 and fly the OG2 mission

1. Select your runtime and open **Add-ons → Falcon 9**. Launchpad looks for the matching Ubuntu 26.04 x86-64 OpenGL package in the local add-on cache or in `~/Games/Orbiter-SpaceX`. If you installed the SpaceX player elsewhere, use **Choose package folder…** and select the folder containing `orbiter-profile.json`, `engine`, and `resources`. [SpaceX Linux installer v2026.11.27.2](https://github.com/dcajacob/orbiter-spacex-linux-installer/releases/tag/v2026.11.27.2)
2. Click **Install Falcon 9** to add it to the selected compatible OpenGL installation, including one set up for Crew Dragon. With a different engine, **Install Falcon 9 with OpenGL runtime** creates and selects a separate installation. Falcon 9 includes its launch sites, vessels and payloads. Crew Dragon and the other spacecraft stay optional.
3. Click **Launch Falcon 9 — OG2 parking orbit**. The first stage has landed and the upper stage carries eleven satellites. With Falcon 9 in focus, press **J** once per satellite to deploy it. For liftoff, choose **Scenarios → Falcon9 for Orbiter2016 → OG2 launch(SLC40 LZ1 flyback)**.

**Verify or repair Falcon 9** checks the installed files and restores missing ones from the package folder. Your personal flights and settings are preserved.

## Add Falcon Heavy and launch the Roadster

1. Select a runtime and open **Add-ons → Falcon Heavy**. Launchpad finds the matching native Ubuntu 26.04 x86-64 OpenGL package in the local add-on cache or at `~/Games/Orbiter-SpaceX`. If your SpaceX installation lives elsewhere, click **Choose package folder…** and select its folder containing `orbiter-profile.json`. [SpaceX Linux installer v2026.11.27.2](https://github.com/dcajacob/orbiter-spacex-linux-installer/releases/tag/v2026.11.27.2)
2. Click **Install Falcon Heavy** to add it to the selected compatible runtime. Falcon Heavy includes the Roadster and can share an installation with Falcon 9 or Crew Dragon. If the selected engine is incompatible, click **Install Falcon Heavy with OpenGL runtime** to set up a separate OpenGL installation.
3. Click **Launch Falcon Heavy — Roadster**. The flight opens at LC-39A with the Roadster attached. Press **V** to start the ascent autopilot. To resume after core separation, in parking orbit, or after Roadster deployment, open **Scenarios → SpaceX Verified Flights → Falcon Heavy**.

**Verify or repair Falcon Heavy** restores missing package files and preserves personal flights and settings.

## Add Starship and fly from Boca Chica

1. Select a runtime and open **Add-ons → Starship**. Launchpad looks in the local add-on cache and in `~/Games/Orbiter-SpaceX` for the matching Ubuntu 26.04 x86-64 OpenGL package. If your SpaceX installation lives elsewhere, click **Choose package folder…** and select the folder containing `orbiter-profile.json`. [SpaceX Linux installer v2026.11.27.2](https://github.com/dcajacob/orbiter-spacex-linux-installer/releases/tag/v2026.11.27.2)
2. Click **Install Starship** to add the vessels, pad, tower and Boca Chica terrain to the selected compatible runtime. With another engine, click **Install Starship with OpenGL runtime** to create and select a separate installation. Falcon 9, Falcon Heavy and Crew Dragon are optional.
3. Click **Launch Starship — Boca Chica** to open Flight Test 1 with Starship on the tower. Press **V** to start the ascent autopilot. For the hop touchdown, booster recovery or tanker docking, open **Scenarios → SpaceX Verified Flights → Starship**.

**Verify or repair Starship** checks the installed files and restores missing ones from the package folder. Your personal flights and settings are preserved.

## Build and install

Use CMake 3.19 or newer, a C++17 compiler and Qt 6.4 or newer with Widgets. The tests also use Qt Test. On Linux, install a C compiler and the Wayland and X11 development dependencies for GLFW. CMake downloads the pinned GLFW source for joystick support. For an offline build, pass `-DORBITER_GLFW_ARCHIVE=/path/to/glfw.tar.gz` at configure time. Installed Linux profiles can use Python 3 to prepare personal settings and saves.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix "$HOME/.local"
```

Use a native Qt kit for the target platform. If CMake cannot locate Qt, pass `-DCMAKE_PREFIX_PATH=/path/to/Qt/kit`. On Linux, the default install includes a desktop entry and icon. Ensure the install prefix’s `bin` directory is on your desktop session’s executable search path.

To create a Linux release package, build on the target Ubuntu version with `dpkg-dev` installed, then run `(cd build && cpack -G DEB)`. CPack includes the unified launcher, desktop entry, icon, README and licenses, and records the binary's shared-library dependencies.

## Runtime packages

The same source builds `orbiter-launchpad` for runtime distributors. Stage it separately with the following command, then start it with `--profile <path>` to open that installation. The unified launcher remembers its runtime choice independently.

```sh
cmake --install build --config Release --component RuntimeLaunchpad --prefix /path/to/runtime-staging
```

The Qt interface, stock artwork, scenario help and selected runtime configuration and joystick sources come from the [Orbiter Launchpad at db2a1f78](https://github.com/dcajacob/orbiter-cross-platform/tree/db2a1f78d4d5c174949476b38491527a64e25341). The files under `vendor/orbiter` retain their upstream directory layout. See the [MIT license](https://github.com/dcajacob/orbiter-qt-launcher/blob/main/LICENSE) and [Orbiter credits](https://github.com/dcajacob/orbiter-qt-launcher/blob/main/resources/credit.htm).
