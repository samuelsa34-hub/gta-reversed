# Living World 3D · Cap Azur 0.1

Prototype solo indépendant pour ordinateur, clavier et souris. Décompresser l’artefact LivingWorld-CapAzur et ouvrir LivingWorld.html dans Chrome avec WebGL. Aucun téléchargement supplémentaire pendant le jeu.

Cliquer dans la scène pour diriger la caméra. Échap libère le curseur. ZQSD ou WASD pour marcher, Maj pour courir, Espace pour sauter, F pour entrer dans un véhicule ou sortir, E pour agir. M ouvre la carte, le garage, les contrats et la décoration. H affiche l’aide. R ramène à la villa à pied.

Essai conseillé — avancer jusqu’à la porte et appuyer sur E. Dans M → Activités, choisir Entraînement 3 et utiliser E. Dans Voyage rapide, sélectionner Garage, monter avec F puis avancer. Le navigateur stocke progression, portes, objets et état du parc localement. Les positions et contrats en cours repartent à zéro. Déplacer le fichier ou changer de navigateur peut changer la sauvegarde.

## Compilation

Node 22+, npm, Git, Python 3.10+ et tar. Lancer npm ci puis npm run build. Les sources du moteur et les modèles sont récupérés aux révisions fixées dans build.py. Recompiler dans un répertoire propre pour renouveler les caches. Pour tester, installer playwright pour Python puis chromium avec python3 -m playwright install chromium et lancer npm test. CHROMIUM peut désigner un exécutable local. Le test avance la simulation par pas fixes.

## Portage

Cette branche a son propre arbre de fichiers. Ne pas la fusionner dans master. Les 61 branches étudiées figurent dans revisions.tsv. Le moteur, les personnages et les cinq véhicules pilotables (trois exemplaires de la même voiture, un hélicoptère et un avion) viennent de Sketchbook par swift502, licence MIT. Adaptations de la compilation, caméra, interface, calcul de rotation et suspension. Le niveau Cap Azur est original.

Import du plan de la villa, 30 pièces, 35 portes, 48 points d’activité et garage. Géométrie simplifiée par boîtes. 377 décors OBJ à placer, dont certains à échelle de maquette. 13 GLB supplémentaires en exposition. Mobilier ajouté sans collisions. Couleurs, matériaux et dimensions adaptés. Kenney, Zuujis et Quaternius sous CC0 selon le manifeste de transport. Les autres décors proviennent du projet Living World. Les 1 780 fiches servent à la consultation et au nom de la voiture. Données de VehiclesDB (vehiclesdb.com), sélection et simplification, CC BY 4.0 https://creativecommons.org/licenses/by/4.0/ et compléments Living World.

Les activités de la maison ont des effets simplifiés sur les statistiques, le temps et le budget. Les bâtiments secondaires sont des décors avec points de service. Les PNJ suivent des trajets locaux simples. Aucune reprise de DLL, de sauvegardes GTA ou d’exécutables Windows. Pas de multijoueur, de gestion complète des convois ou de version native. Le mode exposition ne rend pas les modèles pilotables.
