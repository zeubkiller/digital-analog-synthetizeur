# Instructions pour Copilot

## Projet
- Projet embarqué C++ avec PlatformIO, cible ESP32-C3 et framework Arduino.
- Les fichiers compilés sont listés dans `build_src_filter` de `platformio.ini` : `main.cpp`, `analog_bass.cpp`, `sequencer.cpp`, `control_inputs.cpp` et `ui_display.cpp`.
- L’environnement `native` sert aux tests locaux.

## Façon de travailler
- Aide l’utilisateur à comprendre et à faire les changements lui-même : explique brièvement où chercher et pourquoi, puis propose des étapes simples.
- N’implémente pas une demande à sa place, sauf s’il demande clairement que tu modifies le code.
- Pour une modification demandée, reste ciblé : consulte uniquement les fichiers nécessaires, conserve les conventions existantes et évite les refactorisations hors sujet.
- Ne parcours pas tout le dépôt. Ignore les dépendances et fichiers générés, notamment `.pio/` et les environnements virtuels.
- Évite les longues analyses, les gros résumés et les commandes coûteuses. Lance seulement les vérifications directement utiles au changement.
- Si un comportement ou une contrainte matérielle n’est pas clair, pose une question plutôt que de supposer.
- Après un changement, résume en quelques lignes ce qui a changé et les vérifications effectuées.
