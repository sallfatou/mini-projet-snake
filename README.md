# Snake - Mini projet C (Raylib)

Jeu Snake desktop en C11 avec rendu temps reel via Raylib.

## Fonctionnalites

- Deplacement du serpent sur grille
- Collisions mur et corps
- Nourriture aleatoire
- Score
- Augmentation progressive de la vitesse
- Ecran de fin + redemarrage avec `R`

## Structure

- `main.c` : boucle principale Raylib
- `snake.h` : structures + API du jeu
- `snake.c` : logique complete (input, update, draw)
- `build.ps1` : script de compilation Windows
- `third_party/raylib` : source de Raylib

## Prerequis (Windows)

- `winget`
- Git
- Un compilateur C compatible MinGW-w64 (LLVM-MinGW recommande)
- `mingw32-make` ou `make`

## Installation des outils

### 1) Installer LLVM-MinGW (recommande)

```powershell
winget install --id MartinStorsjo.LLVM-MinGW.UCRT -e --silent --accept-package-agreements --accept-source-agreements
```

### 1.b) Installer Make (si besoin)

Option simple avec Chocolatey (si deja installe):

```powershell
choco install make -y
```

Ou via MSYS2/MinGW selon votre environnement.

### 2) Recuperer Raylib

```powershell
git clone --depth 1 https://github.com/raysan5/raylib.git third_party/raylib
```

### 3) Compiler Raylib

```powershell
./build.ps1 -BuildRaylib
```

Le script detecte automatiquement GCC et make, puis genere `third_party/raylib/src/libraylib.a`.

## Compilation du jeu

Depuis la racine du projet:

```powershell
./build.ps1
```

Mode debug:

```powershell
./build.ps1 -Debug
```

## Execution

```powershell
./snake.exe
```

## Controles

- Fleches ou `WASD` : deplacement
- `R` : restart apres game over
- `Echap` ou fermeture fenetre : quitter

## Qualite et verification

Compilation stricte recommandee:

```powershell
# Exemple direct (si GCC configure dans PATH)
gcc -std=c11 -Wall -Wextra -pedantic -I third_party/raylib/src main.c snake.c third_party/raylib/src/libraylib.a -lopengl32 -lgdi32 -lwinmm -o snake.exe
```

Verification rapide avant rendu:

- Lancer plusieurs parties sans crash
- Verifier game over sur collision mur/corps
- Verifier augmentation de vitesse avec la nourriture
- Verifier restart avec `R`
- Verifier l'absence de warnings de compilation

## GitHub (obligatoire)

1. Un membre du groupe cree le repository GitHub.
2. Ajouter les autres membres comme collaborateurs.
3. Pousser le code source, ce README et les fichiers de build.
4. Utiliser des commits clairs (ex: `feat: add snake movement`, `fix: self collision`).
5. Montrer la collaboration (commits de plusieurs membres, PR ou branches).

## Livrables soutenance

- Code source sur GitHub
- README complet
- Video demo (2-4 minutes)
- Presentation orale courte (architecture, gameplay, difficultes, demo)

## Date limite

06/04/2026
