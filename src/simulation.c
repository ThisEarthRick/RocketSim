#include "simulation.h"
#include "physics.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const float DT = 0.1f;                   // petit pas de temps (s)
const float DIST_EARTH_MOON = 384467000; // m (info / futur)

// Met a jour la consommation de propergol, la masse et la poussee sur le pas dt.
// Retourne la poussee moyenne appliquee pendant dt (N) et indique si le moteur doit couper en fin de pas.
static float UpdateEngineBurn(Rocket *rocket, float dt, bool *outCutoffAfterStep)
{
    *outCutoffAfterStep = false;

    if (!rocket->engineActive)
    {
        ShutdownEngine(rocket);
        return 0.0f;
    }

    float remainingBurnTime = rocket->engine.burnDuration - rocket->burnTimeElapsed;
    if (rocket->remainingPropellant <= 0.0f ||
        remainingBurnTime <= 0.0f ||
        rocket->engine.massFlowRate <= 0.0f ||
        rocket->engine.specificImpulse <= 0.0f)
    {
        ShutdownEngine(rocket);
        return 0.0f;
    }

    float burnDt = (dt < remainingBurnTime) ? dt : remainingBurnTime;
    float consumed = rocket->engine.massFlowRate * burnDt;

    if (consumed >= rocket->remainingPropellant)
    {
        consumed = rocket->remainingPropellant;
        burnDt = consumed / rocket->engine.massFlowRate;
        rocket->remainingPropellant = 0.0f;
        *outCutoffAfterStep = true;
    }
    else
    {
        rocket->remainingPropellant -= consumed;
        if (rocket->burnTimeElapsed + burnDt >= rocket->engine.burnDuration)
            *outCutoffAfterStep = true;
    }

    rocket->burnTimeElapsed += burnDt;
    rocket->currentMassFlowRate = consumed / dt;
    rocket->currentThrust = ComputeThrust(rocket->currentMassFlowRate, rocket->engine.specificImpulse);
    rocket->currentMass -= consumed;
    if (rocket->remainingPropellant <= 0.0f || rocket->currentMass < rocket->vehicle.emptyMass)
    {
        if (rocket->remainingPropellant <= 0.0f)
            rocket->currentMass = rocket->vehicle.emptyMass;
    }

    return rocket->currentThrust;
}

SimulationState InitSimulation(float targetAltitude)
{
    SimulationState sim = {0};
    sim.targetAltitude = targetAltitude;
    return sim;
}

bool IsSimulationRunning(const Rocket *rocket, const SimulationState *sim)
{
    return rocket->altitude < sim->targetAltitude && rocket->altitude >= 0.0f;
}

void StepSimulation(Rocket *rocket, SimulationState *sim, float dt)
{
    if (rocket == NULL || sim == NULL || dt <= 0.0f)
        return;

    bool cutoffAfterStep = false;
    float stepThrust = UpdateEngineBurn(rocket, dt, &cutoffAfterStep);

    sim->airDensity = CalculerDensiteAir(rocket->altitude);
    sim->airResistance = CalculerResistanceAir(rocket->velocity, rocket->altitude, &rocket->vehicle);
    sim->maxVelocity = CalculerVitesseMax(stepThrust, rocket->currentMass, rocket->altitude, &rocket->vehicle);

    // Force nette :
    //   en montee  : poussee - poids - resistance
    //   en descente: poussee - poids + resistance  (l'air freine la chute)
    if (rocket->velocity > 0)
        sim->netForce = stepThrust - (GRAVITY * rocket->currentMass) - sim->airResistance;
    else if (rocket->velocity < 0)
        sim->netForce = stepThrust - (GRAVITY * rocket->currentMass) + sim->airResistance;
    else
        sim->netForce = stepThrust - (GRAVITY * rocket->currentMass);

    // Acceleration = Force nette / Masse
    sim->acceleration = sim->netForce / rocket->currentMass;

    // Nouvelle vitesse
    rocket->velocity = rocket->velocity + (sim->acceleration * dt);

    // Soft-plafond : on ne depasse pas la vitesse max theorique
    if (stepThrust > 0 && sim->maxVelocity > 0 && rocket->velocity > sim->maxVelocity)
        rocket->velocity = sim->maxVelocity;

    // Nouvelle altitude
    rocket->altitude = rocket->altitude + (rocket->velocity * dt);
    sim->time += dt;

    if (cutoffAfterStep)
        ShutdownEngine(rocket);
}

bool IsMissionSuccess(const Rocket *rocket, const SimulationState *sim)
{
    return !(rocket->altitude < sim->targetAltitude);
}

int RunPropulsionChecks(void)
{
    VehicleParams vehicle = {
        .emptyMass = 1000.0f,
        .propellantMass = 500.0f,
        .referenceArea = 2.0f,
        .dragCoefficient = 0.5f,
    };
    EngineParams engine = {
        .specificImpulse = 300.0f,
        .massFlowRate = 100.0f,
        .burnDuration = 5.0f,
    };

    Rocket rocket = InitRocket(vehicle, engine);
    SimulationState sim = InitSimulation(100000.0f);

    float expectedThrust = ComputeThrust(100.0f, 300.0f);
    if (fabsf(rocket.engine.nominalThrust - expectedThrust) > THRUST_EPSILON)
    {
        fprintf(stderr, "Echec du test propulsion: poussee nominale inattendue.\n");
        return EXIT_FAILURE;
    }

    // Pas 1 : evolution explicite de la masse via le debit massique (100 kg/s * 1 s = 100 kg)
    StepSimulation(&rocket, &sim, 1.0f);
    if (fabsf(rocket.remainingPropellant - 400.0f) > MASS_EPSILON ||
        fabsf(rocket.currentMass - 1400.0f) > MASS_EPSILON ||
        !rocket.engineActive ||
        fabsf(rocket.currentThrust - expectedThrust) > THRUST_EPSILON)
    {
        fprintf(stderr, "Echec du test propulsion: masse ou poussee incorrecte apres 1 s.\n");
        return EXIT_FAILURE;
    }

    // Pas 2..5 : epuisement du propergol et arret automatique du moteur
    for (int i = 0; i < 4; ++i)
        StepSimulation(&rocket, &sim, 1.0f);

    if (rocket.engineActive ||
        fabsf(rocket.remainingPropellant) > MASS_EPSILON ||
        fabsf(rocket.currentMass - vehicle.emptyMass) > MASS_EPSILON ||
        rocket.currentMassFlowRate != 0.0f ||
        rocket.currentThrust != 0.0f)
    {
        fprintf(stderr, "Echec du test propulsion: le moteur aurait du s'arreter a l'epuisement du propergol.\n");
        return EXIT_FAILURE;
    }

    // Pas supplementaire apres coupure : masse constante et poussee nulle
    StepSimulation(&rocket, &sim, 1.0f);
    if (rocket.engineActive ||
        rocket.remainingPropellant != 0.0f ||
        fabsf(rocket.currentMass - vehicle.emptyMass) > MASS_EPSILON ||
        rocket.currentThrust != 0.0f)
    {
        fprintf(stderr, "Echec du test propulsion: etat invalide apres arret moteur.\n");
        return EXIT_FAILURE;
    }

    // Cas partiel : epuisement du propergol au milieu d'un pas de temps
    VehicleParams partialVehicle = {
        .emptyMass = 1000.0f,
        .propellantMass = 50.0f,
        .referenceArea = 2.0f,
        .dragCoefficient = 0.5f,
    };
    EngineParams partialEngine = {
        .specificImpulse = 300.0f,
        .massFlowRate = 100.0f,
        .burnDuration = 0.5f,
    };
    Rocket partialRocket = InitRocket(partialVehicle, partialEngine);
    SimulationState partialSim = InitSimulation(100000.0f);

    StepSimulation(&partialRocket, &partialSim, 1.0f);
    float expectedPartialThrust = ComputeThrust(50.0f, 300.0f); // 50 kg / 1.0 s = 50 kg/s moyen
    float expectedNetForce = expectedPartialThrust - (GRAVITY * partialVehicle.emptyMass);
    if (partialRocket.engineActive ||
        partialRocket.remainingPropellant != 0.0f ||
        fabsf(partialRocket.currentMass - partialVehicle.emptyMass) > MASS_EPSILON ||
        partialRocket.currentThrust != 0.0f ||
        fabsf(partialSim.netForce - expectedNetForce) > THRUST_EPSILON)
    {
        fprintf(stderr, "Echec du test propulsion: pas partiel d'epuisement incorrect.\n");
        return EXIT_FAILURE;
    }

    // Cas nominal sur 750 pas de DT = 0.1 s (75 s de combustion complete)
    VehicleParams nomVehicle = {
        .emptyMass = 50000.0f,
        .propellantMass = 15000.0f,
        .referenceArea = 5.0f,
        .dragCoefficient = 0.5f,
    };
    EngineParams nomEngine = {
        .specificImpulse = 408.0f,
        .massFlowRate = 200.0f,
        .burnDuration = 75.0f,
    };
    Rocket nomRocket = InitRocket(nomVehicle, nomEngine);
    SimulationState nomSim = InitSimulation(DIST_EARTH_MOON);
    for (int i = 0; i < 750; ++i)
        StepSimulation(&nomRocket, &nomSim, DT);

    if (nomRocket.engineActive ||
        fabsf(nomRocket.remainingPropellant) > MASS_EPSILON ||
        fabsf(nomRocket.currentMass - nomVehicle.emptyMass) > MASS_EPSILON ||
        nomRocket.currentThrust != 0.0f)
    {
        fprintf(stderr,
                "Echec du test propulsion 750 pas: active=%d prop=%.4f kg masse=%.2f kg thrust=%.2f N.\n",
                nomRocket.engineActive, nomRocket.remainingPropellant,
                nomRocket.currentMass, nomRocket.currentThrust);
        return EXIT_FAILURE;
    }

    printf("Verification propulsion (debit massique, poussee calculee, arret moteur) OK.\n");
    return EXIT_SUCCESS;
}
