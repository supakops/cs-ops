> Instantané en français du document de cadrage au 28/11/2026. La version à jour est le README.md (en anglais).

# Counter-Strike: ONE POINT SIX (CS:OPS)

> Modernisation de CS 1.6 sur Xash3D FWGS. Projet de fans, gratuit, **non affilié à Valve**. Il faut posséder Counter-Strike sur Steam : aucun fichier de Valve n'est fourni, ils sont copiés depuis l'installation Steam du joueur.
>
> Document de cadrage, rédigé le 26/11/2026. Nom du projet choisi le 28/11/2026 : Counter-Strike: ONE POINT SIX (CS:OPS).

## 1. Objectif et règles

Moderniser le confort, l'interface et le matchmaking de CS 1.6 **sans changer le gameplay**.

| Règle | Conséquence |
|---|---|
| Gameplay intact | Mouvement, armes, recul, hitbox et économie identiques par défaut |
| Aspect préservé | Amélioration légère, pas de remake |
| Serveur autoritaire | Tout ce qui touche à l'équité est validé ou imposé par le serveur |
| Chaque option est réversible | Un préréglage « Classique 1.6 » restaure le rendu d'origine |
| Aucun fichier du jeu distribué | Chaque joueur fournit `valve/` et `cstrike/` depuis sa copie Steam |

**Légende** : ✅ vérifié dans le code (commits ci-dessous) · 🌐 trouvé sur le web · 💡 proposition ou connaissance générale, à valider. Effort : S (jours), M (semaines), L (mois), estimations à la louche pour un développeur.

## 2. Socle technique

| Brique | Rôle | Licence |
|---|---|---|
| [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) | Moteur | GPL v3 ou ultérieure ✅ (en-tête de `host.c` ; vérifier les autres fichiers) |
| [cs16-client](https://github.com/Velaron/cs16-client) | Client : HUD, armes, prédiction | GPL v2 ou ultérieure avec exception de liaison 🌐 ; code dérivé aussi soumis au SDK Valve |
| `3rdparty/mainui_cpp` | Menus | En-têtes GPL v2+ sur le fichier examiné ✅ |
| [ReGameDLL_CS](https://github.com/rehlds/ReGameDLL_CS) | Logique serveur | MIT ✅ (lire aussi `LICENSE-TRANSITION.md`) |
| `3rdparty/yapb` | Bots | À vérifier |

Versions examinées : moteur `bc1b451` (24/11/2026), client `4120cba` (23/11/2026).

À savoir :
- Build x86 en 32 bits par défaut. Le 64 bits est possible mais impose de recompiler les bibliothèques de jeu ; Metamod et AMX Mod X restent x86 🌐 ([point d'étape Xash](https://snmetamorph.github.io/posts/xash3d-fwgs-dec-2025)). **Recommandation 💡 : démarrer en 32 bits.**
- Connexion aux serveurs GoldSrc : `connect ip:port gs`, avec le [Steam broker](https://github.com/FWGS/steam-broker) et Half-Life acheté sur Steam. Certains serveurs prennent Xash pour un faux client et le rejettent ✅ (`Documentation/goldsrc-protocol-support.md`).
- Marque et droits : le SDK Half-Life n'autorise qu'une distribution gratuite 🌐. Choisir un nom et des visuels propres, sans se présenter comme officiel. Valve a soulevé la question de la marque pour [CS:Legacy](https://bo3.gg/news/cslegacy-may-not-be-released-valve-opposes-the-use-of-counter-strike-ip) 🌐. Le code issu de rétro-ingénierie reste une zone d'incertitude.
- GPL : publier les sources de tout binaire distribué.

### Décision à prendre en premier

| Option | Avantage | Inconvénient |
|---|---|---|
| **A. Écosystème dédié** (protocole Xash, nos serveurs) | Contrôle total, matchmaking et anti-triche cohérents | Il faut attirer les joueurs |
| B. Compatible serveurs GoldSrc | Population existante | Broker Steam, rejets possibles, peu de contrôle |

💡 Recommandation : **A** comme cible, B en mode « best effort ». L'accès aux serveurs VAC et l'effet d'un client modifié sur un compte Steam sont à vérifier avant tout test sur des serveurs publics.

## 3. Phase 0 : fondations (M)

- [~] Forker moteur, client, menu et serveur ; figer les versions (sous-modules) — commits figés dans `tools/build.sh`, dépôt git et forks à faire
- [~] Compiler sous Windows et Linux ; CI GitHub Actions — Windows (MinGW croisé) ✅, Linux et CI à faire
- [~] Lancer une partie locale avec bots, puis un serveur dédié — partie locale ✅ (de_dust2, 9 bots YaPB), serveur dédié à faire
- [~] Banc de comparaison avec CS 1.6 Steam : vitesse, hauteur de saut, distances, recul, cadence, dégâts, durée de rechargement — banc mouvement ✅ (saut, enchaînement, accélération, freinage, saut en course, 100→500 FPS) ; référence Steam, armes et strafe à faire
- [ ] Démos et cartes de test reproductibles pour détecter les régressions
- [ ] Unifier ou surveiller les deux copies de `pm_shared` (client et ReGameDLL), qui diffèrent déjà ✅

**Critère de sortie** : partie locale jouable et mesures de référence enregistrées.

### Avancement (mis à jour le 26/11/2026, 21 h 40)

**Statut** : la **première itération conseillée** (section 10) est terminée. **J1 terminé** côté code (section 5 : réticule, HUD, luminosité, télémétrie ; les options vidéo MSAA/anisotrope/limite FPS/VSync arrivent avec le menu J3). **J2 considéré comme terminé** : la physique à pas fixe `cl_fixedtick` est la base du client, activée par défaut. Elle est validée de 60 à 500 FPS sur le mouvement, le tir (cadence, recul) et en réseau dégradé, avec un contrôle côté serveur (`sv_fixedtick`). Échelles et surf non testés : le principe est validé. Phase 0 : il reste le dépôt git, Linux/CI, le serveur dédié, ReGameDLL et la référence CS 1.6 Steam.

**Fait**
- Dossier projet `cstest` : fichiers du jeu copiés depuis Steam dans `game/` (hors démos, téléchargements, `cstrike_hd`, `platform`) ; le dossier Steam n'est pas modifié.
- Compilation Windows x86 par MinGW-w64 croisé : moteur Xash3D FWGS (`bc1b451`), client cs16-client (`4120cba`), menu mainui_cpp, bots YaPB 4.8.1, SDL2 2.32.8. Patches dans `patches/`, script reproductible dans `tools/build.sh` (pas encore rejoué de bout en bout).
- Côté serveur : `mp.dll` d'origine de Valve pour l'instant (ReGameDLL pas encore compilé).
- Partie locale jouable avec HUD complet : `Lancer_bots_dust2.bat` (de_dust2, 9 bots).
- **Panneau FPS/ping** (client, `cl_dll/perf_panel.cpp`) : `cl_perfpanel 1` = FPS ; `2` = FPS moyen, 1 % low, temps d'image, ping, pertes. Rafraîchi 2 fois par seconde, vert / jaune (< 60) / rouge (< 30) selon le 1 % low. Position : `cl_perfpanel_x` (négatif = depuis le bord droit), `cl_perfpanel_y`.

**Lanceurs**
| Fichier | Usage |
|---|---|
| `Lancer_bots_dust2.bat` | Jouer : de_dust2, 9 bots, détecteur de saccades à 50 ms |
| `Mesure_saut.bat` | Banc de mesure : carte plate `bench_flat`, sans bots ; F9 / F8 / F6 / F7 (voir plus bas) |
| `Debug_crash.bat` | Diagnostic seulement : journal détaillé et `-hangdump 20`, qui fige le jeu ~0,5 s toutes les 20 s |

Chaque lanceur ferme d'abord une instance ouverte et installe les DLL déposées en `.new`.

**Outils de diagnostic et de mesure**
- Moteur, plantage : trace écrite dans `engine.log` avant la boîte d'erreur, avec `module+décalage` et balayage de la pile. Symbolisation : `addr2line -e <dll non strippée> <ImageBase + décalage>`.
- Moteur, `-hangdump <s>` : capture la pile du thread principal toutes les `<s>` secondes (10 fois max) et note la durée de suspension.
- Moteur, `host_hitchlog <ms>` : toute image plus longue que le seuil est notée avec le détail entrée / serveur (jeu + bots) / client (rendu) / hors moteur.
- Client, `cl_jumpstats 1` : à chaque atterrissage, apex depuis le décollage, temps de vol, distance, dénivelé, vitesses, nombre d'images.
- Client, `cl_movestats 1` : temps et distance d'accélération (0 → vitesse max) et de freinage (→ 0), au sol.
- `cstrike/jumptest.cfg` (touche **F9**) : à 100, 200, 300 et 500 FPS : 4 sauts sur place, 2 sauts accroupis, sauts enchaînés (appui toutes les 2 images pendant 4 s, comme une molette), accélération/freinage avant puis arrière, saut en course aller-retour. ⚠️ Le script remplace F9 dans la config du projet.
- Contrôle après chaque build : chercher les motifs `eb fe` (`jmp .`) dans le désassemblage des DLL.
- Moteur, `sv_movestats 1` : mêmes mesures côté serveur, sur les commandes réellement exécutées et en temps de commande (somme des `msec`), avec la durée moyenne des commandes reçues. **C'est la mesure de référence** : les statistiques client voient l'état affiché, qui inclut les commandes virtuelles de `cl_fixedtick`.
- Carte `bench_flat` (`game/cstrike/maps/`, générée par `tools/maps/make_bench_flat.py`, compilée avec SDHLT) : salle fermée et plate de 6144 × 1024 u. Le spawn T est au centre, orienté dans l'axe, avec 3000 u de sol libre devant et derrière. Elle remplace de_dust2, dont l'orientation au spawn et les marches faussaient les trajets.
- `jumptest.cfg`, généré par `tools/bench_cfg.py` : chaque palier (60, 100, 144, 200, 300, 500 FPS) commence par `sv_restart` (même spawn, même orientation), puis : sauts sur place et accroupis, sauts enchaînés (appui toutes les 2 images), accélération/freinage, saut en course, strafe en l'air (rotation clavier), Glock en tir rapide, AK-47 acheté puis tir maintenu 2,5 s. **F9** = série de référence (`cl_fixedtick 0`), **F8** = `cl_fixedtick 10`, **F7** = réseau (`fakelag 100`, `fakeloss 2`, `cl_predstats 1`, 144 et 300 FPS), **F2** = contrôle serveur (`sv_fixedtick 10` en mode avertissement), **F6** = tout à la suite (~15 min), **F4** = vérification courte (144 et 200 FPS), **F3** = diagnostic d'achat.
- Moteur : `cl_predstats 1` (bilan des erreurs de prédiction toutes les 10 s) et lignes `sv_fire` (rafales de tir par joueur : nombre, durée, intervalle moyen, recul au moment de chaque tir).
- Client : en mode développeur (`-dev 1`), les messages affichés au centre de l'écran (erreurs d'achat, événements de manche) sont aussi écrits dans la console et le journal (`centerprint:`).
- Résultats : `docs/bench_2026-11-26.md`.
- `tools/bench_table.py engine.log [titre]` : tableau par FPS à partir des lignes `sv_jump` / `sv_move`.

**Bugs corrigés**
- Client figé au démarrage : le CMake du client définit `-D_strnicmp=strncasecmp` pour les compilateurs non-MSVC ; sous MinGW, `strncasecmp` est une fonction inline qui appelle `_strnicmp`, d'où une récursion infinie compilée en boucle `jmp` sur elle-même (`Q_buildnum`, `Localize_AddToDictionary`). Correctif : pas de redéfinition de `stricmp`/`strnicmp`/`_strnicmp` sous MinGW. ⚠️ ReGameDLL contient la même définition : à neutraliser avant de le compiler.
- Moteur : boucle infinie dans `R_StoreEfrags` (bug d'origine : `continue` sans avancer si un modèle a un type invalide). Les autres boucles `jmp .` du moteur sont sur des chemins d'erreur (`Con_AddLine` hors limites, décodeurs audio sur fichier corrompu).
- Gels signalés en jeu : causés par `-hangdump` dans `Debug_crash.bat` (300 à 500 ms par capture). En lancement normal : **0 image au-dessus de 50 ms** sur 3 min 30 avec 9 bots, et 0 pendant les ~8 min du banc. Le calcul des données de navigation YaPB au premier lancement d'une carte est découpé par image ou fait sur un thread.

**Mesures de référence (26/11, carte `bench_flat`, mesure serveur, couteau/pistolet 250 u/s)**

| fps_max | Apex sur place | Apex enchaîné (stabilisé) | Accélération 0→250 | Freinage 250→0 | Saut en course |
|---|---|---|---|---|---|
| 100 | 44,99 u | 33,30 u | 410 ms / 64,6 u | 550 ms / 48,6 u | 167,5 u |
| 200 | 45,00 u | 33,15 u (−0,5 %) | 410 ms / 63,7 u (−1,4 %) | 545 ms / 50,8 u (+4,5 %) | 166,2 u (−0,8 %) |
| 300 | 45,00 u | 33,19 u (−0,3 %) | 413 ms / 64,2 u (−0,6 %) | 547 ms / 51,4 u (+5,8 %) | 166,0 u (−0,9 %) |
| 500 | 45,00 u | 33,12 u (−0,5 %) | 412 ms / 63,9 u (−1,1 %) | 548 ms / 52,2 u (+7,4 %) | 166,2 u (−0,8 %) |

Lecture :
- **Saut vertical** : indépendant du framerate (théorie : 268,3 u/s, apex 45 u, vol 671 ms).
- **Freinage** : c'est l'écart principal, jusqu'à 7,4 % de glisse en plus à 500 FPS.
- **Accélération, sauts enchaînés, saut en course** : écarts de 0,3 à 1,4 %.
- Les premières mesures faites sur de_dust2 (accélération −3 à −4 %) étaient faussées par l'orientation au spawn et le terrain ; elles sont remplacées par celles-ci.
- Correction par le prototype `cl_fixedtick` : voir section 4. Pas encore mesurés : strafe en l'air, échelles, accroupi en vol. Référence CS 1.6 Steam à faire (mesure par démo ou `cl_showpos`).

**Problèmes connus (à traiter)**
- ~~Image très surexposée~~ : corrigé en J1 (défauts de luminosité, voir section 5).
- `sprites/hud.txt` : « unexpected end (215 should be 190) » ; le HUD s'affiche correctement (vie, argent, munitions, radar).
- ~~Achat d'armes impossible sur `bench_flat`~~ : l'achat fonctionnait, mais le changement d'arme automatique est désactivé dans la config copiée de Steam. Le banc sélectionne l'arme explicitement (`weapon_ak47`). `bench_flat` a une `func_buyzone` sur toute la salle et un éclairage réduit (HUD lisible).
- `Debug_crash.bat` / `Lancer_bots_dust2.bat` utilisent maintenant aussi le pas fixe (c'est le défaut).
- Avertissements sans gravité : commandes inconnues (`vid_scale`, `joy*`, `s_ref*`), cvars `yb_*` demandées avant le chargement de YaPB, 4 certificats non lus dans `cacert.pem`.

**Prochaine étape** : J5 (matchmaking MVP : notre propre liste/master, critères de score, sécurité serveur) ; côté menu, finir l'habillage moderne (voir « J3 — avancement »).

## 4. FPS au-delà de 100 sans casser la physique (L, prioritaire)

### État actuel du code ✅
- `engine/common/host.c` : en multijoueur, plafond de **200 FPS**, porté à **1000** avec `fps_override 1` (décrit comme « not supported »).
- `engine/client/cl_main.c`, `CL_CreateCmd` : le reste des millisecondes est **déjà cumulé** (`frametime_remainder`), ce qui corrige la troncature de `msec`.
- `pm_shared` : la physique reste intégrée à chaque commande, avec un pas `frametime` variable.
- Pénalité après saut (`fuser2`) : le facteur de ralentissement est appliqué à chaque commande, sans tenir compte de sa durée. Plus de FPS signifie plus d'applications.
- ReGameDLL propose `mp_stamina_restore_rate` (défaut 0) pour la rapporter à un FPS de référence. **Le `pm_shared` du client n'a pas cette correction** : l'activer côté serveur seul risque de créer des erreurs de prédiction.
- `cl_cmdrate` borné entre 10 et 100 (défaut 30) ; `cl_updaterate` 20 et `ex_interp` 0.1 par défaut.

Signalements 🌐 : des écarts de mouvement selon les FPS ([wiki speedrun](https://wiki.sourceruns.org/wiki/FPS_Effects)) et, dans un [ticket Xash](https://github.com/FWGS/xash3d-fwgs/issues/1864), un ralenti au-delà de 600 FPS et un risque de kick anti-flood. Ce ticket peut être antérieur au code actuel : à reproduire.

### Pistes

| Piste | Principe | Pour | Contre |
|---|---|---|---|
| 1. Plafond simple | 200 FPS, puis mesurer | Immédiat | Écarts résiduels |
| 2. Corriger chaque dépendance | Porter la correction `fuser2` côté client, auditer gravité, friction, accélération, eau, échelles | Ciblé | Long, effets de bord |
| **3. Découpler rendu et simulation** 💡 | Commandes à pas fixe (10 ms = comportement 100 FPS) ; rendu libre avec interpolation ; visée échantillonnée à chaque image | Physique indépendante du matériel | Chantier moteur ; tir, latence souris et prédiction à valider |

**Recommandation** : 1 pour mesurer, puis prototyper 3. Garder 2 en repli.

Points d'attention pour la piste 3 : angle de visée au moment exact du clic, événements d'armes, vue en spectateur, démos, écrans 144 Hz non multiples de 100. Côté serveur, imposer le pas et rejeter les `msec` incohérents (speedhack).

### Piste 3 retenue : pas fixe `cl_fixedtick`, comportement par défaut du client (26/11/2026) ✅

**Décision** : c'est la base du client. `cl_fixedtick` vaut 10 par défaut et n'est pas sauvegardé dans la config : une ancienne valeur ne peut pas le désactiver. `cl_fixedtick 0` (ancien mode, une commande par image) reste disponible pour les comparaisons du banc.

**Principe** (moteur, `engine/client/cl_main.c`) : chaque commande de mouvement envoyée au serveur dure exactement 10 ms, quel que soit le FPS. La physique, côté serveur comme en prédiction, est donc celle de 100 FPS.
- **Au-dessus de 100 FPS** : souris et clavier sont lus à chaque image ; caméra et visée restent fluides au FPS réel. Entre deux ticks, une commande **virtuelle** couvrant le temps écoulé depuis le dernier tick est prédite pour l'affichage, mais jamais envoyée ni utilisée pour les événements d'armes. Les re-prédictions déclenchées par les paquets du serveur l'incluent aussi (`cl.fixedtick_pending`).
- **Sous 100 FPS** : l'image envoie autant de commandes de 10 ms que de ticks écoulés (entrée lue une fois, les commandes suivantes la répètent avec les seuls boutons tenus). Au plus 10 par image : au-delà, le temps est perdu au lieu d'inonder le serveur.
- **Boutons** : un tick envoie l'état courant, plus tout appui survenu depuis le tick précédent. Un tap n'est jamais perdu. Un bouton tenu au tick précédent et relâché depuis est envoyé relâché, et l'appui suivant part au tick d'après : saut et tir semi-automatique se redéclenchent comme à 100 FPS (molette, tapotements).
- **Angle au clic** : un tir pressé entre deux ticks part avec l'angle de visée de l'image du clic, pas celui du tick suivant (jusqu'à 10 ms plus tard). La vue affichée garde l'angle courant.
- Uniquement en multijoueur actif, hors démo. Rien à changer côté serveur : compatible avec n'importe quel serveur GoldSrc.

**Validation** (carte plate `bench_flat`, mesures serveur `sv_movestats`, session complète du 26/11 à 21 h, détail dans `docs/bench_2026-11-26.md`) :

| | Sans (une commande par image), écart à 100 FPS | Avec `cl_fixedtick 10`, de 60 à 500 FPS |
|---|---|---|
| Durée des commandes reçues | 16,67 ms (60) → 2,00 ms (500) | **10,00 ms** partout |
| Apex saut sur place | 45,00 u partout | 44,99 u partout |
| Freinage 250→0 | 45,8 u (60, −5,8 %) → 52,2 u (500, +7,4 %) | **48,6 u** partout (= 100 FPS) |
| Accélération 0→250 | 67,1 u (60, +3,9 %) → 63,7 u (500, −1,4 %) | 63,9–65,2 u (±1 %, selon le moment de l'appui) |
| Saut en course | 166,0–167,5 u | **167,5 u** partout |
| Strafe en l'air (vitesse à l'atterrissage) | 301,3 (60) → 313,6 u/s (500), soit +2,9 % à 500 FPS | **304,7–305,8 u/s** de 100 à 500 FPS ; 300,5 u/s à 60 FPS |
| Sauts enchaînés (apex stabilisé) | 33,12–33,58 u | 33,30 u ; 33,59 u à 60 et 144 FPS (voir limites) |
| Tir rapide (Glock, appui toutes les 2 images) | 152–167 ms entre deux tirs selon le FPS | 160 ms (= 100 FPS) de 100 à 500 FPS |
| AK-47, tir maintenu 2,5 s (cadence) | 96,0 ms à 500 FPS (−4 %, 27 tirs au lieu de 25) → 100,0 ms à 60–100 FPS | **100,0 ms** partout (25 tirs) |
| AK-47, recul au moment de chaque tir (moyen–max) | 3,69° (60) → 3,83° (500), max 4,74–4,79° | **3,65–3,73°**, max 4,74° partout |
| Réseau : `fakelag 100`, `fakeloss 2`, 144 et 300 FPS | — | 4 erreurs de prédiction sur 34 180 images serveur, toutes de 18 u = changement de hauteur en s'accroupissant (une image) ; aucune dérive |
| Contrôle serveur `sv_fixedtick 10` | Ancien mode à 200 FPS : 802 commandes sur 901 hors norme, avertissement | Aucun avertissement |

**Limites connues**
- **Sous 100 FPS**, l'entrée n'est lue qu'une fois par image : 2 ticks d'affilée partagent le même angle (strafe en l'air un peu moins efficace : 300,5 contre 304,8 u/s à 60 FPS), et un saut enchaîné peut partir un tick plus tard (apex 33,59 au lieu de 33,30 u). C'est inhérent à un affichage à 60 FPS ; la physique elle-même reste celle de 100 FPS.
- **Appuis plus rapides qu'un tick** : au plus un redéclenchement (saut, tir semi-automatique) tous les 2 ticks (20 ms), comme à 100 FPS. Avec mes tapotements synthétiques à 72 Hz (144 FPS), on mesure 178 ms entre deux tirs au lieu de 160 ms. Un clic humain (7–10 Hz) n'est pas concerné.
- **Accélération ±1 %** : le client compte une touche à 0,5 pendant l'image où elle est pressée (`CL_KeyState`, hérité de Quake). Selon que cette image est virtuelle ou un tick, le premier tick reçoit 0,5 ou 1,0. Correctif possible : moyenne pondérée dans le temps des axes de mouvement sur le tick.
- **Latence entrée → physique** : 0 à 10 ms (5 ms en moyenne), comme en jouant à 100 FPS.
- **Cadence** : la cadence d'une arme est arrondie au tick (Glock 150 ms nominal → 160 ms, AK-47 95,5 ms → 100 ms), exactement comme à 100 FPS. Sans pas fixe, les hauts FPS tiraient plus vite (AK-47 : 96 ms, Glock : 152 ms à 500 FPS) : avantage supprimé. Le recul de visée (`punchangle`, résorbé à chaque commande) est lui aussi identique.
- **Pas encore testé** : échelles, surf, eau (à ajouter à `bench_flat`), spectateur, démos, vrai serveur distant.
- **Côté serveur** ✅ : `sv_fixedtick 10` (défaut 0, pour rester compatible avec les serveurs et clients existants) vérifie que chaque joueur envoie des commandes de 10 ms. Sur une fenêtre de 5 s, plus de 10 % de commandes hors norme déclenchent un avertissement ; avec `sv_fixedtick_kick 1`, le joueur est expulsé (« This server requires 10 ms movement commands »). Cela bloque les clients anciens ou modifiés qui changeraient la physique avec des commandes plus courtes. Les bots ne sont pas concernés. À activer par défaut sur les serveurs du projet (matchmaking).

**Tests d'acceptation** (à 60, 100, 144, 240, 360, 500 FPS) :
- [~] Saut, saut accroupi, strafe, bunny hop, échelle, surf, chute : écart avec la référence sous un seuil fixé à l'avance (ex. 1 %) — saut, enchaînement, accélération, freinage, saut en course, strafe ✅ de 60 à 500 FPS ; échelle, surf, chute à faire
- [x] Cadence de tir et recul identiques (Glock en tir rapide, AK-47 en tir maintenu, de 60 à 500 FPS)
- [x] Aucune erreur de prédiction visible à 100 ms de latence et 2 % de pertes (`fakelag 100`, `fakeloss 2`, 144 et 300 FPS)
- [ ] Aucun kick anti-flood sur 30 minutes

## 5. Options inspirées de CS2

### Existant ✅
- Réticule : variables `xhair_*` (couleur, taille, écart, épaisseur, point, forme en T, mouvement) et menu `menus/Crosshair.cpp`
- `cl_righthand`, `cl_bob`, `cl_weaponlag`, `hud_color`
- `hud_scale`, `hud_scale_minimal_width`, `r_adjust_fov` (écran large), `gl_msaa`, `gl_anisotropy`

### J1 — avancement (26/11/2026)
- **Réticule** ✅ codes de partage et profils (`cl_dll/xhair_share.cpp`) :
  - `xhair_code` affiche un code compact du réticule, par exemple `XH-049G0-2HJ18-0G007-ZZZZT-Y` (17 octets depuis la v2 : tous les réglages `xhair_*` + couleur RVBA + couleur du contour + somme de contrôle, en base32 sans caractères ambigus ; les anciens codes de 13 octets restent acceptés).
  - `xhair_apply <code>` applique un code (tirets, espaces et minuscules acceptés ; O/I/L lus comme 0/1/1).
  - `xhair_save <nom>` / `xhair_load <nom>` gèrent des profils (`cstrike/xhair_<nom>.cfg`).
  - Testé en jeu : appliquer, sauvegarder, revenir au réticule classique, recharger. Code d'origine identique ; 1000 allers-retours aléatoires validés hors jeu.
  - Existant conservé : forme, écart, épaisseur, point, forme en T, réticule dynamique, couleur, additif, contour noir (`xhair_pad`).
- **HUD** ✅ `hud_alpha` (0,2 à 1) : opacité globale de tous les éléments dessinés via `DrawUtils::ScaleColors` (vie, armure, munitions, argent, chrono…). Existant : `hud_color`, `hud_scale`.
- **Télémétrie** ✅ panneau `cl_perfpanel` (voir Phase 0).
- **Luminosité** ✅ défauts alignés sur le CS 1.6 Steam actuel (mise à jour des 25 ans) : `gamma 2.2` (nouveau défaut du moteur), `brightness 0`, surbrillance `gl_overbright 1`. L'ancienne config Steam copiée (`brightness 2`, `gamma 3`) était interprétée par Xash avec l'ancienne formule (lumière ×2 et gamma au maximum), d'où l'image délavée. La config locale du projet a été corrigée. `Test_visuel.bat` (de_dust2, F1 à F5) sert à comparer.
- **Options vidéo** : le menu existant propose déjà gamma, luminosité, surbrillance, filtrage, échelle du HUD et plein écran sans bordure. MSAA, anisotropie, limite de FPS et VSync seront ajoutés dans la refonte du menu (J3).
- **Contour du réticule** ✅ `xhair_pad_color "r g b a"` (défaut `0 0 0 -1` : noir, même opacité que le réticule), inclus dans le code de partage. Dans une liaison de touche, mettre la commande dans un `.cfg` (les guillemets imbriqués ne marchent pas).
- **Zone de sécurité du HUD** ✅ `hud_safezone` (0 à 15, en % de la hauteur de l'écran) : marge entre le HUD (vie, armure, munitions, argent, chrono, scénario, train) et les bords.
- **Choke** ✅ le panneau `cl_perfpanel 2` affiche aussi le choke (paquets retenus par le client) via la variable moteur `cl_netchoke`.
- **Reste** : rien côté code J1.

### J3 — avancement (26/11/2026, première partie)
- **Menu Configuration > Vidéo > « Performance and interface »** ✅ (nouveau, `PerfOptions.cpp`) : anticrénelage MSAA (`gl_msaa_samples`, appliqué au prochain démarrage, le menu le dit), filtrage anisotrope (`gl_anisotropy`), limite de FPS (`fps_max`), VSync (`gl_vsync`), opacité du HUD (`hud_alpha`), zone de sécurité du HUD (`hud_safezone`). Testé en jeu : les valeurs se sauvegardent et se relisent.
- **Menu du réticule** ✅ : curseurs de couleur du contour (avec aperçu en direct), boutons « Copy code » (copie le code de partage dans le presse-papiers, via la nouvelle commande moteur `clipboard_copy`) et « Paste code » (applique le code du presse-papiers). Testé : copier puis coller redonne bien « Crosshair applied ».
- **Reste pour J3** : le bouton du nouveau menu réutilise l'image « Options » (pas d'illustration dédiée) ; refonte visuelle du menu principal (style moderne), recherche de partie rapide (matchmaking), et le menu du réticule n'est atteignable que par Jouer > joueur (ou la commande `menu_crosshair`).
- **Bouton « Quick play » du menu principal** ✅ (première base du matchmaking, `ServerBrowser.cpp` + `Main.cpp`) : un clic lance la recherche sur la liste Internet (master Xash), attend 4 s les réponses, puis rejoint le meilleur serveur. Critères : mot de passe exclu, serveur plein ou vide exclu, ping connu, cartes classiques seulement (`de_`, `cs_`, `as_`), modes modifiés exclus par mots du nom (zombie, surf, bhop, deathrun, gungame, jail, csdm, hns…). Score : ping bas + partie animée (jusqu'à 16 joueurs), pénalité si presque plein. Échap annule ; au bout de 15 s sans résultat, un message propose la liste. Testé deux fois sur des serveurs publics réels : la connexion se fait en quelques secondes (le premier choix était un serveur « Zombie Escape », d'où le filtre ajouté ensuite ; le second était un serveur 24/7 de cartes classiques).
- **Limites du Quick play** : repose sur le master public et les noms de serveurs ; pas de région ni de niveau de jeu ; le téléchargement automatique de fichiers (`cl_allowdownload 1`) reste actif en public (à restreindre : sons/modèles de serveurs tiers) ; les bots comptent comme joueurs.
- Tester : `Test_menu_principal.bat` (menu principal) ; `Test_menu.bat` (ouvre directement le menu du réticule ; le menu Vidéo est dans Configuration > Vidéo).

### À faire

| Fonction | Piste | Où | Effort | Équité |
|---|---|---|---|---|
| Réticule : profils, aperçu, code de partage | Sérialiser les `xhair_*` — codes et profils ✅, aperçu dans le menu en J3 | client + menu | S | Neutre |
| Contour, couleur sur cible alliée | Étendre le dessin | `ammo.cpp` | S | Cible alliée : option serveur |
| Réticule suivant le recul | Lire le `punchangle` | client | S | **Avantage** : serveur, désactivé en classé |
| Viewmodel : FOV et décalage X/Y/Z, préréglages | Aucune variable équivalente trouvée dans la recherche du client ; projection séparée | `view.cpp`, rendu moteur | M | Bornes strictes |
| Viewmodel : vérifier que l'origine des effets suit l'arme | Flash, douilles, traceurs | `events/` | S | Neutre |
| HUD : échelle, couleur, opacité, position, zone de sécurité | Système d'ancrage et profils | `hud/` | M | Neutre |
| Radar : zoom, rotation, taille, centrage | Étendre le radar ; vues de cartes | `hud/radar.cpp` | M | N'afficher que les données autorisées |
| Résolutions, ultrawide, bandes noires ou étiré | FOV horizontal étendu au choix, HUD ancré | moteur + client | M | Ultrawide : règle serveur 🌐 [débat existant](https://steamcommunity.com/app/10/discussions/0/4039227870121791931) |
| Interpolation et débit | Préréglages « LAN / Fibre / Mobile » ; défauts modernes | menu + serveur | S | Bornes serveur |
| Prédiction des impacts (type CS2) | Effets immédiats avant confirmation ([principe](https://blast.tv/cs/news/damage-prediction-in-cs2) 🌐) | `events/` | M | Désactivée par défaut : risque de fausses confirmations |
| Télémétrie : FPS, ping, pertes, choke | Panneau compact — ✅ `cl_perfpanel` (choke inclus) | HUD | S | Neutre |

## 6. Interface, menu principal et matchmaking

### Choix de la bibliothèque 💡

| Option | Pour | Contre |
|---|---|---|
| **Étendre `mainui_cpp`** | Déjà intégré, léger, gère polices et traductions | Mise en page moderne plus laborieuse |
| RmlUi (HTML/CSS) | Rendu soigné, thèmes | Intégration au rendu à écrire |
| Dear ImGui | Prototypage rapide | Aspect « outil de debug » |

Démarrer avec `mainui_cpp` ; ImGui uniquement pour le debug ; évaluer RmlUi sur un écran avant de migrer.

### Écrans
- [ ] Accueil : Jouer, Serveurs, Entraînement (bots), Profil, Options, Quitter
- [ ] Options : Jeu, Réticule, Viewmodel, HUD/Radar, Vidéo, Audio, Commandes, Réseau ; recherche ; « Réinitialiser »
- [ ] Navigateur de serveurs : filtres, favoris, historique, population réelle
- [ ] Jouer : mode, cartes, groupe, file, temps estimé, acceptation
- [ ] Après-match : score, statistiques, signalement

### Matchmaking (L)

```
Client/menu ── HTTPS + WebSocket ──> API (comptes, groupes, files, classement)
                                       │
                                       └─> Orchestrateur ──> Serveur de match (conteneur)
Serveur de match ── résultats signés ──> API ──> Base de données
```

| Étape | Contenu |
|---|---|
| MVP | Pseudo/compte, file 5v5, une région, serveurs fixes, jeton de connexion, config compétitive |
| V2 | Groupes, veto de cartes, reconnexion, pénalités d'abandon |
| V3 | Classement (Glicko-2 ou équivalent), saisons, plusieurs régions |

- Identité : connexion Steam (OpenID) à étudier, ou comptes propres. Données personnelles : RGPD, minimum collecté.
- Le client n'envoie jamais de résultat ; seul le serveur le fait.
- Peu de joueurs au début : file unique, horaires de rassemblement, bots hors classé.

## 7. QoL en jeu

| Priorité | Fonction | Remarque |
|---|---|---|
| P1 | Menu d'achat rapide, préréglages, rachat | Des fichiers `buy_preset*` existent ✅ ; vérifier leur état |
| P1 | Tableau des scores enrichi (argent allié, MVP, dégâts, ping) | Données filtrées par le serveur |
| P1 | Résumé de dégâts en fin de manche | Après la mort ou la manche seulement |
| P1 | Réglages appliqués sans redémarrage, console avec autocomplétion | Audit de l'existant |
| P1 | Volumes séparés, choix du périphérique, sourdine par joueur | Ne pas modifier la portée des sons |
| P2 | Roue de communication et marqueurs d'équipe | Limite anti-spam ; effet tactique à débattre |
| P2 | Entraînement : trajectoires de grenades, impacts, remise à zéro | Hors compétitif |
| P2 | Spectateur : panneaux dynamiques, économie, utilitaires | Délai anti-ghosting |
| P2 | Relecture de démos : timeline, pause, vitesse | |
| P3 | Statistiques personnelles et historique | Via l'API |

**Protocole des panneaux dynamiques** : le serveur (module ou plugin) émet des messages versionnés ; le client les affiche. Prévoir une taille maximale, une validation stricte et l'ignorance des messages inconnus.

## 8. Graphismes (léger)

| Action | Piste | Effort |
|---|---|---|
| Résolutions et fréquences natives, plein écran sans bordure | Auditer le menu Vidéo | S |
| MSAA, anisotropie, VSync, limiteur dans le menu | Variables existantes ✅ | S |
| HUD, polices et icônes nets en haute résolution | Polices vectorielles, sprites HD originaux | M |
| Pack de textures HD **optionnel** | Remplacements TGA via `materials/`, `host_allow_materials 1` ✅ (`Documentation/hd-textures.md`) | L |
| Correction gamma, netteté, couleurs | Post-traitement discret — défauts gamma 2.2 + surbrillance ✅ (J1) | M |

- Les packs HD doivent être créés par nous ou sous licence claire. Une version agrandie par IA des textures de Valve reste une œuvre dérivée.
- Ne pas modifier modèles de joueurs, hitbox, opacité des fumées, flashs ou lisibilité des zones sombres sans règle serveur.

## 9. Plaintes des joueurs et solutions

Relevé issu d'une recherche web ponctuelle : **ce n'est pas une étude exhaustive de 20 ans**. La fréquence réelle de chaque plainte reste à mesurer.

| Plainte | Source | Solutions | Limite |
|---|---|---|---|
| Triche (aimbot, wallhack, speedhack, fake lag) | 🌐 [aperçu](https://csdownload.net/the-most-common-cheats-in-counter-strike-1-6/) | Serveur autoritaire ; ne pas envoyer les ennemis invisibles (type [WHBlocker](https://github.com/AMXX4u/BasePack)) ; contrôle des commandes ; démos ; signalements et revue | Client open source : aucune protection totale |
| Faux serveurs, redirections, faux joueurs | 🌐 [ticket Valve](https://github.com/ValveSoftware/halflife/issues/2064), [forum Steam](https://steamcommunity.com/app/10/discussions/0/4637113991126095890) | Annuaire propre avec enregistrement ; population vérifiée ; confirmation avant redirection | Liste fermée à modérer |
| Slowhacking : config et commandes modifiées par les serveurs | 🌐 [description](https://csdownload.net/are-cs-1-6-servers-safe-exploring-the-security-landscape-of-a-classic-game/) | Liste blanche des commandes serveur, config protégée, journal ; auditer le filtrage existant de Xash | Certains mods en dépendent |
| Hitbox et enregistrement des tirs | 🌐 [fil Steam](https://steamcommunity.com/app/10/discussions/0/1474221865195293036) | Outil d'affichage des hitbox serveur ; réglages réseau sains ; correctifs (type Hitbox Fixer) sur serveurs identifiés | Corriger peut changer le ressenti : à décider |
| Widescreen mal adapté ou inéquitable | 🌐 [fil Steam](https://steamcommunity.com/app/10/discussions/0/4039227870121791931) | Choix 4:3 / étiré / large, règle serveur | Pas de consensus |
| Téléchargements piégés, versions fragmentées | 🌐 [avertissement Xash](https://github.com/FWGS/xash3d-fwgs) | Installateur unique, builds signés, empreintes publiées, mises à jour automatiques | Coût de signature |
| Admins abusifs, avantages VIP payants | 💡 | Serveurs officiels sans avantage payant, règles publiques, journal de modération | Modération humaine |
| Écart de niveau, smurfs, équipes déséquilibrées | 💡 | Classement, matchs de placement, équilibrage | Exige une population suffisante |
| Abandons et comportements toxiques | 💡 | Reconnexion, pénalités, sourdine, signalement | Faux positifs |

À compléter : sondage auprès de joueurs et lecture des tickets et forums (anglais, russe, polonais, portugais, français), avec comptage par thème.

## 10. Feuille de route

| Jalon | Contenu | Dépend de | Effort |
|---|---|---|---|
| J0 | Fondations et banc de mesure | | M |
| J1 | Réticule, HUD, télémétrie, options vidéo | J0 | M |
| J2 | Physique à haut FPS | J0 | L |
| J3 | Menu principal et options | J1 | M à L |
| J4 | Viewmodel, radar, ultrawide, QoL P1 | J1 | M |
| J5 | Matchmaking MVP et sécurité serveur | J2, J3 | L |
| J6 | Bêta fermée entre amis, puis ouverte | J5 | M |
| J7 | Polish graphique, QoL P2/P3 | J4 | continu |

**Première itération conseillée** : compiler, jouer contre des bots, ajouter un panneau FPS/ping, mesurer la hauteur de saut à 100 et 200 FPS. ✅ Terminée le 26/11/2026 (voir Phase 0, Avancement).

## 11. Risques

| Risque | Parade |
|---|---|
| Physique différente de l'original | Tests de référence avant toute modification |
| Dérive par rapport aux dépôts amont | Petits commits, contributions en amont, synchronisation régulière |
| Demande de Valve sur la marque ou le contenu | Nom propre, gratuit, aucun asset redistribué, avis juridique avant publication |
| Triche | Périmètre privé au début |
| Pas assez de joueurs | Bêta communautaire, événements |
| Coût d'hébergement | Une région, serveurs à la demande |
| Projet trop large | Un jalon à la fois |

## 12. Questions ouvertes

- Écosystème dédié ou compatibilité GoldSrc ?
- Plateformes : Windows seul au départ, ou aussi Linux ?
- Budget d'hébergement ?
- Seul ou en équipe, et quel niveau en C++ ?
- Quelle référence fait foi pour la physique (build Steam actuel, règles à 100 FPS) ?

## Références complémentaires

- [CSRetro](https://benjarogit.github.io/csretro/components/client) : assemblage existant de cs16-client, ReGameDLL et YaPB
- [Réglages CS2](https://prosettings.net/guides/cs2-options) : référentiel d'options
- [Correctif historique proposé pour `msec`](https://github.com/ValveSoftware/halflife/issues/37)

### Menu principal moderne (style CS2)
- Menu entièrement custom dans `Main.cpp` : fond sombre, barre de navigation en haut (Play, Training, Crosshair, Settings, Profile, Console, réduire, quitter), carte « PLAY » à gauche avec bouton Quick play doré, puis Server browser, LAN, Create server, Change game. En partie : Resume / Disconnect.
- Patch régénéré : `patches/mainui_cpp-mingw.patch`. DLL de test : `menu.dll.j3`.
- Testé : affichage, navigation (clic Crosshair OK). Reste à tester : Quick play au clic, état en partie, quitter/réduire.

### Menu Settings unifié (barre d'onglets façon CS2)
- Le menu principal n'a plus que Play et Settings. Training, Crosshair et Profile sont des onglets de Settings.
- Settings = pages Controls, Audio, Video, Crosshair, Profile, Training avec une barre d'onglets commune (Controls est la page d'ouverture) et un bouton « < Back ». Changer d'onglet applique la page quittée ; Training est grisé en partie.
- Mécanique : `menus/ModernUI.h` (couleurs, widgets, `UI_ModernChrome(this, onglet)` à appeler en début de `_Init` d'une page). Les boutons image (OK, Done...) deviennent des boutons plats ; fichiers touchés : Controls, AdvancedControls, Gamepad, Touch, Audio, Video, VideoOptions, VideoModes, PerfOptions, Crosshair, PlayerSetup, GameOptions.
- Patch : `patches/mainui_cpp-mingw.patch`. Reste : sliders, cases et listes encore au style 1.6, page Crosshair dense, Training à tester.

### Settings en pages défilantes (style CS2)
- Onglets : Video, Audio, Game, Controls, Crosshair, Profile, Training. Settings s'ouvre sur Video.
- Video, Audio et Game sont chacune un seul écran défilant (`menus/SettingsList.h`) : titres de section, interrupteurs, sliders et listes déroulantes (renderer, mode fenêtre, résolution, FPS, MSAA, anisotropie...). Les changements restent en attente (barre dorée) jusqu'à « Apply changes » ; « Discard changes » et « Reset defaults » en bas ; quitter la page ou changer d'onglet applique.
- Game regroupe souris (sensibilité, inversion, filtre), `cl_fixedtick`, téléchargements et réseau (rate, cmdrate, updaterate). Fini les sous-menus Video options / Video modes / Performance / Adv. options (fichiers conservés mais plus utilisés).
- Menu principal : Change game et LAN game retirés (LAN reste accessible via la commande console `menu_langame`). Les textes d'aide en bas d'écran au survol sont supprimés partout.
- À faire : tester Apply sur la résolution/mode fenêtre, y ajouter le revert automatique, mettre Controls (liste des touches) et Profile dans le même style, ajouter un onglet LAN dans le Server browser.

### Menus : Controls, Crosshair, FPS, souris
- Controls et Crosshair reprennent le style liste défilante de Video/Audio/Game (onglets Settings, boutons Reset/Discard/Apply).
- Controls : chaque action a deux cases touches ; clic puis touche pour assigner, Échap annule, Suppr/Retour arrière efface.
- Crosshair : réglages à gauche, aperçu en direct à droite, boutons Copy/Paste share code.
- Video : FPS limit propose maintenant 100 (60/90/100/120/144/165/200/240/300/500/illimité).
- Game : option Raw input (m_rawinput) dans la section souris.
- Menus tactile et manette retirés (fichiers encore compilés mais inaccessibles).
- À faire : retour automatique de résolution, page Profile en liste, onglet LAN du server browser.
- Les "Game options" (user.scr) ne sont plus dans Profile : elles sont en bas de l onglet Game, section "Game options".

### Server browser et Create server (DA moderne)
- Même barre du haut que les autres menus (titre de la page + Back), plus de bannière ni de bouton Done.
- Server browser : table et onglets Direct/Favorites/History recolorés (fond sombre, sélection acier, accent jaune).
- Create server : une seule page. Gauche : nom, mot de passe, joueurs max, puis toutes les règles (ex-« Adv. Options », qui disparaît) ; droite : liste des maps (molette, double-clic = lancer) ; bouton jaune START SERVER.
- Nouveau type de ligne texte dans SettingsList (saisie clavier, mot de passe masqué).
- FriendlyText.h : traduit les clés des scripts (#Cstrike_RadarType...) en libellés lisibles (Radar style, Weapon hand : Left/Right...). Ajouter une ligne dans le tableau pour un nouveau texte.

### Profile, résolution
- Profile : même style liste (nom, voix, spray) avec aperçu du spray à droite et bouton de couleur ; le choix du spray s'applique avec Apply changes.
- Résolution / mode de fenêtre : après Apply, une boîte demande de garder les réglages ; sans réponse en 15 s, retour automatique à l'ancien mode.
- Test réalisé : création d'un serveur depuis Create server OK (settings.scr écrit), prompt « quitter la partie en cours » OK, retour automatique de résolution OK.
- Reste : onglet LAN dans le server browser, suppression des anciens fichiers de menus (tactile, manette, etc.).

### LAN et nettoyage
- Server browser : onglet LAN à côté de History (liste des serveurs du réseau local, Favorite/Add server/filtre protocole masqués sur cet onglet).
- Code supprimé (inaccessible depuis les menus) : menus tactile (4 fichiers), éditeur de boutons, sélecteur de fichiers, manette, gyroscope, anciens menus Video options/modes/performances et Advanced controls. Le patch contient ces suppressions.
- Reste : HUD moderne, scoreboard, menu d'achat, matchmaking.

### HUD et menu d'achat : 3 styles (Classic / Modern / Custom)
- Settings > Video > Interface > "HUD style" : Classic = HUD CS 1.6 d'origine, inchangé. Modern = même sprites/chiffres CS 1.6 mais sur des panneaux sombres translucides avec un trait d'accent orange à gauche, chiffres blanc doux, atténuation au repos réduite. Custom = mêmes panneaux, couleurs et opacité au choix.
- Options Custom : "HUD color" (couleur des chiffres, cvar hud_color), "accent color" (trait, cvar hud_accent), "panel opacity" (cvar hud_panel, 0-100). "HUD opacity" (hud_alpha) et "safe zone" s'appliquent aux 3 styles.
- Code : cvars hud_style / hud_accent / hud_panel (hud.cpp), CHud::DrawHudPanel (hud_redraw.cpp), appelé par health, battery, ammo, money, timer. ScaleColors adoucit l'atténuation hors Classic (draw_util.h).
- Settings > Game > "Buy menu style" : Classic / Modern / Custom. Classic = menus texte numérotés (_vgui_menus 0), Modern = menus d'achat à pages (1), Custom = nouveau menu d'achat sur une seule page (2, vu comme un menu VGUI par le jeu). Les 3 réglages (HUD et achat) sont indépendants.
- Menu d'achat Custom (BuyMenu.cpp, CClientCustomBuyMenu) : catégories à gauche (1-8, 0 = annuler), armes de la catégorie au centre filtrées par équipe T/CT, aperçu + prix + origine à droite, Auto-buy / Re-buy en bas. Chiffres : catégorie puis arme, 0 revient en arrière. "Auto buy ammo" respecté.
- Testé en jeu (cs_italy) : HUD Modern, menu Custom, achat envoyé au serveur (message « fonds insuffisants » avec 800$).
- Patches mis à jour : patches/cs16-client-mingw.patch et patches/mainui_cpp-mingw.patch.
- Reste : scoreboard moderne, matchmaking.

### HUD : silhouettes de joueurs vivants et bombe
- Le trait d'accent à gauche des éléments du HUD est retiré (et l'option « accent color »).
- De chaque côté du chrono : nombre de joueurs vivants, rouge (T) à gauche, bleu (CT) à droite (plus de silhouettes). Valable dans les 3 styles de HUD.
- Bombe posée : le chrono est remplacé par une icône de C4 qui clignote (la bombe ne cachait plus le chrono + les silhouettes : le chrono reste dessiné, repasse en mode normal au round suivant).
- Code : hud/timer.cpp (DrawAliveCounts, DrawBombIcon), hud/radar.cpp (message BombDrop -> m_Timer.m_bBombPlanted).
- À vérifier en jeu : nombres et clignotement de la bombe.

### Menu d'achat : comportement type VGUI Steam
- Curseur souris et clics comme avant (le menu garde l'entrée "menu"), mais les touches liées à une commande +xxx (+forward, +moveleft, +duck, +jump...) sont renvoyées au jeu par la fenêtre (CClientWindow::ForwardKeyToGame, ClientWindow.h) : on se déplace menu ouvert, la vue reste figée. Chiffres, Échap, Entrée et souris restent au menu.
- Aucune animation d'ouverture/fermeture/transition sur ces menus (CMenuBaseWindow::m_bInstant).
- Les touches ne sont plus remises à zéro à l'ouverture/fermeture d'un menu d'achat (g_bClientKeepInput, udll_int.cpp).
- Non testé en jeu (accès ordinateur coupé) : si le joueur ne bouge pas, c'est que le moteur ignore les touches en mode menu avant qu'elles n'arrivent à la fenêtre ; il faudra alors passer par le client.

### Achat automatique des munitions
- Désactivé par défaut (cvar ui_cs_autofill = 0). Réglage dans Settings > Game > Gameplay : « Auto-buy ammo with weapons » (valable pour les menus d'achat Modern et Custom). Le config.cfg de test a été remis à 0.

- L onglet Training est retire de la barre des Settings (MM_HasTraining renvoie false dans ModernUI.h).

### Style « Custom » des écrans en jeu (Buy menu style = Custom, _vgui_menus 2)
- Fenêtres des menus en jeu : panneau sombre plat, barre de titre avec trait doré, titre en majuscules (CClientWindow::Draw). Boutons en lignes sombres avec la touche dans un petit badge, survol doré (CClientButton, ClientWindow.cpp). Textes jaunes et contours repassés en gris clair (CClientWindow::ApplySkin, réappliqué à chaque ouverture : changer de style marche sans relancer).
- Choix d'équipe : deux grandes cartes T (rouge) / CT (bleu) avec image, puis Auto / Spectateur, VIP / Annuler, description de la carte en bas.
- Choix de classe : une carte par skin (image + nom, couleur de l'équipe), description en dessous, plus d'aperçu 3D.
- Menu d'achat Custom : même style ; les sous-menus demandés par le jeu (buy pistol, etc.) ouvrent le menu Custom sur la bonne catégorie.
- Scoreboard (client, hud/scoreboard.cpp, DrawScoreboardCustom) : en-tête serveur + carte avec trait doré, bloc CT puis bloc T (bande colorée, score des rounds en gros chiffres, vivants / joueurs, ping moyen), joueurs triés, lignes alternées, ligne du joueur surlignée, morts grisés, argent en vert, BOT, spectateurs sur une ligne en bas.
- Classic et Modern ne changent pas. Non testé en jeu (accès ordinateur coupé).
- Testé en jeu (de_dust2 avec 9 bots) : cartes d'équipe et de classe, menu d'achat (prix à droite des armes, aperçu + origine), déplacement menu ouvert, Échap ferme le menu d'achat, scoreboard complet (hauteur calculée selon le nombre de joueurs, centré), icône de bombe posée. Lancer_bots_dust2.bat applique aussi menu.dll.j3.
- Note test : avec l'outil d'automatisation sur clavier AZERTY, les chiffres arrivent comme caractères et ne sont pas reçus ; les vraies touches fonctionnent (les lettres arrivent bien comme touches).

### Thème « Tactical Classic » (retours design de ChatGPT, 27/11/2026)
- Palette centralisée dans menus/ModernUI.h (MM_*) : fond #0B1119, panneau #151F2A, surface #25313D, orange #E5A32B (actions et sélection uniquement), CT #477FAF, T #A54A43, vert #77C68A, rouge #D96B61, texte #E7EBEF / #B8C2CE / désactivé #778492, séparateurs #303C48, bordures #465463. États : survol #2D3C4B, sélection #36495A + trait orange à gauche, désactivé grisé.
- Settings : titres de section en orange, séparateurs, interrupteurs et curseurs (piste 3 px, poignée 12x12) aux couleurs de la charte, touches dans des « capsules » avec bordure et noms courts (LEFT, RIGHT, WHEEL DOWN...). Server browser : ping coloré (vert < 50 ms, jaune < 100, rouge au-delà), sélection #36495A.
- Fenêtres en jeu (Custom) : panneau #101820, barre de titre #151F2A + trait orange. Choix d'équipe : cartes aux couleurs T/CT. Choix de classe : sélection orange.
- Menu d'achat Custom : colonnes catégories 210 / armes 350 / aperçu 248 px, catégorie active surlignée, prix en vert si l'achat est possible, en rouge et ligne grisée sinon (argent lu dans cscl_currentmoney), argent affiché dans la barre de titre.
- Scoreboard Custom : couleurs de la charte, lignes de 30 px (réf. 768), lignes alternées #131D27 / #192430, joueur local #2A3541 + trait orange, séparateur d'équipe 2 px, ping coloré.
- HUD : panneaux Modern #0B1119 à 65 % ; nouveau réglage Custom « color saturation » (cvar hud_saturation, 0-100 %) pour adoucir une couleur vive.
- Pas fait (contraintes du moteur) : contour sombre des chiffres du HUD (sprites additifs), police Roboto Condensed (non incluse), aperçu du HUD dans les réglages.
- Captures.bat : partie de test avec bots, F7 = capture d'écran (marche aussi menu d'achat ou d'équipe ouvert), F6 = afficher/masquer le scoreboard. Captures dans game\cstrike\scrshots.

### Bots dans Create server
- Nouvelle section « Bots » : nombre de bots (0-31), difficulté (Newbie à Expert), règle de nombre (fixe / compléter jusqu'à N joueurs / N bots par humain), équipe des bots, achat d'armes, couteau seulement, chat des bots.
- Valeurs gardées dans des cvars ui_bot_* (sauvegardées) et copiées dans les cvars YaPB (yb_quota, yb_difficulty...) au lancement du serveur.
- Les lignes correspondantes de game/cstrike/addons/yapb/conf/yapb.cfg (et conf/yapb.cfg) sont commentées pour ne plus écraser ces réglages au chargement de la map (sauvegarde dans _to_delete/yapb_cfg_backup).
- Jouer.bat charge maintenant YaPB (-dll dlls/yapb.dll), sinon les bots ne sont pas disponibles.
- Testé : 4 bots demandés, 4 bots en jeu (de_aztec).
- À faire : réduire la taille des polices des menus (jugées un peu grosses).

- Scoreboard (Classic et Custom) : la mention Bomb n est affichee qu aux Terroristes (et spectateurs), D. Kit qu aux CT (et spectateurs). Teste en CT : plus de Bomb visible chez les T.

### J3 terminé (27/11/2026)
- Polices des menus réduites (font/FontRenderer.h : normale 22, petite 18, plus petite 15, grande 36 ; avant 26/20/16/40). La taille passée à UI_DrawString ne sert qu'au placement : ce sont les polices qu'il faut changer.
- Couleur du HUD saisissable librement : ligne « Custom: exact color (R G B) » (hud_color), en plus des couleurs prédéfinies.
- Touches : réassigner une touche déjà utilisée la retire de l'autre action, et la liste se met à jour (déjà en place, vérifié).

### J4 — confort de jeu (27/11/2026)
- Arme (Settings > Video > Weapon view) : préréglages Classic / Desktop / Couch / Custom, FOV de l'arme (viewmodel_fov, 0 = classique, 50-110), décalages X/Y/Z (viewmodel_offset_x/y/z, ±3). Le décalage est appliqué par le client (view.cpp), le FOV de l'arme par le moteur (ref_gl, gl_studio.c : projection séparée pour l'arme seulement, le monde ne change pas). Testé : Desktop rapproche l'arme en bas à droite.
- Radar (Settings > Video > Interface) : zoom 0,5 à 2 (hud_radar_zoom) et « Radar turns with the view » (hud_radar_rotate ; désactivé = nord en haut, avec un trait blanc qui indique la direction du regard). Testé.
- Ultrawide : le moteur calcule déjà le FOV horizontal étendu (Hor+) à partir d'un FOV 4:3 ; le HUD est ancré aux bords et « HUD safe zone » permet de le rapprocher du centre. Rien à ajouter.
- ref_gl.dll est maintenant aussi construit et déployé : les .bat appliquent ref_gl.dll.new. Patch moteur mis à jour (patches/xash3d-fwgs-mingw.patch).
- Pas fait : résumé des dégâts en fin de manche (le client ne connaît pas les dégâts infligés ; il faut un message du serveur, donc un mp.dll modifié/ReGameDLL), taille du radar (sprite de taille fixe).

### Serveurs CS 1.6 Steam (28/11/2026)
Le jeu rejoint les serveurs Counter-Strike 1.6 de Steam (protocole GoldSrc 48) avec un **vrai ticket Steam** : il faut que Steam soit lancé, connecté à un compte qui possède le jeu. Aucun ticket émulé n'est envoyé.
- **Broker Steam** (`tools/steam-broker/steam-broker.c`, binaire `game/steam-broker.exe` + `game/steam_api64.dll` du SDK Steamworks, hors git) : implémentation Windows du [protocole broker de Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs/blob/master/Documentation/extensions/steam-broker.md). Le broker officiel FWGS/steam-broker (Rust) ne tourne que sous Linux. Celui-ci est en C, sans fenêtre, se relance après chaque session de jeu (Steamworks ne peut pas être réinitialisé dans le même processus) et s'arrête quand `xash3d.exe` se ferme. Journal : `game/steam-broker.log`.
  Compilation : `x86_64-w64-mingw32-gcc -O2 -mwindows -static -o steam-broker.exe steam-broker.c -lws2_32`.
- **Jouer.bat** lance Steam s'il est fermé, puis le broker, puis le jeu.
- **Moteur** (patch xash3d) :
  - `cl_ticket_generator` vaut `steam` par défaut, au lieu de `revemu2013` (émulateur) ;
  - si le broker ou Steam ne répond pas, ou si Steam refuse le ticket, un message s'affiche à la place d'une connexion silencieuse ;
  - le maître Steam `hl2master.steampowered.com:27011` est ajouté par défaut, et sa réponse est lue page par page (20 pages au maximum, environ 4 600 serveurs) ;
  - le moteur répond au challenge A2S_INFO que les serveurs Steam exigent, donc ils apparaissent bien dans la liste.
- **Server browser** : le filtre de protocole (en bas à droite) propose `Xash3D` / `Steam` / `All`. Console : `connect ip:port gs`.
- Testé le 28/11/2026 sur « OLD SCHOOL CS #Season4 » (5.196.165.2:27015, VAC) : ticket de 206 octets, partie en spectateur, déconnexion propre.
- À savoir :
  - `cl_advertise_engine_in_name` vaut 0 par défaut dans notre client : le pseudo n'est plus préfixé par `[Xash3D]` sur les serveurs Steam. FWGS met 1 par défaut ; on peut remettre 1 en console.
  - FWGS signale que certains serveurs prennent les clients Xash3D pour des « fake clients » et les expulsent.

### J5 — Matchmaking, étape 1 : lobby caché et élection de l'hôte (28/11/2026) ✅
Principe : les joueurs en recherche se retrouvent dans un **lobby Steam invisible**, publient leur **position réseau Steam** (une empreinte calculée par le réseau de relais de Valve) et, quand le lobby est plein, le propriétaire calcule la grille des pings estimés entre tous les joueurs, sans qu'ils échangent un seul paquet. Il désigne l'hôte dont le pire ping vers les autres est le plus bas, à condition qu'il reste sous `mm_maxping`.
- **Pour éviter qu'un lobby plein reste bloqué**, on ne rejoint un lobby que si son ping estimé vers le propriétaire est sous `mm_maxping` : le propriétaire est donc toujours un hôte valable. Si un propriétaire part, le nouveau publie sa position.
- **AppID** : Valve refuse la création de lobbies sous l'AppID 10 de Counter-Strike (erreur 15, AccessDenied). Un processus Steam ne pouvant avoir qu'un AppID, le broker (AppID 10, tickets des serveurs CS) lance pendant la recherche un **processus auxiliaire** `steam-broker.exe --mm-helper`, avec lequel il dialogue par stdin et stdout.
  - Ce processus utilise l'**AppID 480 (Spacewar)**, l'app de test publique de Steamworks, utilisable par tout compte Steam.
  - L'AppID 70 (Half-Life) marchait aussi, mais exige de posséder Half-Life, ce que n'ont pas tous les joueurs de CS 1.6 (cas de l'ami testeur).
  - `STEAM_BROKER_MM_APPID` permet de changer l'AppID.
  - Spacewar est prévu pour les tests : pendant la recherche, Steam affiche « Spacewar » comme jeu en cours. Pour une sortie publique, il faudra soit notre propre AppID Steam, soit un petit serveur de lobby à nous (les positions réseau Steam restent utilisables).
- **Console** :
  - `mm_find` lance la recherche, `mm_cancel` l'annule ;
  - `mm_status` (lecture seule) vaut `idle`, `searching <joueurs> <taille> <ping vers le propriétaire>`, `found …` ou `error …` ;
  - `mm_size` (10), `mm_maxping` (50) et `mm_map` (de_dust2) règlent le match.
  Quand le match est trouvé, l'hôte lance automatiquement `maxplayers <taille>` puis `map <mm_map>`. Les autres reçoivent un message, en attendant l'étape 3.
- **Protocole broker** (extension cstest) : `sb_mm_find <version> <taille> <maxping>` et `sb_mm_cancel` vont du jeu au broker ; des trames `sb_mm\n<ligne d'état>` vont du broker au jeu.
- **Testé sur un seul PC** : position réseau prête en 1 à 4 s, lobby créé, attente « 1/2 » avec `mm_size 2`, annulation qui quitte le lobby, match à 1 joueur qui lance de_dust2 chez l'hôte. `Test_mm.bat` lance le jeu avec la console ; `exec mmone`, `exec mmtwo` et `exec mmten` règlent la taille.
- **Restent** :
  - test à plusieurs (2 PC ou un ami) ;
  - étape 3, le relais SDR pour que les autres rejoignent l'hôte ;
  - étape 4, le bouton « Find match » dans le menu ;
  - étape 5, les départs de joueurs et de l'hôte.

### Pack de test pour un ami (28/11/2026)
`dist/cstest-ami.zip` (29 Mo, hors git) contient uniquement nos fichiers, rangés dans `overlay/` comme le dossier du jeu : moteur, rendu, client, menu, bots YaPB, broker et `steam_api64.dll`. Aucun fichier de Valve n'est inclus, pas même `mp.dll`.
- `Installer.bat` trouve le Half-Life Steam de l'ami (registre Steam, sinon chemin collé à la main), le copie dans `game/` avec robocopy, puis pose `overlay/` par-dessus.
- `Test_mm.bat` lance le jeu avec la console ; `exec mmami` lance une recherche à 2 joueurs avec 150 ms maximum.
- `LISEZMOI.txt` décrit les étapes ; l'ami renvoie ensuite `game\steam-broker.log`.

### J5 — Matchmaking, étape 3 : relais Steam (SDR) (28/11/2026)
Le test à deux de l'étape 1 a réussi : ping estimé de 6 ms, hôte élu, carte lancée chez l'hôte. L'étape 3 fait passer le trafic du jeu par le **réseau de relais de Steam**, via SteamNetworkingMessages dans le processus auxiliaire (AppID 480). Aucun port n'est à ouvrir et les IP restent cachées.
- **Côté joueur** : le processus auxiliaire ouvre un port UDP local `127.0.0.1:<port>`. Il attend que l'hôte mette `ready=1` dans les données du lobby, puis envoie au jeu la ligne `relay 127.0.0.1:<port>` ; le jeu lance alors `connect` sur cette adresse. Les paquets vont à l'hôte sur le canal 0, en mode non fiable, sans regroupement et avec reconnexion automatique de la session.
- **Côté hôte** : dès que le serveur local est actif (`SV_Active` et client `ca_active`), le jeu envoie `sb_mm_serve <hostport>`. Chaque joueur distant reçoit son propre port UDP local vers `127.0.0.1:<hostport>`, donc le serveur voit une adresse par joueur. Les sessions ne sont acceptées que pour les membres du lobby.
- **Moteur** (patch xash3d) :
  - `NET_IsLoopbackIP` exempte 127.0.0.0/8 de la limite de débit et de `sv_connect_max_per_ip`, puisque tous les joueurs relayés arrivent de 127.0.0.1 ;
  - le serveur cherche d'abord le client dont l'IP **et** le port correspondent, avant de se rabattre sur la comparaison par IP seule.
- Le journal du broker affiche toutes les 30 s le volume relayé et le nombre de joueurs.
- **À tester à deux** (pack `dist/cstest-ami.zip` mis à jour). Ensuite : étape 4 (bouton « Find match » dans le menu) et étape 5 (départs de joueurs et de l'hôte, fin de match).
- **1er test à deux (28/11, 17 h)** : vous vous êtes trouvés, mais aucun paquet n'est passé (côté joueur, 115 o envoyés et 0 reçu). La demande de session arrivait chez l'hôte avant qu'il ait activé l'acceptation des sessions, et elle n'était jamais acceptée. Corrections :
  - le callback de demande de session est installé dès le démarrage du processus auxiliaire ;
  - l'hôte envoie un paquet « hello » (canal 1) à chaque membre au moment de `serve`, ce qui ouvre la session de son côté ;
  - le joueur renvoie un hello toutes les 2 s jusqu'à recevoir un paquet de l'hôte ;
  - les sorties de diagnostic de Steam Networking (`steamnet[...]`), les erreurs de `SendMessageToUser` et les échecs de session vont dans `steam-broker.log`.
- **2e test à deux** : le relais fonctionne, le joueur rejoint le serveur de l'hôte. En choisissant une équipe, l'amie a eu `Host_Error: draw stack overflow`. Ce bug du menu n'a rien à voir avec le relais. L'aperçu 3D du modèle (écran de choix de classe, style de menu non Custom) appelait `ClearScene`, qui empile une scène, puis sautait `RenderScene`, qui la dépile, quand le modèle n'était pas chargé (« No preview »). La pile (2 places) débordait à l'image suivante. Corrections :
  - `PlayerModelView.cpp` (mainui) n'appelle `ClearScene` que juste avant `RenderScene` ;
  - `cl_gameui.c` (moteur) n'empile jamais deux fois et dépile toujours, même si le rendu est sauté.
  Vérifié en style classique (`_vgui_menus 1`) : choix d'équipe, « No preview », choix de classe, entrée en jeu, sans erreur.
- **3e test à deux** : le match se joue. Quand les deux recherches démarrent au même instant, chacun ne trouve rien, ouvre son propre lobby et attend seul ; il fallait relancer `exec mmami`. Correction : tant qu'il est seul dans son lobby, le joueur refait une recherche toutes les 5 s. Le propriétaire publie le nombre de joueurs du lobby (donnée `n`). Le joueur rejoint un autre lobby compatible (même version, ping vers son propriétaire sous `mm_maxping`) s'il compte déjà plusieurs joueurs. Entre deux lobbies d'un seul joueur, c'est celui dont le lobby a l'identifiant le plus élevé qui se déplace, pour éviter que les deux s'échangent et se ratent encore. Si l'entrée échoue, il rouvre un lobby.

### J5 — Matchmaking, étape 4 : interface RANKED, confirmation, règles verrouillées, versions, profil (28/11/2026)
- **Onglet RANKED** (barre du haut, entre PLAY et SETTINGS ; `menus/Ranked.cpp`) :
  - bouton principal **FIND MATCH**, qui devient **CANCEL SEARCH** pendant la recherche ;
  - panneau MATCHMAKING : chrono, joueurs trouvés sur `mm_size`, ping vers le lobby, réglages ;
  - panneau RULES ; panneau PROFILE (rang, ELO, matchs, taux de victoire, V/D/N, K/D, abandons) ;
  - tableau LAST MATCHES (10 derniers : date, carte, résultat, score, K/D, variation d'ELO).
  Un badge « SEARCHING 3/10 01:12 », « MATCH READY » ou « IN RANKED MATCH » s'affiche dans la barre du haut sur toutes les pages.
- **Confirmation (20 s)** : quand le lobby est plein, son propriétaire ouvre un tour de confirmation (`phase=confirm`, identifiant aléatoire) et le lobby n'accepte plus personne. Pendant ce tour :
  - chaque joueur voit l'écran MATCH FOUND (une case par joueur, barre de temps, ACCEPT / DECLINE) ; il est ouvert automatiquement, même en jeu, avec un son (`buttons/bell1.wav`) ;
  - quand tout le monde a accepté, l'hôte est élu comme avant ;
  - un refus ou l'absence de réponse fait quitter la recherche ; les autres repartent en recherche dans le même lobby ;
  - si le propriétaire part pendant le tour, le nouveau propriétaire relance un tour.
  Commandes : `mm_accept`, `mm_decline`. Protocole broker : `sb_mm_accept` / `sb_mm_decline` et ligne d'état `confirm <s> <acceptés> <joueurs> <moi>`.
- **Config des matchs ranked** : `cstrike/mm_server.cfg` (source dans `tools/ranked/`), exécutée par l'hôte avant la carte :
  - MR12 (premier à 13 manches, 24 au maximum ; MR15 à l'origine), 800 $ de départ, 15 s de freeze time, manches de 1 min 45, C4 à 35 s ;
  - tir allié activé, pas de spectateurs ni de bots, `sv_cheats 0`, caméra limitée à l'équipe.
- **Verrou de l'hôte** (`Cmd_RankedBlocked`, moteur) : dès que le serveur ranked tourne, la console et les configs de l'hôte ne peuvent plus modifier les réglages serveur (`FCVAR_SERVER`, `mp_*`, `sv_*`, `yb_*`, `pausable`…) ni lancer les commandes admin (`map`, `changelevel`, `restart`, `kick`, bans, `pause`, `rcon`, `meta`, `amx_*`, bots). Lire une valeur reste possible. Testé : `mp_startmoney 16000`, `sv_cheats 1` et `map de_aztec` sont refusés, et `mp_startmoney` reste à 800. C'est un garde-fou : un hôte qui modifie ses binaires peut le contourner (protection forte = serveurs dédiés).
- **Vérification des versions** : le broker calcule le CRC32 de `xash.dll`, `client.dll`, `mp.dll`, `mm_server.cfg` et `maps/de_dust2.bsp` et l'ajoute à la clé du lobby (`cstest1-xxxxxxxx`). Seules des installations identiques se rencontrent, donc un hôte a forcément les bons fichiers. Les CRC sont écrits dans `steam-broker.log`.
- **Profil et historique** (`cl_dll/ranked.cpp`) :
  - quand `mm_inmatch` vaut 1 (positionné par le moteur pendant un match ranked), le client garde un instantané dans `cstrike/ranked/current.txt` ;
  - à l'intermission (fin du match), il ajoute le résultat à `cstrike/ranked/history.txt` (50 lignes gardées) ;
  - quitter avant la fin compte comme un **abandon** (défaite, −5 de plus), enregistré à la sortie (commande `ranked_flush` lancée par le moteur) ou au lancement suivant ;
  - ELO **local** : départ à 1000, ±16 selon le résultat, ±5 selon l'écart de manches, 5 matchs de placement ;
  - rangs : Bronze < 900, Silver, Gold, Platinum, Diamond (I, II, III), puis Elite à partir de 1300 ;
  - cet ELO reste un indicateur de progression : un serveur de classement serait nécessaire pour qu'il fasse foi.
- **Testé sur le PC d'Alan** (`mm_size 1`) : bouton, badge, écran de confirmation, ACCEPT, élection, carte avec les règles ranked (option Spectate absente), verrou, abandon enregistré et affiché, rang « UNRANKED 1/5 ». Les données de test sont dans `_to_delete/ranked_test`.
- **Reste à faire** : répartition automatique des équipes 5v5 (pour l'instant chacun choisit), échauffement et départ du match quand les 10 joueurs sont là, départ de l'hôte, matchmaking par ELO, test à 10.

### J5 — Matchmaking, étape 5 : cartes, ELO signé, équipes, échauffement, recherche par ELO (28/11/2026)
- **Cartes** : le panneau MAPS remplace RULES dans l'onglet RANKED. Il propose des cases à cocher pour le pool compétitif officiel présent dans CS 1.6 : de_dust2, de_inferno, de_nuke, de_train, de_cbble, de_aztec. La sélection est enregistrée dans `mm_maps`, au moins une carte est obligatoire, et elle est figée pendant la recherche.
  - Le moteur envoie un masque de bits au broker ; chaque joueur le publie dans le lobby.
  - Le propriétaire publie l'intersection des masques, et on n'entre que dans un lobby qui partage au moins une carte avec soi.
  - À l'élection, la carte est tirée au sort parmi les cartes communes, puis transmise dans la ligne `found <hôte> <ping> <moi> <carte> <nom>`.
  - Les 6 cartes et `mm_warmup.cfg` entrent dans l'empreinte de version.
- **ELO signé** (`cl_dll/ranked_sig.h`, copie identique dans le menu et le broker) :
  - chaque ligne de `history.txt` (format v2 : `v2|seq|…|elo avant|elo après|signature`) est signée en HMAC-SHA256 ; la clé est reconstruite à partir de constantes dispersées dans les binaires ;
  - le numéro de séquence et la continuité de l'ELO (avant = après du match précédent) sont vérifiés ;
  - une ligne modifiée invalide tout ce qui suit : le menu affiche « edited history ignored » et le broker ignore ces lignes ;
  - testé : un ELO passé à 2500 à la main est rejeté et l'ELO repart à 1000 ;
  - **le broker calcule lui-même l'ELO depuis l'historique signé**, la valeur envoyée par le jeu (`mm_elo`) n'est qu'informative ;
  - un instantané d'abandon modifié devient un abandon sans stats.
  Limites : cette protection rend l'édition du fichier inutile, mais une personne qui désassemble le binaire peut retrouver la clé, et supprimer les dernières lignes (retour en arrière) n'est pas détectable en local. La solution complète est un serveur de classement (ELO par SteamID, résultats signalés par l'hôte et confirmés par les joueurs).
- **Recherche par ELO** : chaque joueur publie son ELO et le propriétaire publie la moyenne du lobby. On rejoint un lobby si l'écart reste sous une fenêtre de **150 points, élargie de 50 toutes les 20 s** d'attente, dans la limite de 1000.
- **Équipes automatiques** :
  - à l'élection, les joueurs sont triés par ELO et répartis en serpent (A B B A A B B A A B) ; le côté qui commence en T est tiré au sort ; le résultat est publié dans la donnée `teams` du lobby ;
  - le broker de l'hôte associe chaque joueur relayé à son adresse locale et envoie `assign 127.0.0.1:<port> <équipe>`, ou `assign self <équipe>` pour l'hôte lui-même ;
  - `sv_ranked.c` (moteur) impose `jointeam N` côté serveur, puis la sélection automatique de la classe (`joinclass 5`) ;
  - pendant un match ranked, `jointeam` et `chooseteam` sont refusés (« Teams are set by the matchmaking ») ;
  - le client n'affiche plus les menus d'équipe et de classe quand `mm_inmatch` vaut 1.
- **Échauffement** : l'hôte exécute `mm_server.cfg`, puis `mm_warmup.cfg` (16 000 $, achat permanent, sans freeze time ni tir allié). Un message indique toutes les 20 s le nombre de joueurs prêts. Quand tous les joueurs attendus sont dans leur équipe, ou après 3 minutes avec au moins 2 joueurs, le moteur réapplique `mm_server.cfg`, lance `sv_restart 3` et annonce « the match is LIVE ».
- **Sortie d'un match ranked** : l'abandon est enregistré (`ranked_flush`), le jeu quitte le lobby, coupe le relais et l'état revient à READY.
- **Testé en solo** :
  - carte tirée parmi Nuke et Train → de_train ;
  - équipe T imposée sans menu, échauffement puis LIVE, `chooseteam` refusé ;
  - abandons signés et chaînés (979 puis 958), ELO 979 relu par le broker ;
  - données de test déplacées dans `_to_delete/ranked_test2`.

### J5 — Matchmaking, étape 6 : reconnexion, perte de l'hôte, confiance d'hôte (28/11/2026)
- **Reconnexion (5 min)** pour un joueur qui n'héberge pas :
  - au « match trouvé », le broker écrit `cstrike/ranked/active_match.txt`, signé : lobby, hôte, carte, équipes, échéance et pulsation ;
  - s'il quitte la partie (volontairement, par perte de connexion, ou en fermant le jeu ou le PC), une fenêtre de 300 s s'ouvre ; pour un jeu fermé, elle part de la dernière pulsation (rafraîchie toutes les 30 s en jeu, +30 s de marge) ;
  - l'onglet RANKED affiche **RECONNECT** avec le temps restant (bouton, panneau, badge) ; `mm_reconnect` relance le processus auxiliaire si besoin et contacte l'hôte directement par le relais, sans repasser par le lobby ;
  - l'hôte accepte les joueurs de la liste du match même s'ils ont quitté le lobby ; un joueur revenu retrouve le même port local, donc la même adresse, et son équipe est réappliquée (nouvel identifiant de client) ;
  - à l'échéance, le broker envoie `abandon` et le client enregistre l'abandon depuis l'instantané ; une recherche est refusée tant qu'un match est en cours ou en attente de reconnexion ;
  - l'abandon n'est plus enregistré automatiquement à la sortie ou au démarrage : c'est le broker qui tranche.
- **Perte de l'hôte (constat collectif)** :
  - le moteur repère une déconnexion venue du serveur (`svc_disconnect` ou délai dépassé) pendant un match ranked ;
  - le processus auxiliaire, resté dans le lobby pendant tout le match, publie alors `lost=1` ;
  - si l'hôte a quitté le lobby, ou si la majorité des autres joueurs a aussi perdu le serveur (au moins 2), c'est une **faute de l'hôte** ; sinon, au bout de 15 s, c'est notre connexion et la fenêtre de reconnexion s'applique ;
  - en cas de faute de l'hôte, le match est **annulé** pour les joueurs : ligne `X` (CANCELLED), hors statistiques, sans pénalité, avec **+3 ELO** seulement pour l'équipe adverse de l'hôte. Ses coéquipiers ne gagnent donc rien à un départ volontaire de l'hôte.
- **L'hôte qui quitte avant la fin** prend un abandon normal (−21).
- **Fin normale** : le client signale la fin à l'intermission (`mm_matchdone`), l'hôte ferme son serveur 10 s plus tard, et personne n'est pénalisé.
- **Confiance d'hôte** (`cstrike/ranked/hosts.txt`, signé, tenu par chaque **témoin**, jamais par l'hôte lui-même) :
  - **+10 ms** par match cassé, **−5 ms** par match hébergé jusqu'au bout ;
  - pendant la recherche, chaque joueur publie ce qu'il sait des membres du lobby (donnée `rep`) ;
  - à l'élection, la pénalité retenue pour un candidat est la plus haute rapportée ; elle ne sert qu'à départager les candidats sous la limite de ping ;
  - à partir de 30 ms (3 incidents non rachetés), le candidat ne devient hôte que s'il n'y a personne d'autre.
- **Testé en solo**, avec des fichiers de match signés fabriqués pour l'occasion :
  - RECONNECT avec décompte, puis abandon à l'échéance (stats de l'instantané reprises) ;
  - `ranked_void` → CANCELLED +0, hors statistiques ;
  - jeu fermé en match depuis plus de 5 min → abandon dès le démarrage ;
  - les données de test sont dans `_to_delete/ranked_test3`.
  À valider à deux : reconnexion réelle, constat collectif, et confiance d'hôte.
- **Format MR12 (28/11/2026)** : `mm_server.cfg` passe à `mp_maxrounds 24` et `mp_winlimit 13` (premier à 13). Le panneau MATCHMAKING affiche « MR12 ». La config fait partie de l'empreinte de version, donc les deux joueurs doivent avoir la même (pack mis à jour).

### J5 — Matchmaking, étape 7 : sous-menus RANKED et groupe d'amis (28/11/2026)
- **Onglets dans RANKED** : MATCHMAKING (bouton de recherche, état, cartes, panneau PARTY), PROFILE (rang, ELO, 10 statistiques, forme récente, barres d'ELO des derniers matchs) et HISTORY (10 derniers matchs : date, carte, camp, résultat, score, K/D, ELO, variation). Le classement reste stocké en local (historique signé).
- **Groupe (party)** via un lobby Steam invisible (AppID 480, Spacewar, 5 places) :
  - le processus auxiliaire du broker démarre dès l'ouverture de la page RANKED (`mm_presence`) et reste actif ; il publie la présence Steam `cstest` ;
  - la liste FRIENDS IN GAME montre les amis Steam en ligne qui ont le jeu ouvert ; INVITE crée le groupe si besoin et marque l'invitation dans le lobby (`inv_<steamid>`) ;
  - l'invité la reçoit en ≤ 4 s (son, badge « PARTY INVITE » dans la barre du haut, bandeau JOIN / IGNORE dans le panneau) ;
  - le chef lance la recherche avec ses cartes et réglages et l'ELO moyen du groupe ; les membres suivent automatiquement le chef dans le lobby de match ; le chef annule pour tout le groupe ;
  - à l'élection, les membres d'un groupe sont placés dans la même équipe (groupes placés en premier dans l'équipe la moins chargée en ELO, puis les joueurs seuls).
- Commandes console : `mm_presence`, `mm_party_invite <steamid64>`, `mm_party_accept`, `mm_party_decline`, `mm_party_leave` ; cvars en lecture seule `mm_party`, `mm_friends`, `mm_invite`.
- Testé en solo : onglets, panneau PARTY, recherche puis annulation (l'auxiliaire reste actif). L'invitation entre deux comptes reste à tester avec un ami.

### J6 — Bêta : lanceur CS:OPS et mises à jour automatiques (28/11/2026)
Le lanceur `CSOPS.exe` (« Counter-Strike: ONE POINT SIX ») (source : `tools/launcher/launcher.c`, C/Win32 sans dépendance) remplace `Installer.bat` et `Jouer.bat` pour les joueurs :
- **Installation** : trouve le Half-Life Steam (registre Steam + `libraryfolders.vdf`, sinon le joueur choisit le dossier) et le copie dans `game\` à côté du lanceur ; le dossier Steam n'est jamais modifié. Testé : 4,2 Go copiés en 28 s.
- **Mises à jour** : lit un manifeste (`update_url=` dans `launcher.cfg`), compare le SHA-256 de chaque fichier du client et ne télécharge que ce qui a changé ; chaque fichier est vérifié avant de remplacer l'ancien (téléchargement en `.dl`, puis remplacement). Un fichier supprimé ou abîmé est réparé au lancement suivant. Si le jeu est ouvert, il demande de le fermer.
- **Auto-mise à jour** : le lanceur se remplace lui-même (`CSOPS.exe.old`) et redémarre. Testé : 1.0.0 → 1.0.1 ; version actuelle 1.1.0 (renommage CS:OPS).
- **JOUER** : démarre Steam si besoin, le broker et le jeu (`-log`), puis se ferme.
- **Journaux de bug** : crée `csops-journaux-<date>.zip` sur le bureau (launcher.log, steam-broker.log, engine.log, fichiers ranked, infos Windows/versions) et l'ouvre dans l'Explorateur.
- **Règles** : règles de la bêta (fair-play, format MR12, cartes, confirmation, groupe, reconnexion et abandons, classement local signé).
- **Nouveautés** : les lignes `note` du manifeste s'affichent dans le lanceur.

Publication d'une version (outil `tools/release/make_release.py`, liste des fichiers dans `tools/release/files.txt`, uniquement nos fichiers, aucun fichier Valve) :
```
python3 tools/release/make_release.py --game game --out release --version 0.6.2 --notes tools/release/notes.txt --launcher tools/launcher/CSOPS.exe
```
Le dossier `release/` (manifest.txt, files/, CSOPS.exe, ~60 Mo) est ce qu'on publie. Hébergement prévu : un dépôt GitHub **public** (le lanceur lit `https://raw.githubusercontent.com/<compte>/cs-ops/main/release/manifest.txt`) ; publier une mise à jour = régénérer `release/` puis `git commit` + `git push`. Le dépôt ne contient que nos sources, patches, outils et `release/` ; `game/` reste ignoré. En attendant, le pack bêta embarque `release/` et pointe dessus en local.

Le téléchargement HTTPS (WinHTTP, proxy système) a été vérifié sur un fichier GitHub public ; le flux complet en ligne sera vérifié dès que le dépôt existera.

Dépôt public : **https://github.com/supakops/cs-ops** (créé le 28/11/2026). Le lanceur lit par défaut `https://raw.githubusercontent.com/supakops/cs-ops/main/release/manifest.txt` ; `launcher.cfg` reste possible pour pointer ailleurs (dossier local, autre serveur). Le lanceur est aussi proposé dans les Releases GitHub.

**Clé de signature ELO non publiée** : dans le dépôt, `tools/steam-broker/ranked_sig.h` et les copies présentes dans `patches/` contiennent une clé factice (`PUBLIC PLACEHOLDER`). La vraie clé reste dans la copie locale d'Alan et dans les DLL compilées. Pour compiler une version compatible, remplacer les deux tableaux `a` et `b` de `rsig_key` par les valeurs privées.
