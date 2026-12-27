#!/bin/bash
set -eu
build="$1"
sdk="$2/modules/juce_audio_processors/format_types/VST3_SDK"
clang++ -std=c++17 -I"$sdk" MacCheck.mm -framework Cocoa -framework AudioToolbox -o "$build/MacCheck"
root="$(cd "$build/Tulcompressor_artefacts/Release" && pwd)"
"$build/MacCheck" "$root/AU/Tulcompressor.component/Contents/MacOS/Tulcompressor" "$root/VST3/Tulcompressor.vst3"
