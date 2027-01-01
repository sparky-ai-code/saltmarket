// The game's entry point, shared by the Windows and Android builds.
#pragma once

// Runs the game. argv[1] may be a test mode: --selftest, --shots, --bench, --hidden, or --safe for the plainest graphics.
int runGame(int argc, char** argv);
