# Dépendances et construction

NxNow utilise les sources et bibliothèques sous `extern/`, sans modifier leurs notices.
La chaîne Switch est devkitPro / devkitA64, libnx et les portlibs Switch. Préparer CMake,
Ninja, Python 3, Jinja2 et jsonschema avant `scripts/build-switch-msys2.sh`.
Le fichier `CMakeLists.txt` décrit les cibles et options effectivement utilisées.

## FFmpeg fourni

Les bibliothèques statiques de `extern/ffmpeg` annoncent la version
`N-117227-ge932809b8f`, avec `--enable-gpl` et le backend `nvtegra` pour Horizon.
Sources du fork : https://github.com/averne/FFmpeg/tree/e932809b8f
Une archive de ce commit accompagne chaque release, dont v0.2.5 (v0.2f).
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
Les sources de NxNow correspondant au NRO v0.2f sont celles du tag `v0.2.5` de ce dépôt.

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
