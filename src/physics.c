#include "physics.h"

#include <math.h>

const float GRAVITY = 9.81f;           // 9.81 m/s^2
// --- Resistance de l'air ---
// Formule : F_drag = 0.5 * densite * vitesse^2 * Cd * aire
const float DENSITE_AIR_SOL = 1.225f;  // densite de l'air au niveau de la mer (kg/m^3)
const float HAUTEUR_ECHELLE = 8500.0f; // hauteur typique ou l'air devient ~3x plus rare (m)

float CalculerDensiteAir(float altitude)
{
    if (altitude < 0)
        altitude = 0;
    return DENSITE_AIR_SOL * expf(-altitude / HAUTEUR_ECHELLE);
}

float CalculerResistanceAir(float velocity, float altitude, const VehicleParams *vehicle)
{
    float densite = CalculerDensiteAir(altitude);
    // 0.5 * rho * v^2 * Cd * A
    return 0.5f * densite * velocity * velocity * vehicle->dragCoefficient * vehicle->referenceArea;
}

float CalculerVitesseMax(float thrust, float totalMass, float altitude, const VehicleParams *vehicle)
{
    float densite = CalculerDensiteAir(altitude);
    float forceExcedentaire = thrust - (GRAVITY * totalMass);

    // Pas assez de poussee pour monter
    if (forceExcedentaire <= 0.0f)
        return 0.0f;
    // Quasi-vide : pas de frein aerodynamique
    if (densite < 0.001f)
        return 99999.0f;

    return sqrtf((2.0f * forceExcedentaire) / (densite * vehicle->dragCoefficient * vehicle->referenceArea));
}
