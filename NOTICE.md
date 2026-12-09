# V0.1 NxNow

Modifications et identité NxNow : KazaR-RooT, 2026.
Les sources héritées d'OpenNOW / OpenCloudGaming conservent leur licence MIT et leur copyright.
Remerciements au projet SwitchNOW de Blade-Punisher :
https://github.com/Blade-Punisher/SwitchNOW
KazaR-RooT développe également LunaNX : https://github.com/kazar-root/LunaNX

Application non officielle, indépendante et non supportée par NVIDIA ou Nintendo.
Les marques et visuels des jeux restent la propriété de leurs détenteurs.

Le FFmpeg statique fourni active `--enable-gpl` (GPL-2.0-or-later).
Le NRO combiné est accompagné de GPL-3.0 et des licences des bibliothèques.
Le clavier violet (`app/src/input/game_keyboard.*`) vient de LunaONE (KazaR-RooT,
GPL-3.0-only) ; il est inclus dans toutes les versions (Switch, Switch 2, iPhone, iPad,
Android), toutes distribuées sous GPL-3.0 (`licenses/GPL-3.0.txt`).
Le code MIT d'origine reste disponible sous sa licence ; ne pas supprimer ses notices.
Voir `licenses/`, `extern/` et `docs/DEPENDENCIES.md` pour les sources et détails.
Le raccourci HOME possède ses propres notices sous `tools/nxnow-forwarder-installer/`.
Le micro est encodé avec libopus (BSD-3-Clause, `licenses/libopus-BSD-3-Clause.txt`),
dans les deux versions.

La version Switch 2 (`NxNow-Switch2.nro`) utilise libounce, OunceVK, SDL3 et nanovg-vulkan
à la place de libnx et deko3d ; son rendu vidéo Vulkan est adapté de Moonlight-Switch
(XITRIX, GPL-3.0). Voir la section « Version Switch 2 » de `docs/DEPENDENCIES.md`.

Les versions iPhone, iPad et Android utilisent SDL3, OpenGL ES et libromfs (MIT) à la
place de libnx et deko3d, FFmpeg sans `--enable-gpl` (LGPL-2.1-or-later), et la liste de certificats de Mozilla (MPL-2.0,
`third_party/mobile/`). Leur manette tactile (`app/src/input/touch_gamepad.*` et
`touch_pad_paint.hpp`), comme le clavier violet, vient de LunaONE (KazaR-RooT, GPL-3.0-only) : ces versions sont
distribuées sous GPL-3.0 (`licenses/GPL-3.0.txt`), le reste du code source restant sous
sa licence d'origine. Les licences sont incluses dans l'application.
