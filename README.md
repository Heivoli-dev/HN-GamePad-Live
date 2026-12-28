# HN GamePad Live 0.4-alpha — Heivoli Network

Version de diagnostic après un crash signalé au lancement de Splatoon avec la v0.3. Compilation ne signifie pas validation sur une vraie Wii U.

## Installation
- Télécharger HNGamePadLive.wps depuis les Releases GitHub. Retirer la v0.3 et tout StreamMii / Network Input Server concurrent. Ne modifier aucun autre plugin.
- Copier uniquement le .wps dans `sd:/wiiu/environments/aroma/plugins/`, puis redémarrer.
- Sur Windows : extraire les sources du même tag, lancer `pc/START-WINDOWS.bat` avec Python 3 (pas de paquet externe).

## Diagnostic progressif
1. Lancer Splatoon sans activer le serveur ni la vidéo. Attendre le menu du jeu.
2. Ouvrir Aroma (L + bas + moins), HN GamePad Live. Activer uniquement **Enable controller server**, noter l'adresse de la console, connecter le PC. Vérifier la stabilité et les boutons.
3. Seulement si stable, activer **Enable experimental video** après le lancement du jeu. La capture attend 60 images DRC compatibles et utilise du JPEG à 320x180, au maximum 15 FPS. La capture nécessite le client PC connecté.
4. Si l'écran disparaît ou le jeu se bloque, ne pas multiplier les essais : retirer le .wps console éteinte. Noter l'étape et photographier le code d'erreur si présent.

Les deux options reviennent à OFF lors de chaque changement d'application. La qualité et la cible sont volontairement fixes pour ce diagnostic. Les surfaces multisamplées, formats autres que RGBA8 et vues non standard sont ignorés (pas de vidéo pour ces jeux). Aucun GX2 n'est appelé par le worker JPEG. Les diagnostics sont envoyés à OSReport ; pas de journal sur SD.

OBS : source navigateur `http://127.0.0.1:8765/?obs=1`, 1920x1080.
TCP 56709, UDP 4242, LAN de confiance uniquement, pas de redirection Internet. Pas de son ni tactile. Modules standards Aroma compatibles requis.

## Sources
GitHub Actions compile le plugin via devkitPPC/WUPS et publie le .wps en préversion. Le code vidéo est dérivé de StreamMii (GPL), la partie commandes a été réimplémentée. Voir aroma/LICENSE, NOTICE.md, THIRD_PARTY_LICENSES.md.
