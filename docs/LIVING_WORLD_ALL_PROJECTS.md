# San Andreas: Living World — les 10 projets lancés

> **Statut : développement expérimental, non jouable en version complète.** La création des fiches de suivi et des cœurs de règles ne signifie pas que les dix systèmes sont intégrés dans le monde 3D. Ne fusionner dans `master` qu'après compilation Windows/MSVC, tests d'intégration, tests en jeu, sauvegarde et vérification des ressources.

La fonctionnalité GitHub **Issues est désactivée sur ce fork** (API 410). Les documents `docs/living-world/projects/*.md` constituent donc un tableau de suivi versionné, lié aux PR du projet.

## Les dix chantiers

| N° | Domaine | État actuel |
|---|---|---|
| 1 | [Chauffeurs, convoi VIP et sécurité](living-world/projects/01-convoy.md) | Prototype d'intégration GTA déjà publié |
| 2 | [Villas, manoirs et maison interactive](living-world/projects/02-estates.md) | Données de propriété + prototypes de scènes, PR #7 séparée |
| 3 | [Hiérarchie du gang et vie autonome des PNJ](living-world/projects/03-gang.md) | Recrutement/tâches natives expérimentaux, emplois du temps non jouables |
| 4 | [Enquêtes et système de recherche évolué](living-world/projects/04-police.md) | Nouveau moteur pur C++ d'indices et de suspicion dans PR fondation |
| 5 | [Missions fictives, escortes et scénarios](living-world/projects/05-missions.md) | Nouveau gestionnaire d'objectifs dans PR fondation; pas de script jouable |
| 6 | [Véhicules, garages, coffres et économie](living-world/projects/06-vehicles.md) | Garage/coffre publiés, scripts d'économie à intégrer |
| 7 | [Musculation, sommeil, appareil numérique et vie quotidienne](living-world/projects/07-lifestyle.md) | Compteurs expérimentaux seulement |
| 8 | [Relations, famille et vie sociale](living-world/projects/08-relationships.md) | Nouveau registre des contacts et invitations, pas de comportement GTA |
| 9 | [Monde ouvert vivant et bâtiments accessibles](living-world/projects/09-open-world.md) | Prototypes d'entrées, de zones et d'activités uniquement |
| 10 | [Modernisation graphique, animation et nouveaux véhicules](living-world/projects/10-visuals.md) | Cadrage technique et exigences de licence |

## Nouveau socle partagé — PR de fondation

- `PoliceEvidence.h` : registre d'indices fictifs et score de suspicion, expiration après 10 minutes.
- `MissionDirector.h` : objectifs ordonnés et machine à états de mission fictive (escorte, livraison, réunion, braquage fictif).
- `SocialRelations.h` : relations et invitations de personnages **fictifs du jeu**, sans données personnelles.
- `EstateEconomy.h` : budget, achats et charges en argent de jeu, sans paiement réel.
- `WorldDirector.h` : coordonne la durée de vie des preuves et des missions.
- `WorldDirectorTests.cpp` : tests C++20 indépendants du moteur GTA; ce **ne sont pas** des tests Windows du jeu.

## Organisation des branches et dépendances

- `living-world/engine-v0.2` et [PR #1](https://github.com/samuelsa34-hub/gta-reversed/pull/1) : cœur de développement.
- [PR #4](https://github.com/samuelsa34-hub/gta-reversed/pull/4) : correctifs Home & Life / stationnement, en attente.
- [PR #5](https://github.com/samuelsa34-hub/gta-reversed/pull/5) : écritures atomiques et backups, en attente.
- [PR #6](https://github.com/samuelsa34-hub/gta-reversed/pull/6) : fêtes et points d'activité dans une maison.
- [PR #7](https://github.com/samuelsa34-hub/gta-reversed/pull/7) : invités 12–24, lieutenants, objets 3D, dépend de PR #6.
- `living-world/all-projects-foundations` : base des nouveaux systèmes transverses, dérivée de `engine-v0.2`.

## Cadence de développement

1. **Socle testable** par composant, logique autonome avec tests C++20.
2. **Intégration native GTA Reversed** (tâches, entités, caméra, IA, streaming, sauvegardes).
3. **Vérification** Windows/MSVC, analyse statique, performances, sauvegardes, jeu réel.
4. **Extension du contenu** : intérieurs, objets, animations, missions, graphismes et assets autorisés.

Ne pas publier d'affirmations de fonctionnalités jouables si seuls les modèles de données ou politiques C++ existent.
