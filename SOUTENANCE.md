# Soutenance Guide - Snake Arena (C + Raylib)

## Oral Plan (3 to 5 minutes)

1. Project goal
- Desktop Snake game in C11
- Showcase low-level control, real-time rendering, and clean architecture

2. Technical architecture
- main.c: lifecycle and game loop
- snake.h: shared data model
- snake.c: states, gameplay systems, rendering, AI, JSON persistence

3. Implemented functionality
- Main menu + player setup
- Solo mode
- Local PvP mode
- PvAI mode with simple decision logic
- Score and level progression
- Pause, replay, and end screen summary
- JSON player name storage
- Realistic snake avatar rendering (external texture or procedural fallback)

4. Code quality and safety
- C11 with strict warning flags
- Modular functions, no giant main()
- Controlled resource lifecycle (texture load/unload)
- No unbounded memory usage in gameplay structures

5. Challenges and solutions
- Managing multiplayer collision rules
- Designing a safe and lightweight JSON parser/writer in C
- Balancing AI without making it unfair

## Demo Video Script (2 to 4 minutes)

1. Intro (15s)
- Team, project title, technologies

2. Build and launch (20s)
- Show ./build.ps1
- Show ./snake.exe startup

3. Main menu and setup (30s)
- Choose a mode
- Select or create player names
- Mention players.json persistence

4. Gameplay showcase (90s)
- Solo: eat food, show level increase and speed ramp
- PvP: both players moving, collision outcome, winner display
- PvAI: AI behavior and match result

5. Code walkthrough (45s)
- Show state management flow
- Show collision and level update logic
- Show JSON read/write functions

6. Closing (20s)
- What is complete
- What could be improved later

## Final Checklist Before Submission

- [ ] Game builds successfully on team machine
- [ ] Solo, PvP, and PvAI all run without crash
- [ ] Level progression and score display verified
- [ ] players.json creation and load tested
- [ ] README updated and accurate
- [ ] GitHub repository contains team collaboration history
- [ ] Demo video recorded
- [ ] Oral pitch rehearsed
