# Soutenance - Mini projet Snake (C + Raylib)

## Plan oral (3 a 5 minutes)

1. Probleme choisi
- Jeu Snake desktop en C
- Objectif: jeu fluide, stable et lisible

2. Architecture du code
- `main.c`: boucle Raylib (input, update, draw)
- `snake.h`: structures et API du jeu
- `snake.c`: logique complete du gameplay

3. Fonctionnalites implementees
- Deplacement sur grille (fleches/WASD)
- Collision mur et auto-collision
- Nourriture aleatoire
- Score et acceleration progressive
- Ecran game over et restart (`R`)

4. Qualite technique
- Decoupage en fonctions (pas de tout-en-main)
- Compilation avec `-Wall -Wextra -pedantic`
- Build automatise avec `build.ps1`

5. Difficultes et solutions
- Configuration toolchain Windows
- Build Raylib local et portable dans le projet

## Script video demo (2 a 4 minutes)

1. Intro (15s)
- Nom du projet, equipe, techno: C + Raylib

2. Lancement (20s)
- Montrer `./build.ps1`
- Montrer execution `./snake.exe`

3. Gameplay (1m30)
- Deplacement
- Manger nourriture
- Score qui augmente
- Vitesse qui augmente
- Collision -> game over -> restart

4. Code rapide (45s)
- Montrer `GameUpdate` pour collisions/croissance
- Montrer `GameDraw` pour rendu

5. Conclusion (20s)
- Ce qui marche
- Axes d'amelioration (menu, son, high score)

## Checklist finale avant rendu

- [ ] Build reussi sur machine du groupe
- [ ] Aucune erreur de compilation
- [ ] README a jour
- [ ] Repository GitHub avec collaborateurs
- [ ] Commits clairs
- [ ] Video demo enregistree
- [ ] Presentation orale repetee
