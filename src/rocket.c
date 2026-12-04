#include "rocket.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const float MASS_EPSILON = 1e-2f;     // tolerance pour verification de masse (kg)
const float THRUST_EPSILON = 1.0f;    // tolerance pour verification de poussee (N)
const float STANDARD_GRAVITY = 9.80665f; // gravite standard g0 (m/s^2)

float ComputeExhaustVelocity(float specificImpulse)
{
    if (!isfinite(specificImpulse) || specificImpulse <= 0.0f)
        return 0.0f;
    return specificImpulse * STANDARD_GRAVITY;
}

float ComputeThrust(float massFlowRate, float specificImpulse)
{
    if (!isfinite(massFlowRate) || massFlowRate <= 0.0f)
        return 0.0f;
    return massFlowRate * ComputeExhaustVelocity(specificImpulse);
}

void ShutdownEngine(Rocket *rocket)
{
    if (rocket == NULL)
        return;
    rocket->engineActive = false;
    rocket->currentMassFlowRate = 0.0f;
    rocket->currentThrust = 0.0f;
}

Rocket InitRocket(VehicleParams vehicle, EngineParams engine)
{
    engine.nominalThrust = ComputeThrust(engine.massFlowRate, engine.specificImpulse);

    Rocket rocket = {0};
    rocket.vehicle = vehicle;
    rocket.engine = engine;
    rocket.initialMass = vehicle.emptyMass + vehicle.propellantMass;
    rocket.remainingPropellant = vehicle.propellantMass;
    rocket.currentMass = rocket.initialMass;
    rocket.burnTimeElapsed = 0.0f;
    rocket.altitude = 0.0f;
    rocket.velocity = 0.0f;

    bool canBurn = vehicle.propellantMass > 0.0f &&
                   engine.burnDuration > 0.0f &&
                   engine.massFlowRate > 0.0f &&
                   engine.specificImpulse > 0.0f;
    if (canBurn)
    {
        rocket.engineActive = true;
        rocket.currentMassFlowRate = engine.massFlowRate;
        rocket.currentThrust = engine.nominalThrust;
    }
    else
    {
        ShutdownEngine(&rocket);
    }

    return rocket;
}

bool VerifyRocketParameters(const Rocket *rocket)
{
    if (rocket == NULL)
    {
        fprintf(stderr, "Erreur: pointeur Rocket NULL.\n");
        return false;
    }

    const VehicleParams *v = &rocket->vehicle;
    const EngineParams *e = &rocket->engine;

    if (v->emptyMass <= 0.0f || !isfinite(v->emptyMass))
    {
        fprintf(stderr, "Erreur: la masse a vide doit etre > 0 (recu %.2f kg).\n", v->emptyMass);
        return false;
    }
    if (v->propellantMass < 0.0f || !isfinite(v->propellantMass))
    {
        fprintf(stderr, "Erreur: la masse de propergol doit etre >= 0 (recu %.2f kg).\n", v->propellantMass);
        return false;
    }
    if (v->referenceArea <= 0.0f || !isfinite(v->referenceArea))
    {
        fprintf(stderr, "Erreur: l'aire de reference doit etre > 0 (recu %.2f m^2).\n", v->referenceArea);
        return false;
    }
    if (v->dragCoefficient < 0.0f || !isfinite(v->dragCoefficient))
    {
        fprintf(stderr, "Erreur: le coefficient de trainee doit etre >= 0 (recu %.2f).\n", v->dragCoefficient);
        return false;
    }
    if (e->specificImpulse < 0.0f || !isfinite(e->specificImpulse))
    {
        fprintf(stderr, "Erreur: l'impulsion specifique doit etre >= 0 (recu %.2f s).\n", e->specificImpulse);
        return false;
    }
    if (e->massFlowRate < 0.0f || !isfinite(e->massFlowRate))
    {
        fprintf(stderr, "Erreur: le debit massique doit etre >= 0 (recu %.2f kg/s).\n", e->massFlowRate);
        return false;
    }
    if (e->burnDuration < 0.0f || !isfinite(e->burnDuration))
    {
        fprintf(stderr, "Erreur: la duree de combustion doit etre >= 0 (recu %.2f s).\n", e->burnDuration);
        return false;
    }
    if (e->nominalThrust < 0.0f || !isfinite(e->nominalThrust))
    {
        fprintf(stderr, "Erreur: la poussee nominale doit etre >= 0 (recu %.2f N).\n", e->nominalThrust);
        return false;
    }
    if (e->massFlowRate > 0.0f && (e->specificImpulse <= 0.0f || e->burnDuration <= 0.0f))
    {
        fprintf(stderr, "Erreur: un moteur avec debit > 0 doit avoir Isp > 0 et duree > 0.\n");
        return false;
    }

    // Verification de la poussee nominale calculee = debit massique * Isp * g0
    float expectedThrust = ComputeThrust(e->massFlowRate, e->specificImpulse);
    float thrustTolerance = fmaxf(THRUST_EPSILON, 1e-4f * expectedThrust);
    if (fabsf(e->nominalThrust - expectedThrust) > thrustTolerance)
    {
        fprintf(stderr,
                "Erreur: poussee nominale incoherente (%.2f N != debit * Isp * g0 = %.2f N).\n",
                e->nominalThrust, expectedThrust);
        return false;
    }

    // Verification de la masse initiale = masse a vide + masse de propergol
    float expectedInitialMass = v->emptyMass + v->propellantMass;
    if (fabsf(rocket->initialMass - expectedInitialMass) > MASS_EPSILON)
    {
        fprintf(stderr,
                "Erreur: masse initiale incoherente (%.2f kg != emptyMass + propellantMass = %.2f kg).\n",
                rocket->initialMass, expectedInitialMass);
        return false;
    }

    if (fabsf(rocket->currentMass - expectedInitialMass) > MASS_EPSILON)
    {
        fprintf(stderr,
                "Erreur: masse courante initiale incoherente (%.2f kg != %.2f kg).\n",
                rocket->currentMass, expectedInitialMass);
        return false;
    }

    if (fabsf(rocket->remainingPropellant - v->propellantMass) > MASS_EPSILON)
    {
        fprintf(stderr,
                "Erreur: propergol restant initial incoherent (%.2f kg != %.2f kg).\n",
                rocket->remainingPropellant, v->propellantMass);
        return false;
    }

    // Verification de coherence entre propergol embarque, debit massique et duree de combustion
    float plannedPropellantUse = e->massFlowRate * e->burnDuration;
    if (plannedPropellantUse > v->propellantMass + MASS_EPSILON)
    {
        fprintf(stderr,
                "Erreur: la combustion prevue (%.2f kg) depasse le propergol embarque (%.2f kg).\n",
                plannedPropellantUse, v->propellantMass);
        return false;
    }

    return true;
}

int RunParameterChecks(const Rocket *rocket)
{
    if (!VerifyRocketParameters(rocket))
        return EXIT_FAILURE;

    // Cas negatif : masse initiale ne correspond pas a emptyMass + propellantMass
    Rocket badMass = *rocket;
    badMass.initialMass += 100.0f;
    if (VerifyRocketParameters(&badMass))
    {
        fprintf(stderr, "Echec du test: une masse initiale incoherente aurait du etre rejetee.\n");
        return EXIT_FAILURE;
    }

    // Cas negatif : combustion depassant le propergol disponible
    Rocket badBurn = *rocket;
    badBurn.engine.burnDuration += 10.0f;
    if (VerifyRocketParameters(&badBurn))
    {
        fprintf(stderr, "Echec du test: une duree de combustion excessive aurait du etre rejetee.\n");
        return EXIT_FAILURE;
    }

    // Cas negatif : poussee nominale choisie independamment du debit et de l'Isp
    Rocket badThrust = *rocket;
    badThrust.engine.nominalThrust += 1000.0f;
    if (VerifyRocketParameters(&badThrust))
    {
        fprintf(stderr, "Echec du test: une poussee nominale incoherente aurait du etre rejetee.\n");
        return EXIT_FAILURE;
    }

    // Cas negatif : debit positif avec impulsion specifique nulle
    Rocket badIsp = *rocket;
    badIsp.engine.specificImpulse = 0.0f;
    badIsp.engine.nominalThrust = 0.0f;
    if (VerifyRocketParameters(&badIsp))
    {
        fprintf(stderr, "Echec du test: un moteur avec debit > 0 et Isp <= 0 aurait du etre rejete.\n");
        return EXIT_FAILURE;
    }

    printf("Verification des parametres vehicule/moteur OK :\n");
    printf("  Masse a vide         : %.1f kg\n", rocket->vehicle.emptyMass);
    printf("  Masse propergol      : %.1f kg\n", rocket->vehicle.propellantMass);
    printf("  Masse initiale       : %.1f kg (emptyMass + propellantMass = %.1f kg)\n",
           rocket->initialMass, rocket->vehicle.emptyMass + rocket->vehicle.propellantMass);
    printf("  Aire de reference    : %.2f m^2\n", rocket->vehicle.referenceArea);
    printf("  Coeff. de trainee    : %.2f\n", rocket->vehicle.dragCoefficient);
    printf("  Impulsion specifique : %.1f s (ve = %.1f m/s)\n",
           rocket->engine.specificImpulse, ComputeExhaustVelocity(rocket->engine.specificImpulse));
    printf("  Debit massique       : %.1f kg/s\n", rocket->engine.massFlowRate);
    printf("  Poussee calculee     : %.0f N\n", rocket->engine.nominalThrust);
    printf("  Duree combustion     : %.1f s\n", rocket->engine.burnDuration);
    return EXIT_SUCCESS;
}
