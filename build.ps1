param(
    [switch]$BuildRaylib,
    [switch]$Debug,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

function Get-GccPath {
    $candidate = $env:CC
    if ($candidate -and (Test-Path $candidate)) {
        return $candidate
    }

    $wingetBase = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-Path $wingetBase) {
        $llvm = Get-ChildItem -Path $wingetBase -Directory -Filter "MartinStorsjo.LLVM-MinGW.UCRT*" -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending |
            Select-Object -First 1
        if ($llvm) {
            $gccPath = Get-ChildItem -Path $llvm.FullName -Recurse -Filter "x86_64-w64-mingw32-gcc.exe" -ErrorAction SilentlyContinue |
                Select-Object -First 1
            if ($gccPath) {
                return $gccPath.FullName
            }
        }
    }

    $gccCmd = Get-Command x86_64-w64-mingw32-gcc,gcc -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($gccCmd) {
        return $gccCmd.Source
    }

    throw "Aucun compilateur GCC n'a ete trouve. Installez LLVM-MinGW ou MinGW-w64."
}

function Get-MakeCmd {
    $makeCmd = Get-Command mingw32-make,make -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if (-not $makeCmd) {
        throw "Aucun utilitaire make n'a ete trouve. Installez MinGW/MSYS2 ou fournissez Raylib deja compilee."
    }
    return $makeCmd.Source
}

$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$raylibSrc = Join-Path $projectRoot "third_party\raylib\src"
$raylibLib = Join-Path $raylibSrc "libraylib.a"

if (-not (Test-Path $raylibSrc)) {
    throw "Dossier Raylib introuvable: third_party/raylib. Clonez d'abord le depot Raylib dans third_party/raylib."
}

$cc = Get-GccPath
$make = Get-MakeCmd

if ($Clean) {
    $exe = Join-Path $projectRoot "snake.exe"
    if (Test-Path $exe) {
        Remove-Item $exe -Force
    }
}

if ($BuildRaylib -or -not (Test-Path $raylibLib)) {
    Push-Location $raylibSrc
    try {
        & $make PLATFORM=PLATFORM_DESKTOP RAYLIB_LIBTYPE=STATIC CC="$cc" -j4
        if ($LASTEXITCODE -ne 0) {
            throw "Compilation Raylib echouee"
        }
    } finally {
        Pop-Location
    }
}

Push-Location $projectRoot
try {
    $cflags = @("-std=c11", "-Wall", "-Wextra", "-pedantic")
    if ($Debug) {
        $cflags += "-g"
    }

    & $cc @cflags -I "$raylibSrc" main.c snake.c "$raylibLib" -lopengl32 -lgdi32 -lwinmm -lm -o snake.exe
    if ($LASTEXITCODE -ne 0) {
        throw "Compilation du jeu echouee"
    }
} finally {
    Pop-Location
}

Write-Host "Build OK: snake.exe"
