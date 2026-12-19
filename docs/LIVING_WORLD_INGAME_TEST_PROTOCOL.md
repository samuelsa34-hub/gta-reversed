# Living World — protocole d'essais réels en jeu (A/B)

Objectif : décider si la PR #1 peut être fusionnée dans `master`. Chaque scénario est
joué deux fois, dans les mêmes conditions :

- **A (référence)** : `gta_reversed.asi` construit depuis `master` `7beed6d`, ou la
  préversion Living World lancée en mode original : `launch --mode original`.
- **B (Living World)** : la préversion Living World en mode `living_world`, puis en
  mode `experimental` pour les scénarios marqués E.

> Rien dans ce document n'a encore été exécuté. Les résultats doivent être consignés
> dans la feuille de résultats (section 6), avec la révision exacte.

## 1. Préparation

1. Copier tout le dossier du jeu dans un dossier d'essai. On ne fait jamais d'essai sur
   l'installation principale.
2. Vérifier l'exe Compact : `python living-world-launcher.pyz --game "<copie>" status`
   doit afficher « Compact gta_sa.exe layout » et un ASI loader identifié.
3. Sauvegarder `Documents\GTA San Andreas User Files` (sauvegardes natives).
4. Préparer trois sauvegardes de référence :
   - **S1** : début de partie, Grove Street ;
   - **S2** : milieu de partie, avec plusieurs missions de poursuite en véhicule disponibles ;
   - **S3** : CJ à l'intérieur d'un bâtiment.
5. Installer la préversion à tester (`update`) et noter le tag et le commit affichés.
6. Activer la capture Tracy si disponible (zones `LivingWorld::Simulate`,
   `CGame::Process`).

## 2. Critères communs

- Pas de crash, pas de blocage de plus de 2 s, pas d'erreur Living World dans `logs/log.log`.
- `launch` affiche « Engine confirmed for this session ».
- Le mode affiché par la fenêtre F7 « Living World - Runtime » correspond au mode demandé.
- En mode B passif (aucune action dans F7), aucune différence observable avec A.

## 3. Scénarios de compatibilité

| # | Scénario | Étapes | Réussite |
|---|---|---|---|
| C1 | Démarrage | Lancer en A, puis en B | Menu identique ; session confirmée ; Runtime : « no game world is loaded » au menu |
| C2 | Nouvelle partie | Nouvelle partie en B | Session #1 « new game: Living World starts empty » |
| C3 | Chargement | Charger S1, S2, S3 | Pas de crash ; message « this save has no Living World data » la première fois |
| C4 | Missions d'origine | Jouer en A puis en B deux missions de poursuite en véhicule (S2) et une mission à pied | Déroulement identique ; mêmes trajectoires de suivi (LW-001 et LW-002 en mode `living_world`) |
| C5 (E) | Corrections natives | Rejouer C4 en mode `experimental` | Pas de régression ; noter toute différence de trajectoire (attendue : un point de route en moins à la fin d'une route) |
| C6 | Cinématiques | Lancer une mission avec cinématique | Runtime : « a cutscene is playing » ; aucune action Living World |
| C7 | Circulation | 5 min de conduite libre en A et en B | Densité et comportement comparables |
| C8 | Combat, recherche | Obtenir 2 étoiles, les perdre | Identique |
| C9 | Intérieurs | Entrer et sortir de 3 intérieurs | Aucun objet ou PNJ Living World résiduel |
| C10 | Mort et réapparition | Mourir à pied, puis en véhicule | Réapparition normale ; aucune tâche bloquée |
| C11 | Pause et menu | Ouvrir le menu pendant une activité Living World | Activité suspendue ; reprise à la fermeture |
| C12 | Fermeture | Quitter depuis le menu | Fermeture sans crash ; `start.marker` supprimé |

## 4. Scénarios Living World

| # | Scénario | Étapes | Réussite |
|---|---|---|---|
| L1 | Données par sauvegarde | S1 : créer une maison (F7 House), sauvegarder dans l'emplacement 1 ; charger S2 (emplacement 2) ; recharger l'emplacement 1 | S2 sans maison ; emplacement 1 avec la maison (« restored ») |
| L2 | Écrasement d'emplacement | Écraser l'emplacement 1 avec une autre partie, depuis une partie sans maison | Rechargement : pas de maison |
| L3 | Nouvelle partie | Après L1, nouvelle partie | Aucune donnée Living World |
| L4 | Données héritées | Avec un `DebugModules.json` antérieur à v0.4 : Runtime, puis « Import legacy » | Données importées dans la partie courante, `DebugModules.json` inchangé |
| L5 | Chauffeur et convoi | Recruter, assigner un chauffeur, trajet vers un waypoint avec escorte | Trajet effectué ; arrêt propre ; véhicules rendus au jeu (`CreatedBy` d'origine) |
| L6 | Mission pendant une activité | Démarrer une mission d'origine pendant une routine du QG ou des invités | Journal : « N task(s) ... cancelled » ; la mission se déroule normalement |
| L7 | Conflit d'entités | Mettre une cargaison dans une voiture, puis tenter de l'ajouter au convoi | Refus ; la voiture garde sa cargaison |
| L8 | Invités | « Fill the house to 12 » avec des modèles non chargés | Pas de saccade ; invités arrivés en quelques secondes |
| L9 | Mode sans échec | `launch --safe-mode` | Runtime « SAFE MODE (requested) » ; aucun module Living World dans F7 |
| L10 | Sans échec automatique | Tuer le processus pendant le chargement initial, relancer | « SAFE MODE (automatic) » ; une partie lancée, puis un redémarrage, ramènent le mode normal |
| L11 | Réinit ImGui | Pendant un trajet, F7 → ImGui → reinit | Données conservées ; trajet arrêté proprement |

## 5. Performances

Pour chaque configuration (A, B passif, B avec chaque fonctionnalité seule), mêmes
5 minutes de trajet :

- temps d'image p50 / p95 / p99 (Tracy) ;
- temps par zone `LivingWorld::Simulate` ;
- nombre d'écritures de `DebugModules.json` (Process Monitor) : B passif doit écrire
  seulement si un réglage F7 change.

Budgets à respecter : B passif ≤ 0,1 ms par image au total ; B actif ≤ 1 ms au p95.
**Aucun chiffre ne doit être rapporté sans mesure.**

## 6. Feuille de résultats

| Scénario | Révision | Mode | Résultat (OK / KO) | Observations, journal, capture |
|---|---|---|---|---|
| C1 | | | | |
| … | | | | |

Décision de fusion de la PR #1 : seulement si tous les scénarios C et L sont OK et que
les budgets du §5 sont tenus, mesures à l'appui.
