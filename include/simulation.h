#ifndef SIMULATION_H
#define SIMULATION_H

#include <stdbool.h>
#include "rocket.h"

// Distance terre - lune --> 384'467km --> 384'467'000m
// Fin atmosphere terre --> ~100km - ~120km --> 100'000m - 120'000
extern const float DT;              // petit pas de temps (s)
extern const float DIST_EARTH_MOON; // m (info / futur)

// Etat courant de la simulation
typedef struct {
    float time;           // temps ecoule (s)
    float targetAltitude; // altitude cible (m)
    float netForce;       // force nette (N)
    float acceleration;   // acceleration verticale (m/s^2)
    float airResistance;  // force de trainee (N)
    float maxVelocity;    // vitesse maximale theorique (m/s)
    float airDensity;     // densite de l'air (kg/m^3)
} SimulationState;

// Initialise l'etat de simulation avec une altitude cible.
SimulationState InitSimulation(float targetAltitude);

// Indique si la simulation doit continuer.
bool IsSimulationRunning(const Rocket *rocket, const SimulationState *sim);

// Avance la simulation d'un pas de temps dt.
void StepSimulation(Rocket *rocket, SimulationState *sim, float dt);

// Indique si l'objectif d'altitude a ete atteint.
bool IsMissionSuccess(const Rocket *rocket, const SimulationState *sim);

// Execute des verifications unitaires sur la consommation, la poussee et l'arret moteur.
int RunPropulsionChecks(void);

#endif // SIMULATION_H
