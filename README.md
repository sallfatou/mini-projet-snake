# Snake Arena - Mini Project in C (Raylib)

Snake Arena is a desktop game written in C11 with real-time rendering through Raylib.
The project now includes a polished interface, multiple game modes, score-based levels, and JSON-based player name persistence.

## Implemented Features

- Desktop application in pure C (C11)
- Real-time 2D rendering with Raylib
- Styled main menu and setup screens
- Solo mode
- Local PvP mode (two players on one keyboard)
- PvAI mode with selectable AI difficulties (easy/normal/hard)
- Score system for every mode
- Level progression based on total score
- Dynamic speed increase through levels
- Optional advanced obstacle-map mode with rotating layouts by level
- Pause and replay flow
- Game over summary with winner/tie handling
- Player name storage in players.json
- Realistic snake avatar rendering:
  - External high-resolution textures in assets/
  - Procedural fallback texture when no file is provided

## Project Structure

- main.c: application bootstrap and main loop
- snake.h: game structures and public API
- snake.c: full game logic, rendering, AI, state management, JSON load/save
- build.ps1: Windows build script (Raylib + game)
- SOUTENANCE.md: oral/video preparation guide
- third_party/raylib: Raylib source dependency

## Requirements

- Windows
- Git
- GCC for MinGW-w64 (LLVM-MinGW recommended)
- mingw32-make or make

## Setup

1. Clone this repository.
2. Clone Raylib into third_party:

```powershell
git clone --depth 1 https://github.com/raysan5/raylib.git third_party/raylib
```

3. Build the game:

```powershell
./build.ps1
```

Optional debug build:

```powershell
./build.ps1 -Debug
```

## Run

```powershell
./snake.exe
```

## Controls

### Global

- Enter: confirm/start/replay
- Escape: back to menu (or quit from menu)

### In Match

- P: pause / resume

### Solo and PvAI (human player)

- Arrows or WASD: move

### PvP

- Player 1: Arrows
- Player 2: WASD

### Player Setup

- Up/Down: choose a saved name
- Tab: switch active player (PvP)
- N: create new name
- O: toggle advanced obstacle-map mode
- Left/Right: change AI difficulty in PvAI setup
- Enter: start match

## Levels and Score Rules

- Eating food gives +10 score
- Level increases automatically from total score
- Higher levels reduce tick duration and increase speed
- Advanced obstacle mode adds map layouts that rotate with level while preserving the same score-speed progression

## JSON Persistence

The game stores player names in:

- players.json

Behavior:

- If players.json does not exist, default names are created
- New names from setup are added and saved
- Name saving uses a temporary file replacement strategy for safer writes

## Snake Avatar Textures

Optional external texture files:

- assets/snake_skin.png
- assets/snake_head.png
- assets/food.png

The project now includes custom high-resolution PNG assets in these paths.
If they are missing, the game generates procedural textures at runtime.

## Build Quality and Safety

Recommended flags are already used by the script:

- -std=c11
- -Wall
- -Wextra
- -pedantic

Additional recommendation for local checks:

- Use debug builds before demo recording
- Stress test all modes (Solo, PvP, PvAI)
- Test corrupted/missing players.json behavior

## Submission Checklist

- Source code pushed to GitHub
- Complete README
- Video demo recorded
- Oral presentation prepared
- Collaborators visible in repository history
- Clear commit messages

## Deadline

- 06/04/2026
