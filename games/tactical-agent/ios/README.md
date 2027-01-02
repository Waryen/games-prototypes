# Tactical Agent sur iPhone et iPad

Le même jeu et le même moteur que la version Windows, avec des commandes tactiles. iOS 14 ou plus récent, en paysage.

![Commandes tactiles](../docs/ios-jeu.png)

## Installer sur un iPhone

Apple n'accepte que des applications signées : il faut un Mac avec Xcode et un identifiant Apple (gratuit ou compte développeur).

```sh
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DTEAM=VOTRE_EQUIPE -DBUNDLE_ID=com.votrenom.tactical-agent
open build-ios/games_prototypes.xcodeproj
```

Dans Xcode, choisir le schéma `tactical-agent`, l'iPhone branché, puis Exécuter. `TEAM` est l'identifiant d'équipe à dix caractères ; on peut le laisser vide et choisir l'équipe dans l'onglet *Signing & Capabilities*. Avec un identifiant gratuit, l'application expire au bout de sept jours et il faut la réinstaller.

Chaque exécution du workflow `ios` fournit aussi `tactical-agent-ios-unsigned`, un `.ipa` **non signé**. Il ne s'installe pas tel quel : il faut le signer, par exemple avec un outil qui utilise votre identifiant Apple.

## Simulateur

```sh
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS
cmake --build build-ios --config Release -- -sdk iphonesimulator
xcrun simctl install booted build-ios/bin/tactical-agent.app
ctest --test-dir build-ios -C Release --output-on-failure   # tests dans le simulateur démarré
```

## Commandes

| Geste | Action |
| --- | --- |
| Stick à fond / à moitié | Courir / marcher sans bruit. Pousser contre un mur s'y plaque |
| TIRER | Tirer |
| AGIR | Apparaît derrière un garde (étrangler) et près de la charge (maintenir 5 s) |
| BAISSER | S'accroupir, ramper en se déplaçant, se relever |
| FRAPPER | Frapper au mur ; s'allume quand l'agent y est plaqué |
| VUE, puis glisser un doigt | Vue subjective et regard. Glisser sert aussi dans les conduits |
| RATION, CARTON | Apparaissent quand ils sont utilisables |
| II | Pause |
| Toucher une ligne | Choisir dans les menus |

Une manette fonctionne avec les mêmes commandes que sur PC : les boutons à l'écran disparaissent dès qu'on l'utilise et reviennent au premier toucher. Quitter l'application met la partie en pause.

Sans téléphone, `tactical-agent --touch --size 852x393` montre ces commandes sur PC ; la souris sert de doigt.

## Fonctionnement

- raylib n'a pas de version iOS. Ses sources sont compilées telles quelles avec une couche écrite pour ce projet, [`3d-engine/platform/ios`](../../../3d-engine/platform/ios) : fenêtre UIKit, OpenGL ES 3, doigts, manette, son et passage en arrière-plan.
- UIKit garde le fil principal ; le jeu tourne sur un second fil avec sa boucle habituelle.
- Les shaders sont écrits une seule fois. OpenGL ES n'a pas `noperspective` : la déformation des textures de la PS1 y est reconstituée par le calcul.
- L'icône est dessinée par le jeu (`--export-icon`).

## Limites

- OpenGL ES fonctionne toujours mais Apple le déclare obsolète depuis iOS 12. S'il disparaissait, il faudrait un rendu Metal.
- Les tests tournent dans le simulateur. Le jeu n'a pas encore été essayé sur un vrai appareil : la prise en main des boutons, le son et la manette restent à vérifier.
- La partie n'est pas enregistrée si iOS ferme l'application.
