# Dépendances et construction

NxNow utilise les sources et bibliothèques sous `extern/`, sans modifier leurs notices.
La chaîne Switch est devkitPro / devkitA64, libnx et les portlibs Switch. Préparer CMake,
Ninja, Python 3, Jinja2 et jsonschema avant `scripts/build-switch-msys2.sh`.
Le fichier `CMakeLists.txt` décrit les cibles et options effectivement utilisées.

## FFmpeg fourni

Les bibliothèques statiques de `extern/ffmpeg` annoncent la version
`N-117227-ge932809b8f`, avec `--enable-gpl` et le backend `nvtegra` pour Horizon.
Sources du fork : https://github.com/averne/FFmpeg/tree/e932809b8f
Une archive de ce commit accompagne chaque release qui contient les NRO, dont v0.2.6 (v0.2g), v0.2.7 (v0.2h), v0.2.8 (v0.2i) et v0.2.9 (v0.2j).
Consulter `licenses/FFmpeg-LICENSE.md`, `licenses/FFmpeg-GPL-2.0.txt` et les notices du fork.

La configuration extraite de la bibliothèque est conservée dans `ffmpeg-configure.txt`.
Les bibliothèques sont statiques et ciblent aarch64 / Cortex-A57 / Horizon. Il faut les
reconstruire avec la même chaîne devkitPro et les portlibs correspondant aux fonctions
activées. Le chemin `/opt/devkitpro` est celui de l'environnement de construction.

## Autres composants

Borealis (Apache-2.0), libpeer (MIT), Mbed TLS (Apache-2.0), Jansson (MIT),
libopus 1.3 des portlibs Switch (BSD-3-Clause, encodage du micro, `licenses/libopus-BSD-3-Clause.txt`),
libnx (ISC), Deko3D (zlib), NanoVG (zlib), Yoga (MIT), Tweeny (MIT),
libcurl et les autres composants conservent leurs licences dans leurs sources et `licenses/`.
Les licences des polices, Material Icons et des composants du raccourci HOME figurent
également dans `resources/` et `tools/nxnow-forwarder-installer/`.

Le code de l'application reste sous MIT. Le NRO combiné avec ce FFmpeg est distribué
avec GPL-3.0 et les notices des composants ; la licence MIT d'origine est conservée.
Les sources de NxNow correspondant aux NRO v0.2j sont celles du tag `v0.2.9` de ce dépôt
(v0.2i : tag `v0.2.8` ; v0.2h : tag `v0.2.7`).
Les NRO v0.2f viennent du tag `v0.2.5` ; la release v0.2g (tag `v0.2.6`) les reprenait sans changement.

## Version Switch 2

`scripts/build-switch2.sh` (option CMake `-DPLATFORM_SWITCH2=ON`, dossier `build/switch2`)
produit le NRO publié sous le nom `NxNow-Switch2.nro`. Il remplace libnx et deko3d par :

| Composant | Rôle dans NxNow | Licence | Texte |
| --- | --- | --- | --- |
| libounce | Bibliothèque homebrew Switch 2 compatible libnx | ISC | `licenses/libounce-ISC.txt`, `licenses/libnx-ISC.txt` |
| mimalloc (dans libounce) | Allocateur mémoire | MIT | `licenses/mimalloc-MIT.txt` |
| OunceVK (Mesa NVK) | Pilote Vulkan | MIT | `licenses/OunceVK-Mesa-license.rst` |
| SDL3 (fork XITRIX) | Fenêtre native pour Borealis | zlib | `licenses/SDL3-zlib.txt` |
| nanovg-vulkan | Dessin vectoriel Vulkan (Borealis) | zlib | `licenses/nanovg-vulkan-zlib.txt` |
| Moonlight-Switch (XITRIX) | Base du rendu vidéo Vulkan et de ses shaders | GPL-3.0 | `licenses/GPL-3.0.txt` |

Il faut l'ounce-devkit installé dans `$DEVKITPRO/libounce` et `$DEVKITPRO/portlibs/switch2`
(versions utilisées : libounce 20261127 et ouncevk 20261123.1), et `glslangValidator`
(Khronos glslang 16.7.0) dans le `PATH`. SDL3 est téléchargé au moment de la configuration,
au commit `cca2894a` du fork XITRIX, vérifié par son SHA-256.

Borealis est mis à jour avec le support Switch 2 de la branche `moonlight_wiliwili` de XITRIX
(rendu Vulkan, fenêtre SDL3, entrées Switch 2), repris du portage Switch 2 de LunaNX. Une
différence locale : revenir à une activité n'appelle pas `willAppear` et en ouvrir une
n'appelle pas `willDisappear` sur la précédente, comme avant la mise à jour.

Les fichiers `app/src/stream/vulkan/` sont adaptés du `VulkanVideoRenderer` de
Moonlight-Switch et restent sous GPL-3.0. La vidéo est décodée en logiciel par le même
FFmpeg (`extern/ffmpeg`) : il n'y a pas de décodage NVDEC sur Switch 2. Les raccourcis du
menu HOME ne sont pas proposés, car leur installation demande les patchs de signature
d'Atmosphère.

## Versions iPhone, iPad et Android

`cmake/mobile.cmake` (options CMake `-DPLATFORM_IOS=ON` et `-DPLATFORM_ANDROID=ON`) produit
`NxNow-iOS.ipa` et `NxNow-Android.apk` (téléphones, tablettes et Google TV) ; la construction
est décrite dans [MOBILE.md](MOBILE.md). Borealis y tourne sur SDL3 et OpenGL ES 3, et la
vidéo est dessinée en OpenGL ES. Sur iPhone et iPad, FFmpeg décode l'AV1, le H.265
ou le H.264 par VideoToolbox (la puce vidéo de l'appareil), et `GLVideoRenderer` lit ses
images sans copie (CVOpenGLESTextureCache). Sur Android, le H.264 est décodé par la puce
vidéo avec MediaCodec (NDK, `app/src/stream/android/`) et affiché sans copie ; FFmpeg le
décode en logiciel si la puce ne montre pas d'image. Les sources des bibliothèques sont dans `third_party/mobile/` et
`extern/libpeer/third_party/` :

| Composant | Rôle dans NxNow | Licence | Source |
| --- | --- | --- | --- |
| SDL3 (fork XITRIX, `cca2894a`) | Fenêtre, entrées, audio, micro | zlib | `third_party/mobile/SDL3-XITRIX-cca2894a.tar.gz` |
| FFmpeg 8.0.4 (iOS, sans `--enable-gpl`) | Décodage vidéo VideoToolbox et logiciel | LGPL-2.1-or-later | `third_party/mobile/ffmpeg-8.0.4.tar.xz` |
| FFmpeg 7.1.2 (Android, sans `--enable-gpl`) | Décodage vidéo logiciel (secours) | LGPL-2.1-or-later | `third_party/mobile/ffmpeg-7.1.2.tar.xz` |
| curl 8.16.0 | HTTPS | curl (MIT-like) | `third_party/mobile/curl-8.16.0.tar.xz` |
| opus 1.6.1 | Son du jeu et micro | BSD-3-Clause | `third_party/mobile/opus-1.6.1.tar.gz` |
| jansson 2.14 | JSON | MIT | `third_party/mobile/jansson-2.14.tar.gz` |
| mbedtls, libsrtp, usrsctp, cJSON | TLS, WebRTC | Apache-2.0, BSD-3-Clause, BSD-3-Clause, MIT (`licenses/`) | `extern/libpeer/third_party/` |
| libromfs | Ressources intégrées | MIT (`licenses/libromfs-MIT.txt`) | `extern/borealis/library/lib/extern/libromfs/` |
| Certificats Mozilla (`cacert-2026-12-03.pem`) | Racines TLS | MPL-2.0 | https://curl.se/ca/cacert.pem |
| Manette tactile de LunaONE | Manette à l'écran | GPL-3.0-only | `app/src/input/touch_gamepad.*`, `touch_pad_paint.hpp` |
| Clavier violet de LunaONE (toutes les versions) | Clavier dans le jeu | GPL-3.0-only | `app/src/input/game_keyboard.*` |

L'IPA est publiée sans signature : AltStore ou Sideloadly la signent avec l'identifiant Apple
du joueur. L'APK est signé avec la clé de publication NxNow, qui n'est jamais publiée :
Android n'installe une mise à jour que par-dessus une application signée avec la même clé.
