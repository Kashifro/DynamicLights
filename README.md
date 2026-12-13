# Dynamic Lights

A DynamicLights mod for Minecraft Bedrock on mcpelauncher.

## Usage

Copy `libdynlights.so` to the mcpelauncher mods directory.

## Build

Requires CMake, `xxd`, and the Android NDK.

```sh
NDK=/path/to/android-ndk
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=x86_64 \
  -DANDROID_PLATFORM=android-24 \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build --target mcpelauncherdynlights
```