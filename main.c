#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

// Distance terre - lune --> 384'467km
// Fin atmosphere terre --> ~100km ~120km

typedef struct{
    float mass; // masse totale de la fusee (kg)
    float fuel; // masse de carburant restant (kg)
    float thrust; // poussee du moteur (Newtons)
    float altitude; // hauteur actuelle (m)
    float velocity; // vitesse verticale (m/s)
}Rocket;

const float GRAVITY = 9.81; // 9.81 m/s^2
const float DT = 0.1; // petit pas de temps (s)
const float DIST_EARTH_MOON = 384467;

int main(void)
{
    Rocket rocket = {0};
    rocket.mass = 50000;
    rocket.thrust = 800000;
    rocket.fuel = 15000;
    float time = 0; // temps ecoule (s)
    float targetAltitude = 10000;
    int negativeVelocity = 0;
    float netForce = 0;
    float acceleration;

    while (rocket.altitude < targetAltitude && negativeVelocity < 20)
    {
        if (rocket.fuel > 0)
        {
            rocket.fuel -= 200 * DT;
            rocket.mass -= 200 * DT;

            if (rocket.fuel < 0)
                rocket.fuel = 0;
        }
        else
            rocket.thrust = 0;

        // calcule de la force nette : Force nette = Poussee - Poids (le poids = masse * gravite)
        netForce = rocket.thrust - (GRAVITY * rocket.mass);

        // calcul de l'acceleration : Acceleration = Force nette / Masse
        acceleration = netForce / rocket.mass;

        // calcul de la Nouvelle Vitesse : Nouvelle vitesse = Ancienne vitesse + (acceleration * dt)
        rocket.velocity = rocket.velocity + (acceleration * DT);

        // calcul de la Nouvelle altitude : Nouvelle altitude = Ancienne altitude + (vitesse * dt)
        rocket.altitude = rocket.altitude + (rocket.velocity * DT);
        time += DT;
        
        if (rocket.velocity < 0)
            negativeVelocity++;
        else
            negativeVelocity = 0;

        system("clear");
        printf("-----RocketSim-----");
        printf("\n\n");
        printf("Target Altitude     : %0.2fm\n", targetAltitude);
        printf("Courent Altitude    : %0.2fm\n", rocket.altitude);
        printf("Velocity            : %0.2fm/s\n", rocket.velocity);
        printf("Fuel left           : %0.1fkg\n", rocket.fuel);
        printf("Time                : %0.1fs\n", time);
        usleep(100000);
    }
    if (!(rocket.altitude < targetAltitude))
        printf("\nSuccess!! :)\n");
    else
        printf("\nFailure.. :(");
}