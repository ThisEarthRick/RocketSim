#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include "rocket.h"
#include "simulation.h"

typedef enum {
    MISSION_IDLE = 0,
    MISSION_RUNNING,
    MISSION_SUCCESS,
    MISSION_FAILURE
} MissionStatus;

typedef struct {
    int socketFd;
} DisplayServer;

// Demarre le serveur local qui expose l'interface et la telemetrie.
bool StartDisplay(DisplayServer *server);

// Traite les requetes en attente de l'interface web (lecture et commandes).
void HandleDisplayRequests(DisplayServer *server, Rocket *rocket,
                           SimulationState *sim, MissionStatus *status);

// Arrete le serveur local.
void StopDisplay(DisplayServer *server);

// Affiche le resultat final de la mission.
void DisplayMissionResult(bool success);

#endif // DISPLAY_H
