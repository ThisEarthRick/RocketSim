#ifndef PHYSICS_H
#define PHYSICS_H

#include "rocket.h"

extern const float GRAVITY;         // 9.81 m/s^2
extern const float DENSITE_AIR_SOL; // densite de l'air au niveau de la mer (kg/m^3)
extern const float HAUTEUR_ECHELLE; // hauteur typique ou l'air devient ~3x plus rare (m)

// Densite de l'air selon l'altitude.
// Plus on monte, plus l'air se rarefie (modele exponentiel simple).
float CalculerDensiteAir(float altitude);

// Force de resistance de l'air (toujours positive = magnitude).
// Elle freine TOUJOURS dans le sens inverse du mouvement.
float CalculerResistanceAir(float velocity, float altitude, const VehicleParams *vehicle);

// Plafond de vitesse "naturel" (vitesse terminale).
// C'est la vitesse ou poussee = poids + resistance :
//   thrust - masse*g = 0.5 * rho * vMax^2 * Cd * A
// Donc vMax depend de : thrust, masse (donc carburant), et densite (resistance).
float CalculerVitesseMax(float thrust, float totalMass, float altitude, const VehicleParams *vehicle);

#endif // PHYSICS_H
