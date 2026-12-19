# Living World — journal de consolidation

Document partagé entre les agents qui interviennent sur `samuelsa34-hub/gta-reversed`.
Mettre à jour à chaque opération (branche, PR, commit, résultat de test, blocage).

## Responsabilités

| Agent | Rôle | État au 2026-12-19 |
|---|---|---|
| Claude | Résolution des conflits C++, intégration des modules, validation locale | Exclusivité des modifications pendant la consolidation |
| ChatGPT | Audit global des PR, suivi des dépendances, contrôle indépendant | Lecture seule (aucun commit, merge ni workflow) |

Règles : jamais de fusion vers `master`, jamais de force-push, jamais d'assets GTA
originaux, jamais de résultat de test inventé, jamais « jouable » sans build Windows
et essai en jeu.

## Branches

| Branche | Rôle |
|---|---|
| `living-world/engine-v0.2` | Référence (PR #1 → master, ne pas fusionner) |
| `living-world/integration-v0.3` | Intégration (PR #25 → engine-v0.2) |
| `living-world/consolidation-v0.3` | Branche technique : engine-v0.2 → integration (PR #64, fusionnée) |
| `living-world/consolidation-lots` | Branche technique : toutes les PR ouvertes intégrées par lots (PR vers integration-v0.3) |

## Audit de départ (2026-12-19 matin)

- 63 PR : 11 fusionnées, 52 ouvertes.
- `integration-v0.3` (0534f14) : 171 commits absents d'`engine-v0.2` ; `engine-v0.2` : 1 commit absent (6501d08).
- PR #39 : déjà fusionnée (0534f14). PR #25 : non fusionnable à cause de 6501d08.
- Déjà intégrées : #4, #5, #8, #25, #28. Intégrées sous d'autres SHA : #6, #7.
- #9–#24, #27, #32, #33 : seuls commits neufs = ré-application du renommage
  `ReadDirectorWaypoint` (#46) et de l'enum `eWantedLevel::WANTED_CLEAN`, déjà présents.
- #26 : politique de stationnement et tests identiques à integration ; le reste est une
  version antérieure du Garage remplacée par les liaisons de session de #32/#39.
- Fonctionnalités réellement isolées : #29, #31, #34–#62 (chaînes empilées), #59.

### Graphe des chaînes empilées

```
integration-v0.3
├─ #31 transport-expansion
├─ #29 mansion-3d
├─ #59 special-agencies
├─ #36 → #41 → #44 → #62            (foyer, villas)
└─ #32 vehicle-interactions
   ├─ #37 → #45 → #57               (vie physique, props, aménagement)
   └─ #34 → #35 → #38 → #40 → #42   (vie urbaine, police, objets de bâtiment)
                                 ├─ #47 → #52 → #53 → #54 → #55 → #58 → #60 → #61
                                 └─ #43 → #51 → #56   (props 3D, bibliothèque, staging natif)
```

## Opérations réalisées

| Étape | Branche / PR | Commit | Résultat |
|---|---|---|---|
| Lot 1-2 : 6501d08 dans integration | `consolidation-v0.3`, PR #64 (fusionnée) | f9726ee, merge b04da4e | 1 conflit (RuntimeTests.cpp), assertions d'engine conservées ; PR #25 débloquée |
| Lot 3a : transport (#31) | `consolidation-lots` | 26eac19 | Garage : `m_Cars` (#32/#39) + sandbox/aperçu équipage (#31) |
| Lot 3b : vie physique (#37 #45 #57) | `consolidation-lots` | voir historique | Update() Garage : les trois mises à jour ; exception `IsKeptForCargo` gardée |
| Lots 7-9 : police et bâtiments (#34…#61) | `consolidation-lots` | voir historique | conflits récurrents seulement |
| Lot 10a : assets (#43 #51 #56) | `consolidation-lots` | voir historique | provenance vérifiée : meshes générés par scripts |
| Lot 5 : foyer et villas (#36 #41 #44 #62) | `consolidation-lots` | voir historique | deux systèmes de foyer conservés ; sauvegarde unique avec toutes les clés |
| Lot 10b : manoir 3D (#29) | `consolidation-lots` | voir historique | — |
| Agences spéciales (#59) | `consolidation-lots` | e9577c6 | — |
| PR empilées intermédiaires | `consolidation-lots` | voir historique | fusions d'enregistrement, arbre inchangé |

Les 52 têtes de PR ouvertes sont ancêtres de `consolidation-lots`.

### Conflits récurrents et règle appliquée

- `HouseSocialRuntime.cpp` : version d'integration (`GateScope`, `convoyActive`, #27).
- `LivingWorldGarageDebugModule.cpp` (`safeCar`) : exception `IsKeptForCargo` (atelier véhicule).
- `tests/living_world/CMakeLists.txt` : union des cibles et des `add_test`.

## Validation (GitHub Actions, 2026-12-19)

| Révision | Contrôles | Résultat |
|---|---|---|
| ce4a0e0 (consolidation-lots) | Build Windows ×4 | échec : accolade manquante dans LivingWorldHouseDebugModule.cpp (fusion lot 5) |
| 372dc37 (consolidation-lots, correctif) | Build Windows x86 Debug/Release × Unity/NoUnity, Static Analysis, portable checks, outils Python — push et pull_request | tout vert |
| a6e2e4a (integration-v0.3 après PR #65, arbre = 372dc37) | mêmes contrôles, push et PR #25 | tout vert |
| 132360e (engine-v0.2 après PR #25, arbre = a6e2e4a) | — | arbre identique à la révision validée |

Essais en jeu : **non faits**. Rien n'est déclaré jouable.

## État final

- PR #65 fusionnée dans integration-v0.3 (a6e2e4a), PR #25 fusionnée dans engine-v0.2 (132360e).
- 38 PR redondantes fermées avec commentaire (branches conservées). Seule la PR #1 → master reste ouverte, non fusionnée.
- master inchangé (7beed6d).
- GitHub Actions réactivé (workflows du fork désactivés par GitHub depuis le 13/12).
  `update-re-progress` ne se déclenche que sur un push vers master, jamais effectué.

## Prochaines opérations

1. Essais en jeu module par module (checklists des docs de chaque module).
2. Reprendre les nouvelles fonctionnalités sur des branches partant d'engine-v0.2.
