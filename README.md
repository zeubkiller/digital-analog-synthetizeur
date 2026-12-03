# 🎹 ESP32-C3 Hybrid Acid / Happy Hardcore Synth

Synthétiseur hybride **numérique / analogique-virtuel** pour **ESP32-C3**.  
Le dépôt est séparé en deux environnements logiciels distincts :
1. **Firmware C++ (PlatformIO) :** Séquenceur 16 pas, synthèse rythmique (Kick + mélodie) et émulation de basse résonante en temps réel (`22 050 Hz`).
2. **Laboratoire Python (`.venv` + Jupyter) :** Conception des schémas électroniques (`Schemdraw`), vérification électrique (`SKiDL`) et simulations audio (`SciPy`).

---

## 📂 Structure du Projet

```text
mon_synth_esp32c3/
├── platformio.ini               # Configuration C++ / ESP32-C3 (PlatformIO)
├── README.md                    # Documentation de setup et d'utilisation
├── include/                     # En-têtes C++ (.h)
├── src/                         # Code source C++ (.cpp)
└── hardware/                    # Environnement Python & électronique
    ├── .venv/                   # Environnement virtuel Python isolé
    ├── requirements.txt         # Dépendances Python du projet
    ├── synth_circuit.py         # Vérification ERC & export KiCad (SKiDL)
    └── labo_electronique.ipynb  # Notebook interactif (schémas & audio)
```

---

## ⚙️ 1. Configuration des Environnements (Première Installation)

### Prérequis système (Linux / VM SSH)
Installez les outils de base nécessaires à Python et PlatformIO :
```bash
sudo apt update && sudo apt install -y python3-venv python3-pip
```
Dans **Visual Studio Code**, installez les extensions suivantes (sur votre hôte SSH si vous travaillez à distance) :
- **PlatformIO IDE** (pour le C++ et l'ESP32)
- **Python** et **Jupyter** (pour les scripts et notebooks matériels)

---

### A. Configurer l'environnement C++ (PlatformIO)

1. **Vérifier `platformio.ini`** à la racine du projet :
   ```ini
   [env:esp32-c3-devkitm-1]
   platform = espressif32
   board = esp32-c3-devkitm-1
   framework = arduino
   monitor_speed = 115200

   lib_deps =
       adafruit/Adafruit GFX Library
       adafruit/Adafruit SSD1306
   ```

2. **Initialiser l'intégration VS Code** (à faire une seule fois dans le terminal à la racine du projet) :
   ```bash
   ~/.platformio/penv/bin/pio project init --ide vscode
   ```
3. Rechargez la fenêtre VS Code (`Ctrl+Shift+P` → **`Developer: Reload Window`**) pour faire apparaître la barre d'outils PlatformIO (`✓` Build, `→` Upload).

---

### B. Configurer l'environnement Python (`hardware/.venv`)

1. **Créer et activer l'environnement virtuel** dans le dossier `hardware/` :
   ```bash
   mkdir -p hardware && cd hardware
   python3 -m venv .venv
   source .venv/bin/activate
   pip install -r requirements.txt
   ```

2. **Installer les bibliothèques électroniques et audio :**
   ```bash
   pip install --upgrade pip
   pip install skidl schemdraw matplotlib scipy ipykernel ipython
   cd hardware
  source .venv/bin/activate
   ```
   *(Optionnel : sauvegardez vos dépendances avec `pip freeze > requirements.txt`).*

3. **Enregistrer le noyau Jupyter pour VS Code :**
   ```bash
   python -m ipykernel install --user --name=synth_hw --display-name="Python (Synth ESP32)"
   ```
4. **

---

## 🚀 2. Utilisation au Quotidien

### Développement C++ (Firmware ESP32-C3)
- **Compiler le code :** Cliquez sur l'icône **Build (`✓`)** en bas de VS Code (ou exécutez `~/.platformio/penv/bin/pio run` dans le terminal).
- **Téléverser sur la carte :** Branchez l'ESP32-C3 en USB et cliquez sur **Upload (`→`)**.
- **Modifier le firmware :**
  - Les broches sont centralisées dans `include/pins.h`.
  - Les motifs musicaux (`bassPatterns`, `melodyPatterns`) se trouvent dans `src/sequencer.cpp`.

### Développement Python (Schémas & Simulations)
- **En mode interactif (Jupyter Notebook) :**
  1. Ouvrez `hardware/labo_electronique.ipynb` dans VS Code.
  2. Sélectionnez le noyau **`Python (Synth ESP32)`** en haut à droite.
  3. Exécutez vos cellules (`Shift + Entrée`) pour générer les schémas `Schemdraw` et tester vos filtres audio.
- **En ligne de commande (Terminal) :**
  ```bash
  cd hardware
  source .venv/bin/activate
  python synth_circuit.py
  ```


### Utilisation du Synthétiseur
- **Potentiomètres :** `Tempo` (145–195 BPM), `Cutoff` (ouverture du filtre), `Reso` (résonance Acid), `Decay` (claquement de la basse), `Drive` (saturation).
- **Boutons :** `Pattern` (change parmi les 3 morceaux), `Backing` (active/coupe le Kick et la mélodie).
- **Écran OLED :** Affiche le morceau actif, l'état du backing, les valeurs des réglages en direct et un chenillard sur 16 pas.

# Synthétiseur Hybride ESP32-C3 — Basse Analogique Modélisée & Séquenceur Happy Hardcore

Ce projet implémente un synthétiseur bipiste temps réel sur **ESP32-C3 Super Mini** (RISC-V monocœur à 160 MHz, sans FPU matériel) développé sous **PlatformIO**.

## 1. Philosophie du projet : « Code comme un circuit analogique »

L'objectif principal de ce firmware est de **modéliser le comportement électrique de vrais modules analogiques** en logiciel, afin de pouvoir remplacer progressivement chaque bloc numérique par un circuit analogique physique (VCO, VCF, Enveloppe, VCA) sans réécrire l'architecture globale.

### Principes de conception
* **Câbles de patch (`patch_cables.h`) :** Tous les modules communiquent via des variables globales nommées `cable_*` qui représentent des signaux audio normalisés (`[-1.0f, +1.0f]`) ou des tensions de contrôle CV/Gate (`0.0f` à `1.0f`, `1V/Octave`, `bool` Gate).
* **Condensateurs d'intégration (`*_Cap`) :** Les oscillateurs, enveloppes et filtres sont écrits sous forme d'équations de charge/décharge de condensateurs (`vco_Cap`, `env_Cap`, `vcf_Cap1`, `vcf_Cap2`) plutôt que par des formules mathématiques abstraites.
* **Non-linéarités analogiques :** Les saturations utilisent un écrêtage doux (*soft-clipping* cubique) imitant le comportement des transistors/diodes plutôt qu'un écrêtage numérique dur.

---

## 2. Architecture des modules

```text
+-----------------------------------------------------------------------+

|                       BOUCLE PRINCIPALE (loop)                        |
|  control_inputs.cpp : Lecture ADC (filtrée) + Soft-Takeover + Boutons |
+-----------------------------------+-----------------------------------+
                                    | (Paramètres CV & Séquence)
                                    v
+-----------------------------------------------------------------------+

|                INTERRUPTION AUDIO @ 22 050 Hz (IRAM)                  |
|                                                                       |
|  1. sequencer.cpp                                                     |
|     ├── Génère cable_Bass_Freq, cable_Bass_CV_Octave, cable_Bass_Gate |
|     └── Génère cable_Backing_Out (Kick 4/4 + Lead PWM Happy Hardcore) |
|                                                                       |
|  2. analog_bass.cpp                                                   |
|     ├── VCO (Saw + Sub-oscillateur /2 type CD4013) + Pitch Zap        |
|     ├── Enveloppe AR (charge RC rapide + décroissance exponentielle)   |
|     ├── VCF 2 pôles résonant (12 dB/oct) avec stabilisation douce     |
|     └── VCA avec Drive et Soft-Clipping cubique -> cable_Bass_Final   |
|                                                                       |
|  3. Mixage & Sortie PWM (driver/ledc.h)                               |
|     └── cable_Bass_Final + cable_Backing_Out -> PWM Haute Fréquence   |
+-----------------------------------------------------------------------+
```

---

## 3. Contraintes temps réel sur ESP32-C3 (Règles d'or)

L'ESP32-C3 possède un **seul cœur RISC-V à 160 MHz** et **aucune unité de calcul flottant matérielle (FPU)**. À une fréquence d'échantillonnage de **22 050,7 Hz** (timer 20 MHz / 907 ticks), chaque échantillon dispose d'un budget théorique total de **45,35 µs (~7 256 cycles CPU)** incluant le système (Wi-Fi/BLE/RTOS).

### Règles strictes dans l'ISR (`onAudioTimer`)
1. **Aucune fonction Arduino haut niveau dans l'ISR :** Ne jamais appeler `ledcWrite()`, `digitalWrite()`, `Serial.print()`, `millis()` ou `delay()` dans le timer. Utiliser uniquement les registres/HAL bas niveau (`driver/ledc.h`) garantis en IRAM.
2. **Pas de mathématiques lourdes ni de `double` :** Aucune fonction `sin()`, `cos()`, `log()`, `exp()`, `pow()` ou `sqrt()`. Toujours suffixer les flottants par `f` (`1.0f`) pour éviter la promotion en `double` logiciel.
3. **Remplacer les divisions par des multiplications :** Utiliser `kInvSampleRate` (`1.0f / SAMPLE_RATE`) stocké en `DRAM_ATTR`, et utiliser des masques bit-à-bit (`& 3`, `& 15`) pour les puissances de 2.
4. **Lecture unique des variables `volatile` :** Copier les paramètres partagés avec `loop()` dans des variables locales `const` au début du tick audio, et toujours borner les index de tableaux (ex. `currentPattern`).

---

## 4. Feuille de route : Migration vers le vrai analogique

Pour remplacer un module logiciel par un module matériel :
1. **VCF Analogique (première étape recommandée) :** Sortir `cable_Bass_VCO` + `cable_Bass_Sub` vers le filtre externe, et envoyer `cable_Bass_Env` + `vcf_Cutoff` via PWM filtré (RC) pour piloter la fréquence de coupure du filtre réel.
2. **VCO Analogique :** Utiliser `cable_Bass_CV_Octave` (via DAC externe 12 bits type MCP4725 ou PWM haute résolution filtré) pour piloter un VCO analogique 1V/Octave, et récupérer le signal audio sur une entrée ADC ou dans le mixeur analogique final.
3. **Enveloppe & VCA Analogiques :** Utiliser `cable_Bass_Gate` sur une broche GPIO numérique (`HIGH`/`LOW`) pour déclencher un générateur d'enveloppe analogique réel.

---

## 5. Tests unitaires et benchmarks sans matériel (`native`)

Le projet intègre une suite de tests unitaires et de performance exécutable directement sur PC via **PlatformIO** et le framework **Unity**, sans avoir besoin de brancher la carte ESP32-C3.

### Lancer les tests
```bash
pio test -e native
```

### Ce que vérifient les tests
* **Comportement fonctionnel :** Oscillateurs, division d'octave du sub, montée/descente de l'enveloppe, saturation douce, séquences CV/Gate, soft-takeover et anti-rebond des contrôles.
* **Performance & Régressions :** Mesure sur 100 000 appels (moyenne et percentile 99,9 %) pour détecter immédiatement toute régression algorithmique ou opération coûteuse introduite dans les callbacks audio.
* **Limite connue :** Les mesures `native` sur PC valident la complexité algorithmique, mais le temps réel exact doit toujours être validé sur la puce ESP32-C3 (vérification de l'IRAM et du budget CPU).

## 7. Spécificités d'alimentation sur Piles AA (3,6 V – 4,5 V)

Le synthétiseur est conçu pour fonctionner sur batterie (3 ou 4 piles AA) sans régulateur complexe, avec une tension d'alimentation qui varie naturellement entre ~4,5 V (piles neuves) et ~3,6 V (piles usagées) :
* **Compatibilité ESP32-C3 :** Ne jamais brancher 4 piles AA (6 V à vide !) directement sur la broche 3.3V de l'ESP32-C3 Super Mini. Utiliser soit **3 piles AA (~4,5 V) sur la broche `5V` (VBUS)** de la carte (qui possède son propre régulateur 3,3 V interne), soit un petit régulateur LDO 3,3 V.
* **Ampli-ops basse tension :** Utiliser des **MCP6002** (Rail-to-Rail, 1,8 V–6 V) plutôt que des TL072 (qui exigent ≥ 7 V).
* **Logique Sub-oscillateur :** Utiliser un **74HC74** (2 V–6 V) plutôt qu'un CD4013 pour diviser l'onde carrée par 2 à basse tension.
* **Masse virtuelle (`Vbat / 2`) :** Tous les étages analogiques sont polarisés autour de la demi-tension des piles via un pont diviseur (2 × 10 kΩ + condensateur de découplage 10 µF).
