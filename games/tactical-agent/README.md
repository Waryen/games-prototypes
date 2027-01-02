# Tactical Agent

Jeu d'infiltration en un niveau, dans l'esprit de Metal Gear Solid sur PlayStation. Une cellule dissidente occupe une usine d'armement et a amorcé une charge. Vous avez quinze minutes pour l'atteindre et la désamorcer, de préférence sans être vu.

| | |
| --- | --- |
| ![Écran titre](docs/titre.png) | ![Codec](docs/codec.png) |
| ![Plaqué au mur](docs/mur.png) | ![Alerte](docs/alerte.png) |
| ![Hall](docs/hall.png) | ![Vue subjective](docs/subjective.png) |
| ![Conduit](docs/conduit.png) | ![Désamorçage](docs/bombe.png) |

## Installer et lancer

1. Télécharger `tactical-agent-windows-x64.zip` depuis les [Releases](https://github.com/Waryen/games-prototypes/releases), version 0.4.0 ou plus récente.
2. Décompresser, puis double-cliquer sur `tactical-agent.exe`.

Il faut Windows 10 ou 11 en 64 bits et une carte graphique compatible OpenGL 3.3. L'exe est lié statiquement : rien d'autre à installer. Il n'est pas signé, donc SmartScreen peut afficher un avertissement (« Informations complémentaires », puis « Exécuter quand même »).

## Commandes

Les touches sont repérées par leur **position** : WASD correspond à ZQSD sur un clavier AZERTY.

| Touche | Action |
| --- | --- |
| WASD / flèches | Se déplacer. Pousser contre un mur s'y plaque ; longer jusqu'à l'angle permet de regarder derrière |
| Shift | Marcher sans bruit |
| C | S'accroupir, ramper en se déplaçant, se relever |
| Espace | Tirer (visée automatique vers le garde en face, visée libre en vue subjective) |
| E | Étrangler un garde de dos ; maintenir 5 s près de la charge pour la désamorcer |
| F | Frapper au mur pour attirer un garde |
| V | Vue subjective (souris ou touches pour regarder) |
| H | Utiliser une ration (+50 de vie) |
| B | Enfiler ou retirer le carton, une fois ramassé |
| Tab / Échap | Pause |
| R | Recommencer la mission |
| Entrée | Valider, faire défiler le codec (Tab pour passer) |
| F2 / F3 | Effet CRT / couper le son |
| F11 ou Alt+Entrée | Plein écran |

Une manette est prise en charge : stick gauche, A accroupi, X tirer, B étrangler/désamorcer, Y vue subjective, L1 marcher, R1 frapper, L2 ration, R2 carton, Start pause.

## Le niveau

Dix zones : quai de chargement, couloirs, hall d'assemblage (tapis roulants, presses, passerelle), entrepôt, salle de contrôle, chaufferie, couloir sécurisé, chambre de la charge. Trois chemins mènent à la charge :

- **la porte blindée**, avec la carte d'accès posée sur un bureau de la salle de contrôle ;
- **les conduits**, depuis le nord-est de la chaufferie ;
- **la passerelle**, par la rampe à l'est du hall, qui passe au-dessus du couloir sécurisé.

Un silencieux, un carton, des rations et des munitions sont à trouver en chemin.

## Les gardes

- Ils suivent des rondes et calculent leurs trajets par A\* sur une grille à plusieurs niveaux.
- Leur vue est un cône avec ligne de vue réelle. S'accroupir ou ramper cache derrière les obstacles bas et ralentit la détection.
- Ils entendent les tirs, la course (surtout sur le métal) et les coups au mur. Marcher avec Shift est silencieux.
- Un doute affiche « ? » et ils viennent voir. Être identifié affiche « ! » et déclenche l'**alerte** : radar brouillé, renforts, musique. Hors de vue, le compteur descend vers l'**évasion** (fouille), puis la **prudence**, puis le retour aux rondes.
- Deux caméras balaient la salle de contrôle et la porte blindée. Une balle les détruit.

Mourir propose de continuer depuis la dernière zone atteinte. L'écran final donne le temps, les alertes, les éliminations et un nom de code.

## Compiler

Dans tous les cas, CMake (3.18 ou plus) télécharge raylib 6.2. Les commandes se lancent à la racine du dépôt et l'exe arrive dans `build/bin/`.

**Visual Studio 2022** (ou ouvrir le dossier dans Visual Studio, qui lit `CMakeLists.txt`) :

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

**MinGW-w64** sous Windows (MSYS2 UCRT64, par exemple) :

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**Exe Windows depuis Linux** (paquet `mingw-w64`) :

```sh
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DPROJECT_TESTS=OFF
cmake --build build-win -j
```

**Linux** (Debian/Ubuntu) :

```sh
sudo apt install build-essential cmake git xvfb libgl1-mesa-dev libx11-dev libxcursor-dev libxi-dev libxinerama-dev libxrandr-dev libasound2-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

**iPhone et iPad** : voir [`ios/README.md`](ios/README.md).

Options de l'exe : `--fullscreen`, `--crt`, `--no-audio`, `--touch` et `--size LxH` (essayer les commandes tactiles sur PC), `--level fichier.lvl` (jouer un niveau modifié sans recompiler), `--export-audio dossier` (écrire tous les sons en WAV), `--test-script` et `--out` (voir ci-dessous).

## Tests

Il n'y a que des tests de bout en bout : treize scripts pilotent le vrai exécutable par clavier et doigts virtuels, dont une mission complète jouée contre les vrais gardes. Voir [`e2e/README.md`](e2e/README.md).

```sh
ctest --test-dir build --output-on-failure              # Linux
ctest --test-dir build -C Release --output-on-failure   # Visual Studio
```

## Choix de conception

- **Une vraie image de 320x240.** La scène, puis le HUD, sont dessinés dans ce cadre, puis agrandis sans lissage en 4:3. Tout garde la même taille de pixel, comme sur la console.
- **Les défauts de la PS1 sont reproduits à la source** : sommets calés sur la grille de pixels, textures sans correction de perspective, éclairage de Gouraud, couleurs 15 bits avec la matrice de tramage de la console.
- **Lumière cuite au chargement.** L'éclairage du décor est calculé par sommet, avec ombres portées par raycast. Les personnages reçoivent les quatre lampes les plus proches.
- **Murs coupés.** En vue haute, les murs au sud s'abaissent et un décor placé devant l'agent se troue, pour ne jamais le perdre de vue.
- **Aucun fichier d'asset.** Textures, personnages, animations, portraits, sons et musiques sont générés au démarrage. Le niveau est un fichier texte, [`levels/factory.lvl`](levels/factory.lvl), intégré à l'exe.
- **Simulation fixe à 60 Hz**, avec un générateur aléatoire à graine, pour que les tests rejouent la même partie.

## Limites connues

- Un seul niveau, sans sauvegarde sur disque ni réglage de difficulté ou des touches.
- Les corps disparaissent après quelques secondes et ne peuvent pas être déplacés.
- Textes en français uniquement, sans voix.
- Le rendu est en 4:3 : bandes noires sur un écran large.
- L'exe n'est pas signé. Il est testé automatiquement sous Windows Server avec un rendu logiciel, pas encore sur un PC Windows 11 avec carte graphique.
- L'équilibrage a été réglé par scripts et captures, pas par des séances de jeu avec d'autres personnes. Les sons ont été contrôlés par mesure (niveaux, saturation), pas à l'écoute.
