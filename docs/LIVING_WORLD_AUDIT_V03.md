# Living World — audit de stabilité, compatibilité et non-régression (v0.3) + remédiation v0.4

| | |
|---|---|
| Révision auditée | `living-world/engine-v0.2` @ `60ed2c1` (= `lw-engine-v0.3.1`) |
| Référence | `master` @ `7beed6d` (GTA Reversed d'origine) |
| Date | 2026-12-19 |
| Auditeur | Claude (écritures) — contre-audit ChatGPT en lecture seule |
| Branche | `living-world/audit-v0.3` |

> **Limite fondamentale.** Aucun essai en jeu n'a été possible : l'environnement de
> l'audit est Linux, sans GTA San Andreas ni Windows interactif. Tout ce qui est
> marqué « validé automatiquement » l'est par compilation MSVC (GitHub Actions),
> par tests unitaires portables ou par lecture de code. **Rien dans ce rapport ne
> constitue une validation en jeu.**

---

## 1. Conclusions

1. **Le moteur d'origine est presque intact.** Sur 410 fichiers modifiés depuis
   `7beed6d`, seuls **4 fichiers natifs** de GTA Reversed changent :
   `CarAI.cpp`, `TaskComplexDrivePointRoute.cpp`, `DebugModules.cpp` et `DebugModules.h`.
   S'y ajoutent deux workflows CI (concurrence) et un nouveau fichier d'outillage
   (`DebugStateFileIO`). Tout le reste est additif : `source/extensions/LivingWorld`
   (74 fichiers, environ 14 600 lignes de C++), six modules F7, des tests, de la
   documentation, des outils, des assets générés et le launcher. Living World ne pose
   **aucun hook** (pas de `RH_ScopedInstall`) et ne définit **aucune structure native ni
   adresse mémoire**.
2. **Deux fonctions natives changent de comportement pour tout le jeu, Living World
   actif ou non** (LW-001, LW-002). Les deux corrigent probablement des défauts hérités
   du moteur ou du jeu, mais elles s'écartent du comportement d'origine sans garde de
   compilation. **Un essai en jeu est requis avant la fusion dans `master`.**
3. **Il n'existe pas de vrai « Living World désactivé ».** Les six modules sont toujours
   enregistrés et leur `Update()` tourne à chaque image rendue. Ils tournent même hors
   partie (menu principal, pause), puisque l'appel passe par `UIRenderer::DrawLoop`
   (LW-003, LW-006). Par défaut, tous les automatismes sont éteints : en mode passif, les
   modules ne touchent à aucune entité. Il manque un interrupteur global et un mode sans
   échec.
4. **La persistance n'est pas liée aux sauvegardes du jeu** (LW-004). Les données Living
   World sont dans `DebugModules.json`, partagé entre tous les emplacements de
   sauvegarde : charger une autre partie conserve maisons, garages et économie. C'est le
   principal risque fonctionnel avant le premier essai.
5. **La gestion des entités est soignée.** Tous les pointeurs vers des PNJ, véhicules et
   objets conservés d'une image à l'autre passent par des références enregistrées.
   La compaction des tableaux réenregistre chaque emplacement. Les classes qui les
   portent interdisent copie et déplacement. Les tableaux sont de taille fixe. Les
   propriétaires d'origine (`CreatedBy`, vitesse) sont restaurés à la libération.
   Aucune fuite, double libération ni pointeur pendant n'a été trouvé à la lecture ou
   par ASan, UBSan et LSan sur les 50 tests portables compilables avec sanitizers.
6. **Le launcher avait quatre défauts sérieux, corrigés sur cette branche**
   (LW-013 à LW-016) :
   - aucune validation de l'exécutable ;
   - `dinput8.dll` pris à tort pour un ASI loader ;
   - aucune reprise après une interruption brutale ;
   - aucune sauvegarde de `DebugModules.json`.
7. **Verdict.** Living World peut être essayé en jeu **sur une copie du dossier du jeu**,
   en suivant le protocole de la section 10. La PR #1 ne doit pas être fusionnée dans
   `master` avant :
   - les essais en jeu A/B des scénarios de la section 7 ;
   - une décision sur LW-001 et LW-002 (garder, garder sous `FIX_BUGS`, ou revenir au
     comportement d'origine) ;
   - la correction de LW-003, LW-004 et LW-006.

Aucune refonte n'a été lancée. Seuls les correctifs du launcher, outil hors moteur,
sont appliqués sur cette branche.

---

## 2. Comparaison avec `7beed6d`

### 2.1 Fichiers natifs modifiés

| Fichier | Fonction d'origine | Modification | Changement de comportement | Risque | Tests |
|---|---|---|---|---|---|
| `source/game_sa/CarAI.cpp` — `CCarAI::TellCarToFollowOtherCar` (0x41C960) | Donne à un véhicule la mission « suivre un autre véhicule » | 1) retour immédiat si `follower`/`toFollow` nul ou identiques ; 2) `SafeCleanUpRef` de l'ancienne cible avant remplacement ; 3) distance bornée à 0–255 (`ClampFollowDistance`) au lieu d'un cast `uint8` | Global (police, gangs, scripts, Living World). 1) supprime un crash possible ; 2) corrige une référence restée enregistrée sur l'ancienne cible (à sa destruction, le jeu aurait mis à nul la *nouvelle* cible) ; 3) un rayon > 255 ne boucle plus modulo 256 | Faible | `FollowSafety` couvert par `ConvoyManagerTests` ; aucun test natif possible hors jeu |
| `source/game_sa/Tasks/TaskTypes/TaskComplexDrivePointRoute.cpp` — `CreateNextSubTask` (0x63CF90), `CreateTaskForCurrentPoint` | Conduite d'un PNJ le long d'une `CPointRoute` | Bornes vérifiées (`HasRoutePoint`, `AdvanceRoutePoint`) | Global. Avec le code inversé d'origine (`m_currPtIdx++ == N`), une sous-tâche de trop était créée vers `m_Entries[N]`, hors des points valides. Désormais la route s'arrête après le dernier point, et une route vide ne crée plus de tâche | **Moyen** : écart de fidélité au binaire, à confirmer contre 0x63CF90 et en jeu (scripts utilisant des routes de points) | `RouteSafety` testé (`RuntimeTests`) ; pas de test natif |
| `source/toolsmenu/DebugModules/DebugModules.cpp/.h` | Menu F7 : création des modules, `Update()` par image, sérialisation `DebugModules.json` toutes les 5 s | 1) enregistrement de 6 modules Living World ; 2) sérialisation fusionnée : relecture du fichier, conservation des clés inconnues, écriture atomique avec `.bak`, blocage si le fichier est corrompu | 1) voir LW-003/LW-006 ; 2) plus de perte de données en cas de JSON corrompu (l'original copiait puis réécrivait un fichier vide), mais deux écritures synchrones toutes les 5 s (LW-005) | Moyen (performances) | `DebugStateIOTests` (portable) |
| `.github/workflows/build.yml`, `static-analysis.yml` | CI | Groupe de concurrence annulant les révisions obsolètes des branches `living-world/*` | Aucun sur le jeu ; autres branches inchangées | Nul | — |

### 2.2 Le jeu quand Living World est inactif

| Élément | Constat |
|---|---|
| Hooks | Aucun hook ajouté. Les deux fonctions modifiées sont des hooks d'origine de GTA Reversed et s'appliquent à tout le jeu. |
| Modules | Les six modules sont créés au démarrage d'`UIRenderer`. Chaque image rendue appelle leur `Update()`, menu F7 ouvert ou fermé, en partie, au menu principal (`FrontendIdle`) et en pause. |
| Automatismes | Tous les drapeaux sont à `false` par défaut (`m_ObserveWanted`, `m_AutoPets`, `m_AutoClean`…). Sans action du joueur dans F7, aucune entité n'est créée, modifiée ou réservée. |
| Travail résiduel par image | Horloges et compteurs (`SharedHqConvoyOrder().Tick`, `m_World.Tick`), purge des références nulles, lecture de `FindPlayerPed()`. Aucune énumération de pool hors de l'interface. |
| Fichiers | `DebugModules.json` contient en plus les états Living World ; il est réécrit toutes les 5 s, comme dans l'original, mais plus lourdement. |

**Conclusion :** sans action dans F7, le comportement du jeu ne diffère de l'original
que par LW-001 et LW-002. Il n'existe pas encore de moyen de démarrer le moteur sans
les modules Living World (voir LW-006).

### 2.3 Problèmes hérités du moteur, distincts de Living World

| Id | Description | Statut |
|---|---|---|
| GR-001 | GTA Reversed exige l'exécutable **Compact** (5 189 632 octets) ; tout autre exe provoque des « crashs aléatoires » (README). Le DLL ne le vérifie pas lui-même. | Hérité ; le launcher le vérifie désormais (LW-013) |
| GR-002 | Inversion probable de 0x63CF90 avec post-incrément : une sous-tâche de conduite vers un point hors route. | Hérité ; modifié par Living World (LW-001) |
| GR-003 | `TellCarToFollowOtherCar` remplace une cible enregistrée sans désenregistrer l'ancienne : comportement du jeu original (ou de l'inversion). | Hérité ; corrigé par Living World (LW-002) |
| GR-004 | La lecture d'un `DebugModules.json` corrompu le copiait puis l'écrasait par un état vide. | Hérité ; corrigé par Living World |
| GR-005 | Le menu de debug F7 est un outil de développement : `UIRenderer` peut être recréé à chaud (bouton ImGui « reinit »), ce qui détruit et recrée tous les modules en cours de partie. | Hérité ; impact Living World : LW-009 |
| GR-006 | GTA Reversed n'est pas entièrement inversé ; certaines fonctions peuvent être basculées entre code inversé et code original (Hooks F7). Les instabilités de fonctions inversées existent indépendamment de Living World. | Hérité |

---

## 3. Audit du moteur C++

| Point | Méthode | Résultat |
|---|---|---|
| Pointeurs persistants vers des entités | Recherche de tous les membres `CPed*`/`CVehicle*`/`CObject*`/`CEntity*` et de leurs tableaux ; lecture de chaque enregistrement | 7 détenteurs (`ConvoyManager::m_Vehicles`, `HouseGuestManager::m_Guests`, `Tracked::vehicle`, `m_ProgressBody`, `OwnedProp::object`, `HouseholdBinding::object`, `m_BoundObject`), tous par `SafeRegisterRef`, avec 10 enregistrements et 17 nettoyages. La compaction du convoi désenregistre puis réenregistre chaque emplacement. Les props vérifient que la référence est réellement inscrite (`m_pReferences`) avant usage. |
| Copie et déplacement | `= delete` sur `ConvoyManager`, `HouseGuestManager`, `VehicleSessionBindings`, `FleetBindings`, `EstateStaffRoster`, module Véhicule ; modules détenus par `unique_ptr` ; tableaux `std::array` fixes | Conforme |
| Création et destruction d'entités | `new CObject` (props) → `CWorld::Add`, suppression seulement si encore « à nous » (`IsEstateOwnedCandidate`, sans feu) ; `CPopulation::AddPed/RemovePed` (invités, corps) ; marge de pool vérifiée (objets > 32 libres, PNJ > 16) | Conforme. À valider en jeu : chargement d'une sauvegarde avec props ou invités présents. |
| Propriété des entités | `PED_GAME_MISSION` ou `MISSION_VEHICLE` posé pendant une activité, valeur d'origine mémorisée et restaurée (`ReleaseVehicle`, `Release` des invités) | Conforme à la lecture ; restitution à la destruction du module : LW-009 |
| Pointeurs nuls | `FindPlayerPed()`, conducteurs et véhicules vérifiés avant usage dans tous les `Update()` lus | Pas de défaut trouvé |
| Tableaux | Indices bornés (`HasRoutePoint`, `index < Floors`, `MaxTracked`…) ; clang-tidy (bugprone, clang-analyzer) : 2 avertissements « optional non vérifié » dans `EstateLiftPolicy.h`, faux positifs (garde `m_Landings[i]` juste avant) | Conforme |
| Fuites, doubles libérations | ASan + UBSan + LSan (GCC) sur les tests portables | **50/51 réussis, aucune erreur mémoire** ; le 51ᵉ ne compile pas sous sanitizer (LW-012), il passe sans sanitizer |
| ABI x86 et structures natives | Aucun `VALIDATE_SIZE`/offset ni adresse dans Living World ; accès natifs par l'API de GTA Reversed | Pas de risque d'ABI introduit. Les avertissements clang `class/struct` viennent uniquement des stubs de test. |
| Hooks | Aucun hook Living World | Pas de conflit de hooks possible |
| Initialisation et destruction | Modules construits avec `UIRenderer` ; destructeurs : libération du convoi, des invités et des props ; sérialisation finale dans `~DebugModules` | Ordre de destruction en fin de processus à valider en jeu (fermeture du jeu), voir LW-009 |
| Unity / NoUnity | `check_unity_duplicates.py` en CI ; 4 builds Windows verts sur `60ed2c1` | Conforme |
| Erreurs et exceptions | JSON : `try/catch` autour de la lecture et de l'écriture, blocage protecteur ; données invalides → modules en lecture seule (`m_ReadOnly`, `m_GarageReadOnly`, `m_DirectorReadOnly`) | Conforme ; tests de données invalides présents (codecs, `DebugStateIO`) |

---

## 4. Audit fonctionnel par module

Légende de l'implémentation :
- **Natif** : agit réellement sur le moteur (PNJ, véhicules, objets, tâches, autopilote).
- **Simulé** : état ou registre interne à Living World, sans effet sur le monde.
- **Prototype** : données ou assets hors jeu, non chargés par le moteur.
- **Absent** : non implémenté.

| # | Module | Natif | Simulé | Prototype / absent | Statut |
|---|---|---|---|---|---|
| 1 | Chauffeur personnel | Recrue conductrice placée au volant (`CTaskComplexEnterCarAsDriver`), CJ passager, conduite par autopilote vers le waypoint | État du service, refus contextuels | — | Validation en jeu nécessaire |
| 2 | Convois et escortes | `TellCarToFollowOtherCar`, `MISSION_VEHICLE`, vitesses, promotion d'un nouveau leader, voitures et motos seulement | Ordre de convoi QG | — | Validation en jeu nécessaire |
| 3 | GPS et navigation | Lecture du waypoint radar, rejet des distances NaN, négatives ou infinies, interruption de trajet | — | Pas de calcul d'itinéraire propre (autopilote du jeu) | Validé automatiquement (logique) ; validation en jeu nécessaire |
| 4 | Garages et flotte | Liaison de session aux voitures réelles (références) | **Registre** : « ne stocke ni ne fait réapparaître de vraies voitures » | Pas de garage persistant de véhicules réels | Prototype incomplet |
| 5 | Ateliers et interactions véhicules | Portières, vitres, pneus, réparations, peinture, verrouillage, moteur, phares (API `CDamageManager`/`CAutomobile`) ; corps chargés ou déposés (`RemovePed`/`AddPed`) ; armes et argent du joueur | Inventaire du coffre (volumes) | Cargaison perdue au rechargement (session) | Validation en jeu nécessaire |
| 6 | Gangs et recrutement | Lecture du groupe natif de CJ | Contrats de lieutenants | Recrutement : celui du jeu d'origine | Risque potentiel (IA de groupe, §5) |
| 7 | Lieutenants et QG | Réunions et routines : tâches `GoTo`, `StandStill`, `Chat` | Registre des lieutenants et des QG | — | Risque potentiel |
| 8 | Propriétés et économie | — | **Grand livre fictif** | — | Validé automatiquement (simulation) |
| 9 | Maisons, villas, manoirs | Props `CObject` de session avec collision, invités PNJ, ascenseur (téléportation de CJ entre paliers) | Foyer, villas (données), vie domestique | Manoir 3D : assets générés **non chargés** | Validation en jeu nécessaire ; manoir = prototype |
| 10 | Personnel et routines | Tâches temporisées sur PNJ proches du QG (sondage espacé) | Planning | — | Risque potentiel |
| 11 | Police et urgences | **Lecture seule** du niveau de recherche | Grand livre de preuves fictif | Pas d'action sur la police native | Validé automatiquement (simulation) |
| 12 | Forces spéciales | — | Sites et agences fictifs, prototype de Director | Pas d'unités en jeu | Prototype incomplet |
| 13 | Bâtiments et intérieurs | Observation de portes natives | Codec d'état des objets de bâtiment | Intérieurs de commissariat : maquettes générées **non chargées** | Prototype incomplet |
| 14 | Mobilier et objets interactifs | Liaison aux objets natifs proches (lecture et état) | État de 256 objets du foyer | Props générés non chargés | Validation en jeu nécessaire |
| 15 | Portes, ascenseurs, éclairage | Portes : observation ; ascenseur : téléportation ; lumières de props | Horloge du foyer | Pas d'éclairage natif dynamique | Validation en jeu nécessaire |
| 16 | Modèles 3D, textures, collisions | — | — | 251 paires DFF/COL3 et meshes **générés par scripts**, aucun chargement par le moteur ; aucun fichier GTA | Prototype incomplet |
| 17 | Missions et événements | — | Contrats « free roam » du Director (état) | Pas de missions natives ; activités bloquées pendant les missions d'origine | Prototype incomplet |
| 18 | Sauvegardes et persistance | — | `DebugModules.json` (écriture atomique, `.bak`, lecture seule si corrompu) | **Non lié aux sauvegardes natives** (LW-004) | Défaut confirmé |
| 19 | Interface F7 | Fenêtres ImGui | — | — | Validé automatiquement (compilation) |
| 20 | Launcher et mises à jour | — | — | — | Validé automatiquement (37 tests) ; lancement réel : validation en jeu nécessaire |

### Matrice de compatibilité (modules actifs en jeu)

`G` = coordonnés par une garde explicite · `I` = indépendants · `R` = risque à valider
en jeu · `—` = sans objet.

| | Chauffeur | Convoi | Garage | Atelier | Gangs | QG / lieut. | Maison / invités | Personnel | Police (lecture) | Missions d'origine |
|---|---|---|---|---|---|---|---|---|---|---|
| **Chauffeur** | — | G¹ | G² | G³ | R⁴ | G⁵ | G⁶ | G⁵ | G⁷ | G⁸ |
| **Convoi** | G¹ | — | G² | G³ | I | G⁵ | G⁶ | I | G⁷ | G⁸ |
| **Garage** | G² | G² | — | G⁹ | I | I | I | I | I | G⁸ |
| **Atelier** | G³ | G³ | G⁹ | — | I | I | I | I | G⁷ | G⁸ |
| **Gangs** | R⁴ | I | I | I | — | R⁴ | R⁴ | I | I | R¹⁰ |
| **QG / lieut.** | G⁵ | G⁵ | I | I | R⁴ | — | G⁶ | G⁵ | G⁷ | G⁸ |
| **Maison / invités** | G⁶ | G⁶ | I | I | R⁴ | G⁶ | — | G⁶ | G⁷ | G⁸ |
| **Personnel** | G⁵ | I | I | I | I | G⁵ | G⁶ | — | G⁷ | G⁸ |
| **Police (lecture)** | G⁷ | G⁷ | I | G⁷ | I | G⁷ | G⁷ | G⁷ | — | I |
| **Missions d'origine** | G⁸ | G⁸ | G⁸ | G⁸ | R¹⁰ | G⁸ | G⁸ | G⁸ | I | — |

1. Pont `SharedChauffeurService` : `convoyActive`, `directorBusy`.
2. Un véhicule piloté par le joueur ou un PNJ vivant n'est jamais repris ; garage et convoi refusent les véhicules non routiers.
3. `IsKeptForCargo` : une voiture qui transporte une cargaison reste « sûre » et protégée.
4. Les recrues de CJ restent sous `CPedGroupIntelligence`, qui peut leur réattribuer des tâches.
5. `HouseContextReady`, `IsHouseActorReserved` : un acteur réservé par une routine active n'est pas réutilisé.
6. `PropContext`, `HouseTaskGate` : maison bloquée pendant une réunion ou un transport.
7. Toute activité exige un niveau de recherche nul.
8. `CTheScripts::IsPlayerOnAMission()` arrête ou refuse les activités.
9. Liaisons de session et propriété `MISSION_VEHICLE` partagées.
10. Une mission d'origine peut utiliser les recrues de CJ pendant qu'une tâche Living World temporisée (≤ 8 s) est encore active.

---

## 5. Conflits entre intelligences artificielles

| Conflit | Mécanisme actuel | Évaluation |
|---|---|---|
| IA d'origine ↔ Living World | Tâches posées en `TASK_PRIMARY_PRIMARY` (chauffeur, invités, routines, réunions). L'IA de groupe agit en `TASK_PRIMARY_DEFAULT` (priorité inférieure). | La tâche Living World l'emporte tant qu'elle dure ; ensuite le jeu reprend le contrôle. Une interruption par événement (choc, tir) reste possible par conception. **R** |
| Chauffeur ↔ convoi | Un seul service actif ; le convoi est mis en attente pendant le service | **G** |
| Lieutenants ↔ membres de gang | Mêmes PNJ (groupe de CJ) ; `ClassifyHouseTask` (suiveur / invité / joueur) | **R** : pas de verrou de propriétaire unique entre modules au-delà des garde-fous de contexte |
| Personnel ↔ routines | `IsHouseActorReserved`, sondage espacé (`Poll`) | **G** |
| Police ↔ missions d'origine | Police en lecture seule | Pas de conflit |
| Activités domestiques ↔ ordres du joueur | Annulation si CJ s'éloigne (> 2,5 m), monte en véhicule, se fait rechercher ou si une mission commence | **G** |
| Restitution au moteur | `ReleaseVehicle` (`CreatedBy`, vitesse), `Release` des invités, nettoyage des références | Conforme à la lecture. Les tâches déjà posées ne sont pas annulées au début d'une mission ; elles expirent seules (≤ 8 s, séquences un peu plus longues). **R mineur** |

Recommandation : un registre central de propriété des PNJ et véhicules Living World
(un seul module propriétaire, transfert explicite, restitution unique). C'est une
refonte ; elle n'est donc pas engagée sans accord.

---

## 6. Performances

**Aucun FPS n'a été mesuré** : le jeu ne tourne pas dans cet environnement.

| Source | Constat | Coût estimé (non mesuré) | Budget proposé |
|---|---|---|---|
| `Update()` des 6 modules | Chaque image rendue, en partie et au menu | Mode passif : quelques compteurs, très faible | Passif ≤ 0,1 ms par image ; actif ≤ 1 ms |
| Énumération des pools | PNJ, véhicules et objets uniquement à la demande de l'interface (boutons, fenêtre ouverte : `RenderCityLife` parcourt le pool de PNJ à chaque image fenêtre ouverte) | Faible, sauf fenêtre ouverte en continu | ≤ 1 parcours / 250 ms, fenêtre ouverte comprise |
| Chargements synchrones | `CStreaming::LoadAllRequestedModels` dans `HouseGuestManager.cpp:140` et `VehicleWorkshop.cpp:45`, sur action du joueur | Saccade possible au clic ; vide aussi toute la file de streaming | Requête asynchrone + nouvel essai (LW-007) |
| Sérialisation | Toutes les 5 s : lecture et parsing complet, `dump(2)`, copie `.bak` puis écriture atomique, avec `MOVEFILE_WRITE_THROUGH` deux fois, même sans changement | Saccade disque possible toutes les 5 s, surtout sur HDD (LW-005) | Écriture seulement si l'état change, ≥ 30 s, hors thread principal |
| Accumulation d'entités | Plafonds : 24 invités, 16 véhicules suivis, 16 sépultures, `MaxOwnedProps` props, 256 objets du foyer, marges de pool | Bornée | Conserver les plafonds |
| Activités simultanées | Routines et réunions espacées par `Poll` | Faible | — |

**Mesures reproductibles proposées.** Le moteur embarque Tracy (`ZoneScoped` est déjà
utilisé dans `UIRenderer`).
- Ajouter `ZoneScopedN("LW::<Module>::Update")` dans chaque module, et une zone autour
  de `DoSerializeModules`.
- Comparer, sur une même sauvegarde, une même trajectoire et 5 minutes : l'ASI `7beed6d`
  sans Living World, Living World en mode passif, puis chaque fonctionnalité active seule.
- Exporter p50 / p95 / p99 du temps d'image et de chaque zone.

---

## 7. Compatibilité avec GTA San Andreas : scénarios

Aucun de ces scénarios n'a été exécuté. Chaque essai se fait en A/B : même sauvegarde,
ASI de `7beed6d` puis ASI Living World.

| Scénario | Risque identifié (lecture du code) | Critère de réussite |
|---|---|---|
| Démarrage, menu principal | Modules créés avec `UIRenderer` ; `Update()` tourne au menu (LW-003) | Démarrage et menu identiques au A ; journal sans erreur Living World |
| Nouvelle partie | États Living World d'une partie précédente conservés (LW-004) | À documenter |
| Chargement d'une sauvegarde | Idem ; références de session nullifiées par le jeu | Pas de crash ; aucun prop ni invité fantôme |
| Missions d'origine | Activités bloquées en mission ; LW-001 (routes de points) | 3 missions avec véhicules scriptés terminées comme en A |
| Cinématiques | Pas de garde spécifique (mission active la plupart du temps) | Pas de PNJ Living World visible ou bloquant |
| Circulation et population | Invités en `PED_GAME_MISSION`, marge de pool | Densité identique en mode passif |
| Conduite et collisions | LW-002 (suivi de véhicule) | Poursuites de police et suivis scriptés identiques |
| Combat, recherche | Police en lecture seule | Identique |
| Changements d'intérieur | Props et invités liés à l'`AreaCode`, nettoyés au changement | Aucun objet résiduel |
| Streaming | Chargements synchrones (LW-007) | Pas de saccade > 100 ms hors clic |
| Mort, réapparition de CJ | Activités annulées si CJ meurt | Pas de tâche ni véhicule bloqué |
| Sauvegarde native, fermeture | Sérialisation finale ; destructeurs des modules (LW-009) | Fermeture sans crash ; `DebugModules.json` valide |

---

## 8. Launcher

| Point | Avant | Après (cette branche) |
|---|---|---|
| Identification de l'exe | Présence de `gta_sa.exe` seulement | Taille exacte 5 189 632 octets **et** en-tête PE x86 (machine 0x014C). Refus de l'installation et du lancement sinon ; contournement explicite `--allow-incompatible-exe` avec avertissement. *Une empreinte SHA-256 de l'exe Compact n'est pas connue de façon vérifiable ; elle n'a pas été inventée.* |
| Architecture | — | PE i386 exigé ; une DLL de loader 64 bits n'est pas reconnue |
| ASI loader | `dinput8.dll` comptait comme loader, alors que celui de `contrib/plugins.zip` est un *mouse fix* | Silent (`vorbisFile.dll` + `vorbisHooked.dll`) ou DLL proxy x86 contenant la signature d'un ASI loader ; note explicite sur le mouse fix |
| Chargement effectif | Non vérifié | Après lancement : attente de l'écriture de `logs/log.log` par `gta_reversed.asi` (45 s) |
| Autres plugins | Ignorés | Listés (`scripts/*.asi`, `*.asi` à la racine), signalés comme non testés ensemble |
| Jeu en cours | `tasklist` (Windows) | Inchangé ; un fichier verrouillé fait échouer l'écriture atomique, puis la sauvegarde est restaurée |
| Intégrité et provenance | Manifeste, SHA-256, `SHA256SUMS`, attestation GitHub | Inchangé ; le launcher ne vérifie pas lui-même l'attestation (LW-019) |
| Transaction et reprise | Retour arrière seulement sur exception Python | Journal `LivingWorld/transaction.json` ; au démarrage suivant, toute opération interrompue (coupure, arrêt forcé) est annulée ou terminée depuis sa sauvegarde ; nettoyage des `*.lwtmp` |
| Configurations et sauvegardes | `gta-reversed.ini` préservé ; sauvegardes du jeu (Documents) jamais touchées | En plus, `DebugModules.json` et son `.bak` sont copiés dans chaque sauvegarde ; restauration seulement sur demande (`--include-debug-state`) |
| Permissions | Écritures limitées à `scripts/*.asi|pdb|ini` et `LivingWorld/` | Inchangé ; un dossier protégé (Program Files) donne une erreur claire |

Tests : **37 tests** (30 + 7 nouveaux), dont une coupure simulée au milieu de
l'installation, une restauration interrompue, un exe incompatible, un loader 64 bits,
le mouse fix et les données Living World non annulées par défaut.

---

## 9. Mode sans échec et diagnostic (propositions)

| Besoin | Proposition | Coût |
|---|---|---|
| Désactiver Living World | Interrupteur global : variable `LW_DISABLE=1` ou fichier `LivingWorld/disabled`, lu dans `DebugModules::CreateModules()` ; si présent, les 6 modules ne sont pas créés. Le jeu tourne alors comme `7beed6d`, LW-001 et LW-002 exceptés. | Faible |
| Activation par module | Clé `LivingWorld.enabledModules` dans `DebugModules.json` | Faible |
| Mode de compatibilité | `LW-001` et `LW-002` derrière `FIX_BUGS` ou un drapeau de configuration (comportement d'origine possible) | Faible |
| Mode sans échec | Si le dernier démarrage n'a pas atteint l'écran de jeu (fichier témoin non effacé), redémarrer avec Living World désactivé et l'indiquer dans F7 | Moyen |
| Journal de démarrage | `NOTSA_LOG_INFO` à la création de chaque module et au premier `Update()` | Faible |
| Dernier module actif | Variable `lastModule` mise à jour avant chaque `Update()`, écrite par le gestionnaire de crash existant | Faible |
| Diagnostics | Zones Tracy (§6), compteurs d'entités réservées dans F7 | Faible |
| Récupération des configurations | Déjà là : `.bak` automatique, lecture seule si JSON invalide ; plus la sauvegarde du launcher | — |

---

## 10. Tests exécutés

| Test | Où | Résultat |
|---|---|---|
| CTest Living World (51) | Linux, GCC | 51/51 |
| ASan + UBSan + LSan | Linux, GCC | 50/51 sans erreur ; 1 non compilable sous sanitizer (LW-012) |
| Clang 18, `-Wall -Wextra -Wshadow -Wconversion` | Linux | 46/51 compilent : `-Werror` stoppe 5 cibles sur des avertissements mineurs (LW-011) et sur les stubs |
| clang-tidy (bugprone, clang-analyzer) sur tous les en-têtes Living World | Linux | 3 avertissements : 2 faux positifs, 1 variable inutilisée (LW-011) |
| `check_unity_duplicates.py` | Linux + CI | Aucun doublon |
| Launcher (37 tests) | Linux ; CI Ubuntu et Windows, Python 3.10 / 3.12 | 37/37 en local ; CI : voir la PR |
| Windows x86 Debug/Release × Unity/NoUnity | GitHub Actions, `60ed2c1` | Verts |
| Static Analysis (MSVC `/analyze`) | GitHub Actions | Job vert ; les résultats SARIF sont envoyés au code scanning, non lisible depuis cette session : nombre d'alertes non vérifié |
| CodeQL | GitHub Actions (PR #1) | Job vert ; alertes non lisibles depuis cette session |
| Projet d'origine vs modifié | — | `7beed6d` n'a pas de tests portables, et sa CI n'a pas tourné dans ce fork : seule la comparaison par diff (§2) est possible |
| Essais en jeu | — | **Non réalisés** |

---

## 11. Registre des anomalies

Gravité : **P0** bloquant / perte de données certaine · **P1** à corriger avant fusion
dans `master` · **P2** à corriger ou à valider en jeu · **P3** mineur.

| Id | Fichier : lignes | Description | Reproduction | Preuve | Origine | Gravité | Correctif recommandé | Test de non-régression |
|---|---|---|---|---|---|---|---|---|
| LW-001 | `TaskComplexDrivePointRoute.cpp` : 52-64 | Hook d'origine modifié globalement : la route s'arrête au dernier point au lieu de créer une sous-tâche vers `m_Entries[N]` | Mission ou script avec `CTaskComplexDrivePointRoute` | Diff §2.1 ; code inversé d'origine `m_currPtIdx++ == N` | Living World (correction d'un défaut hérité GR-002) | P1 | Confirmer contre le binaire 0x63CF90 ; mettre derrière `FIX_BUGS` ou un drapeau ; essai A/B | `RuntimeTests` (bornes) + scénario A/B §7 |
| LW-002 | `CarAI.cpp` : 550-567 | `TellCarToFollowOtherCar` : garde nul / soi-même, nettoyage de l'ancienne référence, distance bornée | Poursuite de police, suivi scripté | Diff §2.1 | Living World (corrige GR-003) | P2 | Idem LW-001 | `ConvoyManagerTests` + A/B |
| LW-003 | `DebugModules.cpp` : 64-75 ; `app_game.cpp` : 383, 440 | Logique de jeu Living World dans la boucle de rendu ImGui, y compris au menu principal et en pause | Lancer le jeu sans charger de partie | `FrontendIdle` → `DrawLoop` → `PreRenderUpdate` → `module->Update()` | Living World (architecture héritée des modules de debug) | P1 | Appeler la mise à jour Living World depuis le tick de jeu ; ne rien faire si menu actif, pause ou aucune partie chargée | Test d'intégration : `Update()` sans joueur ni pools initialisés |
| LW-004 | `DebugModules.cpp` ; modules `Serialize/Deserialize` | Données Living World partagées entre tous les emplacements de sauvegarde et les nouvelles parties | Sauvegarder 2 parties, créer une maison dans l'une, charger l'autre | Fichier unique `DebugModules.json` | Living World | P1 | Fichier compagnon par emplacement, écrit à la sauvegarde native et lu au chargement | Test portable du codec + scénario §7 |
| LW-005 | `DebugModules.cpp` : 71-74, 176-232 ; `DebugStateFileIO.cpp` | Deux écritures synchrones avec write-through toutes les 5 s, même sans changement | Jouer en surveillant les saccades disque | Code | Mixte (intervalle d'origine, coût ajouté par Living World) | P2 | Drapeau « modifié », comparaison des octets, intervalle ≥ 30 s, thread d'E/S | Test `DebugStateIO` : aucune écriture sans changement |
| LW-006 | `DebugModules.cpp` : 104-109 | Aucun interrupteur global, aucun mode sans échec ni activation par module | — | Enregistrement inconditionnel | Living World | P1 | §9 | Test : avec `LW_DISABLE`, 0 module Living World créé |
| LW-007 | `HouseGuestManager.cpp` : 140 ; `VehicleWorkshop.cpp` : 45 | `LoadAllRequestedModels` synchrone sur action du joueur | « Remplir la maison », stocker une arme dont le modèle n'est pas chargé | Code | Living World | P2 | Requête asynchrone et nouvel essai à l'image suivante | Zone Tracy + A/B |
| LW-008 | `LivingWorldDirectorDebugModule.cpp` : 435-440, 507, 1302-1307 ; `HouseSocialRuntime.cpp` : 127, 148, 171 ; `ChauffeurAssignment.cpp` : 37 | Tâches `TASK_PRIMARY_PRIMARY` non annulées au début d'une mission d'origine | Démarrer une mission pendant une routine | Code | Living World | P2 | Annuler les tâches Living World au passage en mission | Scénario §7 |
| LW-009 | Destructeurs des modules ; `UIRenderer::RecreateInstance` | Destruction des modules en pleine partie (réinit ImGui) ou à la fermeture : restitution correcte non vérifiée en jeu | Bouton de réinit ImGui pendant un convoi | Code (GR-005) | Mixte | P2 | Libération explicite avant destruction, testée | Scénario : réinit pendant un trajet |
| LW-010 | `LivingWorldDirectorDebugModule.cpp` : 180 | Parcours du pool de PNJ à chaque image tant que la fenêtre City Life est ouverte | Ouvrir la fenêtre | Code | Living World | P3 | Mise en cache 250 ms | Zone Tracy |
| LW-011 | `EstatePropPolicy.h` : 79 ; `BuildingObjectCodec.h` : 15 | Conversion `uint32` → `float` implicite ; variable `magic` inutilisée | Compilation clang `-Wconversion` | clang, clang-tidy | Living World | P3 | Cast explicite ; supprimer la variable | Build clang en CI |
| LW-012 | `tests/living_world/ExpandedTransportTests.cpp` : 7-8 | `static_assert` non constant sous sanitizer GCC | Build ASan | Erreur de compilation | Outillage | P3 | Repli sur une vérification à l'exécution sous sanitizer | Job CI ASan |
| LW-013 | `tools/launcher/lw_launcher/game.py` | Aucune validation de l'exe | Dossier avec exe 1.0 US | Code avant correctif | Living World (launcher) | P1 | **Corrigé** : taille Compact + PE x86, refus explicite | `test_exe_compatibility`, `test_incompatible_exe_blocks_install_and_launch_unless_overridden` |
| LW-014 | `game.py` | `dinput8.dll` (mouse fix) pris pour un ASI loader | Installation avec `contrib/plugins.zip` | README : `dinput8.dll` = Mouse Fix | Living World (launcher) | P1 | **Corrigé** : identification par signature et architecture | `test_asi_loader_detection` |
| LW-015 | `install.py` | Interruption brutale → installation mélangée | Arrêt forcé pendant `update` | Retour arrière seulement sur `Exception` | Living World (launcher) | P1 | **Corrigé** : journal de transaction + reprise | `RecoveryTests` (3 tests) |
| LW-016 | `install.py` | `DebugModules.json` non sauvegardé | — | — | Living World (launcher) | P2 | **Corrigé** : copie dans chaque sauvegarde, restauration sur demande | `test_living_world_data_is_backed_up_but_not_rolled_back_by_default` |
| LW-017 | `game.py` (`is_game_running`) | Détection par nom d'image seulement | Exe renommé | Code | Living World (launcher) | P3 | Tenter un verrou exclusif sur l'exe avant l'écriture | — |
| LW-018 | `cli.py` (`launch`) | Le chargement de l'ASI n'était pas vérifié | — | — | Living World (launcher) | P2 | **Corrigé** : attente de `logs/log.log` | `test_engine_log_wait` |
| LW-019 | `releases.py` | Provenance : HTTPS GitHub + SHA-256 ; l'attestation n'est pas vérifiée par le launcher | — | — | Living World (launcher) | P3 | Vérification optionnelle via `gh attestation verify` | — |
| LW-020 | `assets/living_world/**`, `assets/living-world/**` | Modèles et intérieurs générés mais jamais chargés ; deux conventions de nom de dossier | — | Aucune API de chargement dans Living World | Living World | P3 | Documenter « prototype » ; unifier les dossiers | — |

Aucune anomalie **P0** n'a été trouvée.

---

## 12. Critères avant fusion de la PR #1 dans `master`

1. LW-001, LW-002 : décision documentée ; si le changement est gardé, garde
   `FIX_BUGS` ou drapeau, et essai A/B réussi.
2. LW-003, LW-004, LW-006 corrigés, avec tests.
3. Les 12 scénarios du §7 réussis en A/B sur l'exe Compact, avec journal et captures.
4. Mesures Tracy du §6 dans les budgets proposés, en mode passif et pour chaque
   fonctionnalité.
5. CI verte sur le SHA exact : 4 builds Windows, Static Analysis, CodeQL, tests portables,
   launcher. Plus un job sanitizer portable (LW-012).
6. Lancement via le launcher sur un vrai dossier : `logs/log.log` écrit, restauration
   vérifiée.
7. Contre-audit indépendant (ChatGPT) de ce rapport.


---

## 13. Remédiation v0.4 (PR #69)

Commits de la branche `living-world/remediation-v0.4` :

| Commit | Contenu | Anomalies |
|---|---|---|
| `90dcdf6` | Fonctions natives revenues au comportement de `7beed6d` ; corrections natives en option | LW-001, LW-002 |
| `01e6d81` | Tous les tests portables sous ASan/UBSan/LSan, en local et en CI | LW-012 |
| `70f12d6` | Logique pure : modes, porte de simulation, sessions par sauvegarde, réservations (testée) | LW-003, LW-004, LW-006, §5 |
| `37a224f` | Câblage dans le moteur : simulation dans `CGame::Process`, données par sauvegarde, interrupteurs, réservations, performances | LW-003 à LW-007, LW-010, §5 |
| `ae74969` | Launcher : confirmation de session, mode sans échec, exe épinglé, signature du loader, provenance | LW-013 à LW-019 |

### 13.1 Statut des anomalies

| Id | Gravité | Statut | Correctif | Preuve automatique |
|---|---|---|---|---|
| LW-001 | P1 | **Résolu** (comportement d'origine par défaut) | `AdvanceRoutePointOriginal` reproduit `m_currPtIdx++ == N` (sous-tâche supplémentaire vers l'entrée juste après la route, comme `7beed6d`) sans jamais lire au-delà du tableau de 8 entrées ; arrêt au dernier point seulement avec `nativefix::PointRouteStopsAtLastPoint` (mode experimental ou `native_fixes`) | `NativeFidelityTests` : oracle transcrit de `7beed6d` pour toutes les longueurs de route |
| LW-002 | P2 | **Résolu** | Garde nulle conservée (protection mémoire) ; libération de l'ancienne référence, refus du suivi de soi-même et borne 0–255 seulement avec `nativefix::FollowCarReference` ; conversion par défaut = troncature x86 de `(uint8)radius` sans comportement indéfini ; Living World applique ses propres protections dans `ConvoyRuntime::FollowVehicle` | `NativeFidelityTests`, bloc LW-002 de `RuntimeTests` |
| LW-003 | P1 | **Résolu** | `Simulate()` appelé depuis `CGame::Process`, jamais par la boucle ImGui ; porte : pas de monde, menu, pause, cinématique ou replay, chargement ; fenêtres bloquées avec la raison | `RuntimePolicyTests` (porte) ; builds Windows |
| LW-004 | P1 | **Résolu** | Données dans `LivingWorld/saves/<save>.lw.json`, écrites après `GenericSave` réussi et appliquées après `GenericLoad` seulement si l'empreinte FNV-1a de la sauvegarde native correspond ; nouvelle partie vide ; écrasement d'un emplacement détecté ; migration non destructive (copie dans `LivingWorld/legacy/`, import explicite) | `RuntimePolicyTests` (tracker, verdicts, noms) |
| LW-005 | P2 | **Résolu** | `DebugModules.json` écrit seulement si son contenu change ; relu seulement s'il a été modifié de l'extérieur ; les modules Living World n'y écrivent plus | Code ; validation en jeu (§5 du protocole) |
| LW-006 | P1 | **Résolu** | Modes original / living_world / experimental, activation par module, sans échec demandé (`LW_SAFE_MODE`) ou automatique, fenêtre Runtime toujours présente | `RuntimePolicyTests` |
| LW-007 | P2 | **Résolu** | Plus aucun `LoadAllRequestedModels` : requête puis nouvel essai (`PumpPending`, 10 s ; modèles libérés en cas d'abandon) ou demande de réessai au joueur | Code ; validation en jeu (L8) |
| LW-008 | P2 | **Résolu** | Registre de tâches émises ; au début d'une mission d'origine, seules les tâches encore identiques (même pointeur, même type, même emplacement) sont annulées | `EntityReservationTests` (registre) |
| LW-009 | P2 | **Atténué** | Instantané des modules sur réinit ImGui, réservations libérées au détachement ; validation en jeu (L11, C12) | — |
| LW-010 | P3 | **Résolu** | Parcours du pool de PNJ au plus toutes les 250 ms, sans pointeur conservé | Code |
| LW-011 | P3 | Ouvert | Avertissements clang mineurs (sans effet MSVC) | — |
| LW-012 | P3 | **Résolu** | Vérifications à l'exécution sous sanitizer ; job CI `portable-sanitizers` | 54/54 sous ASan/UBSan/LSan |
| LW-013 | P1 | **Résolu** | Exe : PE32, x86, programme GUI, taille Compact ; présenté comme un filtrage et non une authentification ; empreinte SHA-256 épinglée à la première utilisation | Tests du launcher |
| LW-014 | P1 | **Résolu** | Loader : DLL x86 portant une signature d'ASI loader ; confirmation finale par la session | Tests du launcher |
| LW-015 | P1 | **Résolu** | Journal de transaction ; dossiers de sauvegarde à moitié écrits supprimés | `RecoveryTests` |
| LW-016 | P2 | **Résolu** | Sauvegarde de `DebugModules.json` | Tests du launcher |
| LW-017 | P3 | Atténué | Détection du jeu en cours inchangée ; l'écriture atomique échoue proprement sur un fichier verrouillé | — |
| LW-018 | P2 | **Résolu** | Confirmation propre à la session : nonce + pid + processus vivant (`session.json`) au lieu de la date d'un journal | `test_session_confirmation_needs_our_nonce_and_pid` |
| LW-019 | P3 | **Résolu** | Vérification `gh attestation verify` ; échec bloquant, absence de `gh` bloquante avec `--require-attestation` | `test_attestation_policy` |
| LW-020 | P3 | Ouvert (documentaire) | Assets toujours non chargés par le moteur (prototypes) | — |

**Aucun P0 ni P1 connu non résolu.** Restent ouverts : LW-011 et LW-020 (P3) ;
LW-009 et LW-017 sont atténués.

### 13.2 Compatibilité avec le projet initial

| Fichier natif | Écart avec `7beed6d` en mode `original` ou `living_world` | Écart en mode `experimental` |
|---|---|---|
| `CarAI.cpp` | Retour immédiat si `follower` ou `toFollow` est nul (l'original déréférencerait un pointeur nul) ; troncature identique pour toute valeur définie | Corrections LW-002 |
| `TaskComplexDrivePointRoute.cpp` | Lecture directe de l'emplacement du tableau au lieu de la vue bornée ; arrêt si l'index atteint la capacité 8 (l'original lirait hors du tableau) | Arrêt au dernier point (LW-001) |
| `Game.cpp` | `runtime::Process()` à la fin du tick non pausé, `runtime::OnWorldReset()` au début de `ShutDownForRestart` | — |
| `GenericGameStorage.cpp` | Notifications après chargement et sauvegarde réussis : lecture de la sauvegarde native et écriture du fichier compagnon | — |
| `DebugModules.*`, `DebugModule.h` | Modules Living World créés selon le mode ; écriture de `DebugModules.json` seulement si le contenu change | — |

En mode `original` (ou sans échec), aucun module Living World n'est créé, aucune
correction native n'est active, et aucune donnée Living World n'est écrite. Seul le
fichier `session.json` est écrit au démarrage, pour la confirmation du launcher.

Limite : si le hook `CGame::Process` ou `GenericSave`/`GenericLoad` est désactivé
dans le menu Hooks de F7 (code original du jeu), la simulation ou la persistance
Living World ne s'exécute pas. C'est voulu : aucun code Living World ne s'injecte
dans le binaire d'origine.

### 13.3 Validation automatique

Les résultats CI des révisions finales sont consignés dans la PR #69 et dans le
journal de consolidation. Le protocole d'essais en jeu est prêt :
[LIVING_WORLD_INGAME_TEST_PROTOCOL.md](LIVING_WORLD_INGAME_TEST_PROTOCOL.md).

## 14. Seconde remédiation v0.4.1 (PR #71)

Base : contre-audit indépendant au commit `491f457` (lw-engine-v0.3.4). Le document du
contre-audit n'a pas été retrouvé dans le dépôt (ni issue ni commentaire) : chaque
anomalie a été **confirmée par lecture du code** à `491f457` avant correction. Aucune
reproduction en jeu n'a été possible dans cet environnement (pas de Windows ni de GTA).
Un correctif minimal et un test de non-régression par anomalie ; aucune nouvelle
fonctionnalité.

### 14.1 Statut des anomalies

| ID | Confirmation à 491f457 | Correctif | Test de non-régression |
|---|---|---|---|
| LW-021 | Le module Véhicule n'avait pas d'identifiant de sauvegarde : la cargaison (argent, armes, objets) et les sépultures disparaissaient à la réinitialisation ImGui, au chargement et à la fermeture | Le module est sauvegardé (format 1) : toute la cargaison de tous les véhicules suivis, le stock récupéré et les sépultures. Au chargement ou après une réinitialisation, la cargaison revient en « Recovered cargo », validée objet par objet, et le joueur la place dans n'importe quel véhicule. Aucun versement automatique au joueur (pas de double paiement) | `VehicleCargoTests` : validation, extraction, déplacement sans perte ni duplication (compartiment absent, place insuffisante) |
| LW-022 | `OnNativeSaved` n'écrivait que les modules actifs : les données d'un module désactivé ou inconnu (version plus récente) étaient écrasées | Les états non appliqués sont conservés et fusionnés à chaque sauvegarde ; un fichier compagnon d'un autre format est mis de côté (`*.format<N>-<date>.kept`) au lieu d'être écrasé | `RuntimePolicyTests` : `CarryModuleStates`, `MustPreserveBeforeOverwrite` |
| LW-023 | Un convoi simple et les invités continuaient pendant une mission originale | Pendant une mission : ordres et activités refusés, convoi terminé et rendu, invités renvoyés, tâches émises annulées (nouvelles tentatives pendant 5 s) | `RuntimePolicyTests` : `ActionsAllowed(…, onMission)` |
| LW-024 | Plusieurs chemins (maison, invités, chauffeur, directeur) vérifiaient sans réserver | `TryReserve` obligatoire avant toute création de tâche ; baux de tâche libérés quand la tâche se termine | `EntityReservationTests` : `Sweep`, `IsTaskLease` |
| LW-025 | `ActivitiesAllowed()` utilisait la porte du tick précédent | Évaluation en direct (pause, menu, chargement, cinématique, mission) à chaque action ; la raison est affichée | `RuntimePolicyTests` |
| LW-026 | L'échéance était réarmée à chaque essai : une requête de streaming n'expirait jamais ; un abandon perdait la demande sans libérer les modèles | `StreamingRetry` : échéance fixée au premier essai, sûre au débordement du compteur ; modèles libérés à l'expiration ou à l'abandon | `RuntimePolicyTests` : échéance non prolongée, débordement à 49 jours |
| LW-027 | Un refus d'annulation supprimait l'enregistrement de la tâche | Trois issues (annulée, plus la nôtre, refusée) ; une tâche refusée reste enregistrée et est retentée ; identité = pointeur + type dans la même tâche primaire | `EntityReservationTests` : trois états, nouvelle tentative |
| LW-028 | Les sauvegardes du launcher ne copiaient que `DebugModules.json` | Copie aussi `LivingWorld/config.json`, `saves/`, `legacy/` ; chemins strictement filtrés ; restauration seulement sur demande | `LivingWorldDataBackupTests` |
| LW-029 | Un échec de la détection du processus valait « arrêté » | État en trois valeurs ; « inconnu » bloque installation, mise à jour, restauration et lancement ; verrou de l'exe vérifié sous Windows | `ProcessStateTests` |
| LW-030 | La confirmation ne distinguait pas moteur démarré et partie jouable | Étapes `engine_initialised` → `world_loading` → `world_loaded` → `session_playable` dans `session.json`, affichées par le launcher | `RuntimePolicyTests` : `DetermineStage` |

### 14.2 Vérifications transverses

- **Compatibilité des sauvegardes entre versions** : sauvegardes natives inchangées ;
  fichiers compagnons v0.4 lus tels quels ; un module absent de la version courante
  garde ses données ; un format inconnu est mis de côté, jamais écrasé. Un fichier
  v0.4.1 lu par v0.4 : la section Véhicule est ignorée (v0.4 ne la connaît pas) et
  conservée seulement si v0.4 ne réécrit pas le fichier.
- **Coupure de courant** : écritures atomiques (fichier temporaire puis renommage).
  Coupure entre la sauvegarde native et le fichier compagnon : empreinte différente,
  la partie démarre sans données Living World, l'ancien fichier est conservé.
- **Transitions entre parties** : réservations libérées, modules recréés puis états
  appliqués seulement si le fichier correspond à la sauvegarde chargée.
- **Sessions prolongées** : échéances sûres au débordement du compteur (~49 jours).

### 14.3 Limites restantes

1. Aucun essai en jeu : tout ce qui précède est vérifié par compilation, analyse et
   tests unitaires portables, pas en jeu. Le protocole reste à exécuter.
2. Quitter sans sauvegarder perd la cargaison déposée depuis la dernière sauvegarde,
   comme pour toute progression du jeu natif.
3. Les véhicules et les corps ne sont pas recréés au chargement : leur contenu revient
   en stock « Recovered cargo ». Un corps transporté revient comme objet de stock.
4. Identité de tâche : une tâche détruite puis remplacée à la même adresse et du même
   type dans la même image ne serait pas distinguée (fenêtre très courte).
5. Si les hooks `CGame::Process`, `GenericSave` ou `GenericLoad` sont désactivés dans
   F7, la simulation ou la persistance ne s'exécutent pas (voulu).
6. Hors Windows, la détection du processus repose sur `pgrep` ; son absence donne
   « inconnu » et bloque les modifications.
