# HN GamePad Live 0.3-alpha — Heivoli Network

Un seul plugin Aroma pour l'écran du GamePad et les commandes, avec le
logiciel PC de la v0.2. Pas besoin d'installer Network Input Server ou StreamMii
séparément. La partie vidéo dérive de StreamMii (GPL), les commandes sont
réimplémentées, compatibles avec notre protocole PC.

## Important : compilation requise

Ce ZIP contient le **code source complet**, pas un fichier .wps compilé.
La machine de développement n'a pas devkitPPC/WUPS/Docker. Le résultat n'a
donc pas pu être compilé pour Wii U ni testé sur la console. Le fichier
attendu après compilation est `aroma/HNGamePadLive.wps`.

### Option 1 — GitHub Actions (recommandé si tu ne veux pas installer le SDK)
1. Créer un dépôt GitHub pour ce projet, et y déposer le contenu intégral
   du ZIP (y compris le dossier caché `.github`).
2. Dans Actions, sélectionner « Build HN GamePad Live (Aroma) » puis
   « Run workflow ». Le workflow construit l'image Docker et le plugin.
3. Si la compilation réussit, ouvrir le résultat et télécharger l'artefact
   `HNGamePadLive-Aroma` contenant le .wps. Si elle échoue, transmettre le log.
   Le workflow est préparé, mais n'a pas encore été exécuté.

### Option 2 — Windows avec Docker Desktop
Lancer `BUILD-AROMA-WINDOWS.bat`. Docker télécharge les dépendances de
compilation, puis fabrique `aroma/HNGamePadLive.wps`.

### Option 3 — devkitPro déjà installé
Dans le dossier `aroma`, exécuter `make` avec devkitPPC, wut, WUPS,
libmappedmemory, libnotifications et ppc-libjpeg-turbo installés.

## Installation sur la Wii U (après compilation réussie)
1. Retirer les anciens StreamMii et Network Input Server du dossier plugins
   s'ils sont installés (ils utilisent les mêmes ports / fonctions).
2. Copier uniquement `HNGamePadLive.wps` dans
   `sd:/wiiu/environments/aroma/plugins/`.
3. Les modules standards d'Aroma (WiiUPluginLoaderBackend, MemoryMappingModule
   et NotificationModule) doivent être présents et compatibles.
4. Redémarrer. Ouvrir le menu Aroma (L + bas + moins) et sélectionner
   **HN GamePad Live**. Noter l'adresse Wii U et activer le serveur de commandes
   ainsi que la vidéo. Par défaut : DRC, JPEG, 320x180, 15 FPS. La vidéo
   est désactivée initialement pour ne pas solliciter la console sans accord.

## PC / OBS
1. Ouvrir `pc/START-WINDOWS.bat` (Python 3 requis, sans paquet supplémentaire).
2. Entrer l'IP de la Wii U et cliquer Connecter, puis lancer un jeu.
3. L'écran et les commandes utilisent le même client. Le plugin détecte
   automatiquement l'adresse IP du PC connecté et lui envoie la vidéo JPEG.
   TCP 56709 pour les commandes, UDP 4242 pour la vidéo.
   Si le pare-feu Windows le demande, autoriser Python sur le réseau privé.
4. Ajouter dans OBS une source navigateur :
   `http://127.0.0.1:8765/?obs=1` (1920×1080).
   Le fond est transparent. Ouvrir `pc/index.html` pour tester les boutons
   sans Wii U.

## Limites
- Réseau local de confiance uniquement ; ne pas ouvrir les ports sur Internet.
  Le plugin n'authentifie pas les clients. La vidéo est routée vers le premier
  client TCP qui parle le protocole.
- Pas de son dans le flux vidéo, ni de remontée du tactile/HOME/TV/POWER.
- Le comportement dépend de chaque jeu et des restrictions StreamMii.
  Si l'image est lente, réduire la résolution ou la fréquence dans Aroma.
- Le flux JPEG PC et le format des commandes peuvent être testés sans console.
  Le binaire Wii U reste à compiler et à valider sur matériel réel.

Voir `aroma/NOTICE.md` et les licences pour les crédits et les conditions
de redistribution. Le code de la partie Aroma doit rester disponible avec
les distributions modifiées, selon la GPL.
