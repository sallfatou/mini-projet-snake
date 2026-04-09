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
- Dynamic fruit system (Apple/Orange/Grape/Kiwi with changing colors)
- Fruit spawn preference near snake heads for more dynamic pacing
- Fruit body shape changes by level for stronger visual evolution
- Toxic fruit hazard: eating it causes immediate defeat
- Toxic item now uses a skull-head style warning icon
- Rotating personal encouragement messages signed Fatoumata Sall when a fruit is eaten
- Personal identity signature displayed in menu and in-game side panel
- Level progression based on total score
- Dynamic speed increase through levels
- Level visual themes: snake color + snake segment style change each level
- Board background rotates through 6 personal themes: Jungle Fatou, Neon Queen, Royal Emerald, Fatoumata, Sall, Fatou Sall
- 3-second pre-match countdown with an original start callout
- Combo rush system: fast consecutive fruits grant extra bonus points
- Game over overlay upgraded with animated glow and dynamic Fatou flavor line
- Game over now includes a performance badge (Bronze/Silver/Gold/Legendary)
- Game over mini summary includes fruits eaten, max combo, elapsed time, and toxic hits
- Game over now includes a persistent local Top 5 leaderboard (score/level/combo/mode)
- Rare Golden Food mechanic (unique feature):
  - Appears from level 2 with a low random chance
  - Gives +25 score instead of +10
  - Has a limited lifetime before disappearing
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
- M (or ; on some AZERTY mappings): back to menu from pause/game over

### In Match

- P or Space: pause / resume
- Movement starts after a 3-second countdown

### Solo and PvAI (human player)

- Arrows or WASD/ZQSD: move

### PvP

- Player 1: Arrows
- Player 2: WASD/ZQSD

### Player Setup

- Up/Down: choose a saved name
- Tab: switch active player (PvP)
- N: create new name
- O: toggle advanced obstacle-map mode
- Left/Right: change AI difficulty in PvAI setup
- Enter: start match

## Levels and Score Rules

- Normal food gives +10 score
- Golden food gives +25 score (rare, limited-time)
- Fruit type changes over time and by spawn
- New fruits are often generated around active snakes to keep pressure high
- Fruit shape evolves with level theme changes
- A toxic fruit may appear; if a snake eats it, that snake loses immediately
- Bonus combo points are awarded when fruits are chained quickly
- Level increases automatically from total score
- Higher levels reduce tick duration and increase speed
- Advanced obstacle mode adds map layouts that rotate with level while preserving the same score-speed progression

## JSON Persistence

The game stores player names in:

- players.json
- leaderboard_local.txt

Behavior:

- If players.json does not exist, default names are created
- New names from setup are added and saved
- Name saving uses a temporary file replacement strategy for safer writes
- Top 5 results are loaded at startup and updated at the end of each match
- Leaderboard saving also uses a temporary file replacement strategy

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
