# Feuille de route — rendre RocketSim plus réaliste

## État actuel

Le programme est un prototype de vol vertical en une dimension. Il comprend déjà :

- une masse, une réserve de carburant et une poussée constantes pendant la combustion ; 
- une consommation de carburant fixe ;
- une gravité terrestre constante ;
- une densité atmosphérique qui décroît selon une exponentielle avec l’altitude ;
- une force de traînée dépendant de la vitesse, de la densité, d’un coefficient et d’une aire frontale ;
- une intégration à pas de temps fixe et un affichage de l’état de la fusée.

Ce modèle suffit à illustrer quelques notions, mais ne représente pas encore un lancement orbital ou un voyage vers la Lune. La cible actuelle est une altitude (pas une trajectoire vers la Lune) et le modèle ne calcule que le mouvement vertical.

## Priorité 1 — fiabiliser le modèle de vol existant

- [ ] **Définir les paramètres du véhicule et du moteur** : séparer masse à vide, masse de propergol, débit massique, poussée nominale, durée de combustion, aire de référence et coefficient de traînée. Vérifier que la masse initiale correspond bien à la somme des masses à vide et de propergol. 
- [ ] **Lier consommation et poussée** : faire évoluer la masse via un débit massique explicite et calculer la poussée à partir des paramètres moteur, au lieu de choisir indépendamment une consommation et une poussée arbitraires. Permettre l’arrêt du moteur lorsque le propergol est épuisé.
- [ ] **Calculer les forces avec un signe cohérent** : appliquer la traînée dans la direction opposée au vecteur vitesse. Retirer le plafonnement artificiel de vitesse et laisser l’intégration des forces produire l’évolution physique.
- [ ] **Gérer les états limites** : éviter une masse nulle ou négative, détecter le décollage (poussée supérieure au poids), empêcher la fusée de traverser le sol et distinguer l’arrêt moteur, l’apogée, l’impact et l’objectif atteint.
- [ ] **Améliorer l’intégration numérique** : remplacer l’Euler semi-implicite actuel par une méthode mieux contrôlée (par exemple RK4), ou conserver une méthode simple avec pas adaptatif et tests de convergence. Traiter précisément les événements comme l’épuisement du carburant.
- [ ] **Rendre les unités explicites** : adopter SI pour les calculs, documenter les unités de chaque paramètre et vérifier les conversions et les valeurs d’entrée.
- [ ] **Ajouter des tests automatisés** : vérifier les unités, la conservation de masse, l’absence de mouvement sans force nette, la chute libre sans atmosphère, le freinage par traînée et la convergence quand le pas de temps diminue.

## Priorité 2 — représenter l’atmosphère et les conditions de lancement

- [ ] **Remplacer l’atmosphère exponentielle unique** par un modèle standard par couches (par exemple l’atmosphère standard internationale), avec température, pression, densité et vitesse du son selon l’altitude.
- [ ] **Prendre en compte la météo et le site** : altitude de lancement, température, pression, vent selon l’altitude et éventuellement variations atmosphériques configurables.
- [ ] **Calculer la traînée selon le régime** : dépendance du coefficient de traînée au nombre de Mach, transition transsonique et supersonique, et inclinaison du véhicule par rapport à l’écoulement.
- [ ] **Ajouter le vent relatif** : calculer la vitesse de l’air par rapport à la fusée au lieu d’utiliser uniquement sa vitesse par rapport au sol.
- [ ] **Modéliser la portance et les forces latérales** lorsque l’orientation du véhicule ou des gouvernes les rendent pertinentes.

## Priorité 3 — passer à une trajectoire spatiale

- [ ] **Étendre l’état de la simulation en 2D puis 3D** : position et vitesse sous forme de vecteurs, orientation du véhicule et trajectoire dépendant de la poussée et de la gravité.
- [ ] **Modéliser la gravité selon la distance** au centre de la Terre, plutôt qu’avec une accélération constante. Ajouter si nécessaire la rotation de la Terre et le référentiel utilisé.
- [ ] **Ajouter le pilotage et le guidage** : inclinaison progressive (« gravity turn »), maintien d’attitude, lois de guidage et objectifs de trajectoire.
- [ ] **Définir des objectifs orbitaux** : altitude, vitesse, inclinaison, apogée et périgée. Une altitude cible seule ne permet pas de déterminer si une orbite a été atteinte.
- [ ] **Pour une mission lunaire**, simuler les trajectoires Terre–Lune, les référentiels et l’influence gravitationnelle des corps concernés, puis définir des objectifs de transfert, d’approche et d’insertion. La distance moyenne Terre–Lune ne doit pas servir de simple altitude cible.

## Priorité 4 — modéliser moteur, étages et véhicule

- [ ] **Paramétrer les moteurs** : poussée variable, impulsion spécifique, débit massique, allumage et arrêt, limites de fonctionnement et performance selon la pression ambiante.
- [ ] **Ajouter plusieurs moteurs** et leur état individuel, y compris les pannes ou arrêts moteurs si ces scénarios sont souhaités.
- [ ] **Implémenter les étages** : séparation, masse larguée, séquence d’allumage et moteurs propres à chaque étage.
- [ ] **Représenter les réservoirs et consommables** : plusieurs propergols, réserves inutilisables, pressurisation ou pertes si le niveau de détail le justifie.
- [ ] **Inclure les caractéristiques du véhicule** : dimensions, centre de masse, inertie, surfaces aérodynamiques et variation de masse pendant le vol.
- [ ] **Ajouter les limites et contraintes** : pression dynamique maximale, accélération maximale, chauffage aérodynamique, contraintes structurelles et marges de propergol.

## Priorité 5 — scénarios, résultats et expérience utilisateur

- [ ] **Déplacer les constantes dans une configuration** de mission et de véhicule, avec validation des paramètres avant le lancement.
- [ ] **Séparer le moteur de simulation de l’affichage** : le calcul doit pouvoir tourner rapidement, sans effacer l’écran ni attendre en temps réel à chaque pas.
- [ ] **Enregistrer les résultats** dans un format exploitable (CSV, par exemple) : temps, position, altitude, vitesse, accélération, masse, carburant, poussée et forces.
- [ ] **Afficher des courbes et indicateurs** : trajectoire, accélération, poussée, pression dynamique, apogée, vitesse maximale et masse restante.
- [ ] **Ajouter des scénarios reproductibles** et permettre de comparer plusieurs véhicules ou stratégies de lancement.
- [ ] **Gérer proprement les erreurs d’entrée, les interruptions et les fins de simulation**, avec un résumé clair de réussite ou d’échec.

## Priorité 6 — validation et niveaux de fidélité

- [ ] **Comparer les calculs à des cas de référence** analytiques (chute libre, orbite idéale, traînée simple) et à des données publiées pour les scénarios choisis.
- [ ] **Documenter les hypothèses, limites et sources des paramètres** afin que les résultats ne paraissent pas plus précis que le modèle.
- [ ] **Mesurer la sensibilité aux paramètres et au pas de temps**, puis fixer des tolérances acceptables pour les résultats.
- [ ] **Définir des niveaux de simulation** (pédagogique, atmosphérique détaillé, orbital) pour pouvoir accroître le réalisme progressivement sans rendre chaque scénario inutilement complexe.

## Ordre conseillé

1. Fiabiliser les masses, le débit, les forces et les événements de vol (Priorité 1).
2. Ajouter des tests et un modèle atmosphérique cohérent (Priorités 1 et 2).
3. Séparer simulation, configuration et sorties pour permettre des scénarios reproductibles (Priorité 5).
4. Introduire les vecteurs, la gravité variable et le guidage avant de viser une orbite (Priorité 3).
5. Ajouter étages, contraintes et validation sur des données de référence (Priorités 4 et 6).
6. Ne développer un scénario lunaire qu’après la validation des trajectoires orbitales.
