#pragma once

// A sampling profiler for the console, off unless settings.ini says profile=on: 1000 times a second it stops the
// renderer's thread and the game's busy ones, and writes where they are into logs/prof.bin. tools/prof_report.py
// reads it with the build's frwl.elf.
namespace sw {

void StartProfiler();

}  // namespace sw
