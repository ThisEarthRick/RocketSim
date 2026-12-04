#ifndef ROCKET_H
#define ROCKET_H

#include <stdbool.h>

extern const float MASS_EPSILON;     // tolerance pour verification de masse (kg)
extern const float THRUST_EPSILON;   // tolerance pour verification de poussee (N)
extern const float STANDARD_GRAVITY; // gravite standard g0 pour Isp (m/s^2)

// Parametres structurels et aerodynamiques du vehicule
typedef struct {
    float emptyMass;       // masse a vide de la fusee (kg)
    float propellantMass;  // masse initiale de propergol (kg)
    float referenceArea;   // aire de reference / frontale (m^2)
    float dragCoefficient; // coefficient de trainee Cd (sans unite)
} VehicleParams;

// Parametres nominaux du moteur
typedef struct {
    float specificImpulse; // impulsion specifique Isp (s)
    float massFlowRate;    // debit massique nominal de propergol (kg/s)
    float burnDuration;    // duree maximale de combustion (s)
    float nominalThrust;   // poussee nominale calculee = massFlowRate * Isp * g0 (N)
} EngineParams;

// Etat complet de la fusee en vol
typedef struct {
    VehicleParams vehicle;
    EngineParams engine;
    float initialMass;         // masse initiale attendue = emptyMass + propellantMass (kg)
    float remainingPropellant; // masse de propergol restant (kg)
    float currentMass;         // masse totale actuelle (kg)
    float currentMassFlowRate; // debit massique effectif courant (kg/s)
    float currentThrust;       // poussee actuelle (N)
    float burnTimeElapsed;     // duree de combustion ecoulee (s)
    bool engineActive;         // true tant que le moteur est actif, false apres arret
    float altitude;            // hauteur actuelle (m)
    float velocity;            // vitesse verticale (m/s)
} Rocket;

// Calcule la vitesse d'ejection effective (m/s) a partir de l'impulsion specifique (s).
float ComputeExhaustVelocity(float specificImpulse);

// Calcule la poussee (N) a partir du debit massique (kg/s) et de l'impulsion specifique (s).
float ComputeThrust(float massFlowRate, float specificImpulse);

// Coupe le moteur (debit massique et poussee nuls).
void ShutdownEngine(Rocket *rocket);

// Initialise une fusee a partir des parametres vehicule et moteur.
Rocket InitRocket(VehicleParams vehicle, EngineParams engine);

// Verifie la coherence des parametres vehicule/moteur et de la masse initiale.
bool VerifyRocketParameters(const Rocket *rocket);

// Execute des verifications unitaires simples sur les parametres vehicule/moteur.
int RunParameterChecks(const Rocket *rocket);

#endif // ROCKET_H
