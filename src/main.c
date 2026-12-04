#define _DEFAULT_SOURCE

#include "rocket.h"
#include "simulation.h"
#include "display.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t keepRunning = 1;

static void HandleSignal(int sig)
{
    (void)sig;
    keepRunning = 0;
}

int main(int argc, char **argv)
{
    VehicleParams vehicle = {
        .emptyMass = 50000.0f,     // kg
        .propellantMass = 15000.0f,// kg
        .referenceArea = 5.0f,     // m^2
        .dragCoefficient = 0.5f    // sans unite
    };

    EngineParams engine = {
        .specificImpulse = 408.0f, // s (ve = Isp * g0 ~= 4001 m/s)
        .massFlowRate = 200.0f,    // kg/s
        .burnDuration = 75.0f      // s (200 kg/s * 75 s = 15000 kg)
    };

    Rocket rocket = InitRocket(vehicle, engine);

    if (argc > 1 && strcmp(argv[1], "--check") == 0)
    {
        if (RunParameterChecks(&rocket) != EXIT_SUCCESS)
            return EXIT_FAILURE;
        return RunPropulsionChecks();
    }

    if (!VerifyRocketParameters(&rocket))
        return EXIT_FAILURE;

    signal(SIGINT, HandleSignal);
    signal(SIGTERM, HandleSignal);

    SimulationState sim = InitSimulation(DIST_EARTH_MOON);
    MissionStatus status = MISSION_IDLE;
    DisplayServer display = {.socketFd = -1};

    if (!StartDisplay(&display))
        return EXIT_FAILURE;

    printf("Interface RocketSim : http://127.0.0.1:8080\n");
    printf("En attente du lancement depuis l'interface web (Ctrl+C pour quitter).\n");
    fflush(stdout);

    while (keepRunning)
    {
        HandleDisplayRequests(&display, &rocket, &sim, &status);

        if (status == MISSION_RUNNING)
        {
            if (IsSimulationRunning(&rocket, &sim))
            {
                StepSimulation(&rocket, &sim, DT);
                if (!IsSimulationRunning(&rocket, &sim))
                {
                    bool success = IsMissionSuccess(&rocket, &sim);
                    status = success ? MISSION_SUCCESS : MISSION_FAILURE;
                    DisplayMissionResult(success);
                }
            }
            else
            {
                bool success = IsMissionSuccess(&rocket, &sim);
                status = success ? MISSION_SUCCESS : MISSION_FAILURE;
                DisplayMissionResult(success);
            }
            usleep(100000);
        }
        else
        {
            usleep(25000);
        }
    }

    StopDisplay(&display);

    return EXIT_SUCCESS;
}
