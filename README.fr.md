# Discord Compressor

[English](README.md)

Dépose une vidéo, récupère un MP4 qui passe sous la limite d'envoi de Discord, aussi beau que possible à cette taille. Pour Windows, Linux et FreeBSD, écrit en C++ et Qt 6, avec ffmpeg. L'interface est en français ou en anglais, selon la langue du système.

![Une liste de vidéos en cours de compression](docs/screenshot.png)

## Fonctions

- **Passe à chaque fois** : la taille est vérifiée après l'encodage, et la vidéo est réencodée si elle dépasse
- **Limites prêtes** : 20 Mo (compte gratuit), 50 Mo, 100 Mo, 500 Mo, ou la taille de ton choix
- **Définition adaptée au débit** : les longues vidéos sont réduites, et passées à 30 images par seconde si besoin, au lieu de se couvrir de blocs
- **Lisible dans la discussion** : H.264 et AAC, même à partir d'une source 10 bits ou HDR
- **Plusieurs vidéos à la fois** : dépose-les toutes, elles sont compressées l'une après l'autre
- **Directement dans Discord** : glisse la vidéo terminée dans la discussion, ou copie le fichier et colle-le
- **Privé** : tout se passe sur ton ordinateur, et les métadonnées comme la position GPS sont retirées

L'original n'est jamais modifié. Le résultat est enregistré à côté, sous le nom `nom_discord.mp4`.

## Installation

### Windows 10 et 11

Télécharge le fichier qui finit par `windows-setup.exe` dans la [dernière version](../../releases/latest) et lance-le. ffmpeg est inclus, et les droits d'administrateur ne sont pas nécessaires. Pour l'utiliser sans l'installer, prends plutôt le fichier `windows-portable.zip`, décompresse-le et lance `discord-compressor.exe`.

Le programme n'est pas signé : Windows peut afficher « Windows a protégé votre ordinateur ». Clique sur **Informations complémentaires**, puis **Exécuter quand même**. Il faut Windows 10 version 1809 ou plus récent, en 64 bits.

### Debian 13

Télécharge le fichier `.deb` de la [dernière version](../../releases/latest), puis lance ceci dans le dossier où il se trouve :

    sudo apt install ./discord-compressor_*_amd64.deb

### Autres Linux

Installe ffmpeg, télécharge le fichier `.AppImage` de la [dernière version](../../releases/latest), rends-le exécutable et lance-le :

    chmod +x Discord_Compressor-x86_64.AppImage
    ./Discord_Compressor-x86_64.AppImage

Il faut un PC 64 bits et glibc 2.36 ou plus récente (2022). Sous Void musl et Alpine, compile depuis les sources.

### FreeBSD, ou tout système depuis les sources

| Système | Dépendances |
|---|---|
| Debian 13, Ubuntu 24.04 | `sudo apt install cmake g++ qt6-base-dev qt6-svg-plugins ffmpeg` |
| Fedora | `sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtsvg ffmpeg --allowerasing`, avec [RPM Fusion](https://rpmfusion.org/Configuration) activé |
| Arch | `sudo pacman -S --needed cmake gcc make qt6-base qt6-svg ffmpeg` |
| Void | `sudo xbps-install cmake gcc make qt6-base-devel qt6-svg ffmpeg` |
| Alpine | `sudo apk add cmake g++ make qt6-qtbase-dev qt6-qtsvg ffmpeg` |
| FreeBSD | `pkg install cmake qt6-base qt6-svg ffmpeg` |

Puis, dans le dossier des sources, lance `./install.sh` pour installer dans `~/.local`, ou `./install.sh /usr/local` en administrateur.

Il faut ffmpeg 5.1 ou plus récent, avec l'encodeur x264. Celui de Fedora ne l'a pas, d'où RPM Fusion ; sous openSUSE, prends celui de Packman.

## À savoir

- Seule la première piste audio est gardée. Dans OBS, enregistre le mélange complet sur la piste 1.
- Les sous-titres ne sont pas gardés.
- Convertir le HDR demande un ffmpeg récent, ou compilé avec zscale. Sans cela (Void, pour l'instant), les vidéos HDR peuvent paraître délavées.
- À 20 Mo, une vidéo de plus de 30 minutes environ est refusée : il n'en resterait rien de regardable.

## Licence

[BSD 2 clauses](LICENSE). Ce projet n'est ni affilié à Discord ni approuvé par Discord. Les paquets Windows contiennent ffmpeg (GPL 3) et Qt (LGPL 3) : voir [THIRD-PARTY.txt](windows/THIRD-PARTY.txt).
