Fatoumata Copilot Prompt (VS Code)

Copy and paste the prompt below into Copilot Chat in VS Code.

PROMPT START
I am Fatoumata, collaborator on this project. Help me pull and run the latest version of this repository on my Windows machine in VS Code.

Repository URL: https://github.com/sallfatou/mini-projet-snake.git
Branch: main

Please do the following in order:
1. Check whether the project folder already exists locally.
2. If it does not exist, clone the repository.
3. If it exists, run fetch and pull from origin main.
4. Initialize and update submodules recursively.
5. Open the project folder in VS Code.
6. In PowerShell, build the app with: ./build.ps1 -Configuration Debug
7. Run the app with: ./snake.exe
8. If any command fails, explain the error and propose the exact fix command.
9. End with a short summary of what was done and whether the app launched successfully.
PROMPT END

Optional manual git commands (if needed):
- git clone https://github.com/sallfatou/mini-projet-snake.git
- cd mini-projet-snake
- git checkout main
- git pull origin main
- git submodule update --init --recursive
