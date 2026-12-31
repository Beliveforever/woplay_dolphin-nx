# WoPlay Dolphin 1.0.8 for Nintendo Switch

[Download the Switch build dependencies for Dolphin 1.0.8](./dolphin-1.0.8-dependencies.zip?raw=true)

SHA-256 `9798001c99aba58b40df03be6807a14a1886c33bb5c9fd1dd2e727a4de32a34a`

Extract this archive in an empty directory. It includes the subset of WoPlay SDK sources and assets used by this core, the Mesa patch, and the dependency setup script. The commands below run from that directory.

The core source is at https://github.com/Beliveforever/woplay_dolphin-nx/tree/09cd5b34af2893f7f94515b94f4c33c4f6477bcc .
This supplement contains the shared host sources used by Dolphin, with CMake targets narrowed to the single-screen Vulkan configuration, and the driver delta against the public Mesa fork. Upstream dependencies keep their own licenses. The runtime uses the WoPlay SDK at revision 75b7540d0e41596498bfb8f76038d1d579029c2a with the workspace edits in this snapshot.

Use devkitPro's Switch toolchain, CMake, Ninja, Python with Pillow, and the dependencies documented by the two projects. From this directory, run the following in a shell with DEVKITPRO and DEVKITA64 set.

```sh
bash dependencies.sh
git clone https://github.com/beiklive/mesa-switch.git
git -C mesa-switch checkout --detach d664d53e1c1a8994080a9cb9b37216a06e8ecdb4
git -C mesa-switch apply ../mesa-switch.patch
(cd mesa-switch && ALLOW_DIRTY=1 bash build-unified.sh)
mesa="$PWD/mesa-switch/dist/mesa-26.3.1-switch-unified-horizon-sdk.zip"
mkdir mesa-sdk
bsdtar -xf "$mesa" -C mesa-sdk
cmake -G Ninja -S GBAStationEX/tools/cores/native -B GBAStationEX/build/native-vulkan-switch -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" -DWOPLAY_MESA="$PWD/mesa-sdk/opt/devkitpro/portlibs/switch"
cmake --build GBAStationEX/build/native-vulkan-switch --target woplay_nx_module woplay_vulkan_menu_bundle
git clone https://github.com/Beliveforever/woplay_dolphin-nx.git
git -C woplay_dolphin-nx checkout --detach 09cd5b34af2893f7f94515b94f4c33c4f6477bcc
git -C woplay_dolphin-nx submodule update --init --recursive
bash woplay_dolphin-nx/Tools/Switch/build.sh "$mesa"
python GBAStationEX/woplay-sdk/tools/cores/native/package.py "$PWD/woplay_dolphin-nx" switch woplay_dolphin-nx/build-switch/Binaries/dolphin.nro dolphin-1.0.8-switch.zip
```

[Switch dependencies for Dolphin 1.0.7](./dolphin-1.0.7-dependencies.zip?raw=true)
