# Tests de bout en bout

Chaque fichier `.txt` est joué par le vrai exécutable :

```sh
tactical-agent --test-script 01_boot.txt --out dossier
```

Le jeu lit des entrées virtuelles, avance au pas fixe de 1/60 s, vérifie son état et écrit captures (`.png`, 320x240) et états (`.json`) dans `dossier`. Codes de retour : `0` réussi, `1` vérification échouée, `2` script ou arguments invalides, `3` pas de fenêtre OpenGL, `4` échec d'initialisation.

| Script | Ce qu'il couvre |
| --- | --- |
| `01_boot` | Démarrage, rendu, titre, codec, intro, début de partie |
| `02_movement` | Course, marche, accroupi, ramper, mur, vue subjective, conduit |
| `03_detection` | Un garde ne réagit qu'à ce qu'il voit, puis passe en alerte |
| `04_shooting` | Munitions, chargeur vide, garde abattu |
| `05_alert_cycle` | Alerte, renforts, évasion, prudence, retour au calme |
| `06_disarm` | Désamorçage, victoire, débriefing, statistiques |
| `07_death` | Mort, game over, continuer, explosion en fin de temps |
| `08_stealth` | Bruits de pas, étranglement, coup au mur, carton |
| `09_items` | Carte et porte blindée, silencieux, ration, munitions |
| `10_menus` | Pause, CRT, recommencer, retour au titre |
| `11_full_mission` | La mission entière au clavier, contre les vrais gardes, sans alerte |
| `12_routes` | La passerelle et les conduits mènent bien à la charge |
| `13_touch` | Écran tactile : menus au doigt, stick, boutons, regard, désamorçage |

## Lancer

`ctest` ouvre un serveur `xvfb` par test sous Linux. Pour les lancer en parallèle dans un seul serveur :

```sh
cmake -S . -B build -DE2E_XVFB=OFF && cmake --build build
xvfb-run -a -s "-screen 0 1280x960x24" ctest --test-dir build --output-on-failure -j4
```

Sous iOS, les mêmes scripts tournent dans le simulateur démarré : voir [`../ios/README.md`](../ios/README.md).

## Langage

| Commande | Effet |
| --- | --- |
| `wait S` | Laisser passer S secondes |
| `press K`, `hold K S`, `down K`, `up K` | Appuyer, maintenir S secondes, enfoncer, relâcher |
| `goto X Z [sneak]` | Marcher jusqu'au point avec WASD (et Shift) |
| `stalk GARDE DIST [S]` | S'approcher d'un garde en marche, sans bruit |
| `expect CLÉ OP VALEUR` | Vérifier maintenant (`==`, `!=`, `<`, `>`, `<=`, `>=`) |
| `until CLÉ OP VALEUR S` | Attendre la condition, échouer après S secondes |
| `set NOM CLÉ` | Mémoriser une valeur, relue par `$NOM` |
| `picture [N]` | L'image a au moins N couleurs (60 par défaut) et n'est pas noire |
| `screenshot NOM`, `print CLÉ` | Écrire une capture, afficher une valeur |
| `play`, `teleport X Z ANGLE`, `noguards`, `invincible`, `timeleft S` | Mise en place d'une situation |
| `guard NOM X Z ANGLE [freeze]` | Placer un garde, éventuellement immobile |
| `touch on`, `tap X Y` | Activer l'écran tactile, toucher un point de l'image 320x240 |
| `tapbutton NOM`, `holdbutton NOM S` | Toucher ou maintenir un bouton (`fire`, `use`, `crouch`, `knock`, `view`, `ration`, `box`, `pause`) |
| `stick DX DY S`, `drag DX DY S` | Pousser le stick (-1 à 1), glisser un doigt |
| `screen NOM` | Capture de la fenêtre entière, boutons compris |

Clés : `mode`, `phase`, `stance`, `room`, `x`, `y`, `z`, `yaw`, `health`, `ammo`, `rations`, `card`, `suppressor`, `box`, `wall`, `firstperson`, `disarm`, `counter`, `timeleft`, `page`, `alerts`, `kills`, `shots`, `continues`, `crt`, `guards`, puis `<garde>.state|sees|suspicion|x|y|z|dist` et `<caméra>.yaw|sees|suspicion|alive`.
