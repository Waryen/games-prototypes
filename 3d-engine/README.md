# 3d-engine

Bibliothèque statique C++17 pour jeux 3D au rendu PlayStation 1, au-dessus de raylib. Elle ne contient aucune règle de jeu : [Tactical Agent](../games/tactical-agent/README.md) en est le premier utilisateur.

```cmake
add_subdirectory(3d-engine)
target_link_libraries(mon-jeu PRIVATE engine3d)
```

```cpp
#include "eng/engine.hpp"   // tout le moteur, espace de noms eng
```

## Conventions

- Unités en mètres. X vers l'est, Y vers le haut, Z vers le sud.
- Un cap (`yaw`) est en radians : 0 regarde vers +Z, `yawDir(yaw)` donne la direction.
- Une couleur de sommet à 128 est neutre ; au-dessus, elle éclaircit la texture, comme sur le GPU de la PS1.
- L'image interne fait 320x240 (`Renderer::W`, `Renderer::H`). Le HUD se dessine dans ces coordonnées.

## Exemple minimal

```cpp
#include "eng/engine.hpp"
using namespace eng;

int main() {
  InitWindow(960, 720, "demo");
  Renderer r;
  r.init();
  initText();

  Canvas c(64, 64, {110, 112, 108, 255});
  c.stains({70, 60, 50, 255}, 0.58f, 0.5f, 4, 1).noise(0.05f, 2).frame(0, 0, 64, 64, LIGHTGRAY, DARKGRAY);
  Texture2D tex = c.quantize(16).upload();

  MeshBuilder m;
  m.patch({-5, 0, 5}, {10, 0, 0}, {0, 0, -10}, 1, 2);   // sol
  m.box({0, 0.5f, 0}, {1, 1, 1});                       // caisse
  Mesh mesh = m.upload();

  r.setLights({{{1, 3, 1}, {1.2f, 1.0f, 0.8f}, 8}});
  CameraRig rig;
  rig.snap(overheadShot({0, 0, 0}, 55, 10));

  FixedLoop loop(60);
  float t = 0;
  while (!WindowShouldClose()) {
    loop.advance(GetFrameTime(), [&](float dt) { t += dt; });
    r.beginScene(rig.camera(), {0, 0, 0}, CutPlane{}, Atmosphere{});
    r.lightObject({0, 1, 0});
    r.draw(mesh, tex, MatrixRotateY(t * 0.3f));
    r.endScene();
    BeginDrawing();
    r.beginHud();
    drawTextShadow("BONJOUR", 10, 10, WHITE);
    r.endHud();
    r.present();
    EndDrawing();
  }
  UnloadMesh(mesh);
  UnloadTexture(tex);
  shutdownText();
  r.shutdown();
  CloseWindow();
}
```

## Modules

### `renderer.hpp` : rendu PSX

Une image se dessine en quatre temps : `beginScene` … `endScene`, puis `beginHud` … `endHud`, puis `present`.

| Élément | Rôle |
| --- | --- |
| `draw(mesh, texture, matrice, DrawParams)` | Dessine un maillage. `Shade::Baked` utilise la lumière des sommets, `Lit` les lampes, `Unlit` aucune |
| `setLights`, `lightObject(pos, fill)` | Lampes de la scène ; choisit les 4 plus proches pour les prochains objets `Lit` |
| `addFlash(lampe)` | Éclair valable une image : tir, gyrophare (3 au plus) |
| `sprite`, `quad`, `line` | Éléments transparents, triés et dessinés à `endScene` |
| `CutPlane`, `Cut` | Abaisse les murs au sud (`Wall`), pose leur couvercle (`Cap`), troue ce qui cache le sujet (`Xray`) |
| `Atmosphere` | Brouillard, lumière ambiante, couleur de fond |
| `setCrt`, `setPsx` | Effet d'écran cathodique ; coupe les défauts PSX pour comparer |
| `project` | Position à l'écran d'un point du monde |
| `captureInternal` | Copie de l'image 320x240, pour les tests |

Les défauts PSX viennent des shaders : sommets calés sur le pixel, UV `noperspective`, éclairage de Gouraud, puis tramage 4x4 et troncature à 15 bits.

### `mesh.hpp`, `texture.hpp` : assets par le code

`MeshBuilder` assemble boîtes, plans subdivisés, cylindres, tubes et volumes par anneaux (`loft`). `bake(fonction)` y fige une lumière par sommet. `upload()` rend un `Mesh` raylib.

`Canvas` peint une texture répétable : `noise`, `stains`, `streaks`, `frame`, `line`, `text`, `shade(fonction)`. `quantize(n)` réduit la palette à n couleurs.

### `character.hpp` : personnages

`CharacterModel::build(HumanoidLook)` crée un humanoïde de 13 segments avec sa texture, son pistolet, son silencieux et son fusil. `Animator` mélange les poses procédurales :

```cpp
AnimInput in;
in.anim = Anim::Run;       // Idle, Walk, Run, Crouch, Crawl, WallIdle, WallMove, Knock, Use, Choke, Choked, Surprised, Death...
in.speed = 5;
anim.update(in, dt);
anim.solve(pieds, yaw);    // ramène les appuis au sol
anim.draw(renderer, modele, Hold::Pistol, silencieux, DrawParams{});
if (anim.stepped()) { /* bruit de pas */ }
```

`hit()` et `recoil()` ajoutent une réaction brève. `muzzle(arme)` donne la bouche du canon.

### `collision.hpp` : monde physique

`CollisionWorld` contient des boîtes (`Solid`) et des rampes (`Ramp`). Chaque boîte dit ce qu'elle bloque : `SolidMove`, `SolidSight`, `SolidShot`. `SolidFloor` la rend praticable, `SolidDoor` la fait ignorer par la navigation.

- `move(pos, delta, rayon, hauteur)` : déplacement avec glissement.
- `floorAt(x, z, yMax)` : sol sous un point et son matériau.
- `raycast(a, b, drapeaux)`, `clear(a, b)` : tirs et ligne de vue.
- `inCone(oeil, yaw, cible, portée, demiAngle)` : champ de vision.

### `nav.hpp` : navigation

`NavGrid::build` échantillonne le monde en cellules, sur trois niveaux au plus par cellule. `findPath(a, b)` fait un A\* puis tend la corde ; il rend une liste vide si le point est inaccessible. `snap` et `randomNear` trouvent un point praticable.

### `camera.hpp` : caméras

Trois cadrages (`CameraShot`) : `overheadShot` (vue haute), `firstPersonShot`, `wallShot` (caméra basse de l'agent plaqué au mur). `CameraRig::follow` passe de l'un à l'autre en douceur ; `snap` coupe, `shake` secoue.

### `input.hpp` : entrées

`bind(action, touches, boutonManette)` associe des entrées à des actions entières. `poll()` une fois par image, `endStep()` à la fin de chaque pas de simulation : une pression n'est ainsi ni perdue ni vue deux fois. `setVirtual(true)` et `setKey` remplacent le clavier, pour les tests.

### `touch.hpp` : écran tactile

`TouchControls` affiche un stick et des boutons liés aux actions de `Input` : le jeu lit le clavier, la manette et les doigts de la même façon. Un doigt posé ailleurs fait tourner le regard (`Input::lookDelta`) ou, s'il est bref, donne un `takeTap` pour les menus. `safeArea()` et `pointScale()` aident à placer les boutons, `Renderer::toInternal` convertit un point de l'écran vers l'image 320x240.

### `platform/ios` : iPhone et iPad

raylib n'a pas de version iOS : ce dossier compile ses sources, non modifiées, avec une couche UIKit et OpenGL ES 3. Le jeu fournit `extern "C" int engineMain(int, char**)` à la place de `main` et garde sa boucle bloquante. `IsWindowFocused()` est faux pendant une image après un passage en arrière-plan, pour se mettre en pause.

### `scene.hpp` : entités et boucle

`Scene` garde des `Entity` (maillage, position, paramètres, fonction `update`), les anime et n'affiche que celles à portée. `FixedLoop` découpe le temps réel en pas fixes.

### `level.hpp` : format de niveau

Un fichier texte, un enregistrement par ligne, `#` pour les commentaires :

```
size 64 58
room hall 16 21 30 21 h=6.5 wall=industrial   # nom x z largeur profondeur options
carve 15 30 1 2 room=hall                      # ouverture rattachée à une salle
prop crate 17.2 39.8 s=1.2                     # tout le reste est libre
```

`size`, `room` et `carve` définissent les cellules ouvertes. Les autres lignes arrivent telles quelles dans `LevelFile::records`, et c'est le jeu qui les interprète. `error` est vide si la lecture a réussi.

### `audio.hpp` : son

`SoundBuffer` est un petit synthétiseur stéréo à 22 kHz : `note` et `noise` avec enveloppe, filtre, glissement et vibrato, puis `echo`, `reverb`, `drive`, `crush`, `normalize`. `foldLoop` replie la fin sur le début pour une boucle sans coupure. `AudioPlayer` joue sons et musiques avec fondus ; sans carte son, il reste muet sans erreur.

### `text.hpp`, `math.hpp`

Police bitmap intégrée avec accents français, centrage, ombre, retour à la ligne, textes UTF-8. Petites fonctions d'angle, d'interpolation, et `Rng`, générateur à graine.

## Limites

- Les solides sont alignés sur les axes ; les rampes sont droites.
- Pas d'ombres dynamiques, hormis le disque au sol dessiné par le jeu.
- Pas de chargement de modèles, d'images ou de sons externes : ce n'est pas le but.
