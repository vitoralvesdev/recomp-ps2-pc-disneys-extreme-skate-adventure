// The game data the runtime reads, taken from the player's disc image on the device itself:
// original/extracted (the disc files) and assets/native/audio (the sounds as PCM). Port of
// src/platform/macos/launcher/DiscData.swift. Portable C++, so it can be tested on a computer.
#pragma once

#include <filesystem>
#include <functional>

namespace DisneyImport {

// step: 0 disc files, 1 effects and voices, 2 music. fraction: done inside the step, 0..1.
using Progress = std::function<void(int step, double fraction)>;

// True when a previous import finished.
bool ready(const std::filesystem::path& root);
// Reads the ISO from an open, seekable file descriptor. Throws std::runtime_error.
void extractDisc(int isoFd, const std::filesystem::path& game, const Progress& progress);
// Builds root/assets/native/audio from the extracted game. catalog.tsv is written last.
void installAudio(const std::filesystem::path& game, const std::filesystem::path& root, const Progress& progress);
// Both, in order.
void importDisc(int isoFd, const std::filesystem::path& root, const Progress& progress);

} // namespace DisneyImport
