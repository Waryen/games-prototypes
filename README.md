# games-prototypes

Prototypes de jeux et le moteur 3D qu'ils partagent, écrits en C++17 avec [raylib](https://www.raylib.com/) pour seule bibliothèque.

| Dossier | Contenu |
| --- | --- |
| [`3d-engine/`](3d-engine/README.md) | Moteur réutilisable au rendu PlayStation 1 (bibliothèque statique) et son API |
| [`games/tactical-agent/`](games/tactical-agent/README.md) | **Tactical Agent**, jeu d'infiltration inspiré de Metal Gear Solid sur PS1 |
| [`archive/js-prototype/`](archive/js-prototype/README.md) | Premier prototype JavaScript/WebGL2, conservé et toujours jouable |
| `cmake/` | Fichier d'outils pour compiler l'exe Windows depuis Linux (MinGW-w64) |

![Plaqué contre un conteneur](games/tactical-agent/docs/mur.png)

## Jouer

Télécharger `tactical-agent-windows-x64.zip` depuis les [Releases](https://github.com/Waryen/games-prototypes/releases) (version 0.4.0 ou plus récente, `v0.4.0-preview` tant que la branche n'est pas fusionnée), décompresser, lancer `tactical-agent.exe`. Chaque exécution du workflow `build` produit aussi ce zip en artefact.

## Compiler

Windows 11, avec Visual Studio 2022 (charge de travail « Développement Desktop en C++ ») et Git :

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
build\bin\tactical-agent.exe
```

CMake télécharge raylib 6.2 au premier lancement. Les autres plateformes, les commandes du jeu et les tests sont décrits dans le [README du jeu](games/tactical-agent/README.md).

## iPhone et iPad

La version iOS, ses commandes tactiles et sa compilation avec Xcode sont décrites dans [`games/tactical-agent/ios/`](games/tactical-agent/ios/README.md).

## Lancer l'ancien prototype JavaScript

```sh
cd archive/js-prototype
node server.js   # puis http://localhost:4173
```
