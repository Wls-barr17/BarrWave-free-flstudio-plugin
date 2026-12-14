#!/usr/bin/env bash
# Builds BarrWave on Linux (Ubuntu/Debian). Run:  bash build-linux.sh
set -e
cd "$(dirname "$0")"

if command -v apt-get >/dev/null; then
  sudo apt-get install -y cmake ninja-build g++ git libasound2-dev libx11-dev libxrandr-dev \
    libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
fi

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target BarrWave_VST3 BarrWave_Standalone --parallel

mkdir -p ~/.vst3
rm -rf ~/.vst3/BarrWave.vst3
cp -r build/BarrWave_artefacts/Release/VST3/BarrWave.vst3 ~/.vst3/

echo
echo "Done. Installed to ~/.vst3/BarrWave.vst3"
echo "Standalone app: build/BarrWave_artefacts/Release/Standalone/BarrWave"
