#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <math.h>

// Distance terre - lune --> 384'467km --> 384'467'000m
// Fin atmosphere terre --> ~100km - ~120km --> 100'000m - 120'000

typedef struct{
    float emptyMass; // masse a vide de la fusee (kg)
    float fuel; // masse de carburant restant (kg)
    float propellant; // masse de propulsant (kg)
    float thrust; // poussee du moteur (Newtons)
    float altitude; // hauteur actuelle (m)
    float velocity; // vitesse verticale (m/s)
}Rocket;

const float GRAVITY = 9.81f;          // 9.81 m/s^2
const float DT = 0.1f;                // petit pas de temps (s)
const float DIST_EARTH_MOON = 384467000; // m (info / futur)

// --- Resistance de l'air ---
// Formule : F_drag = 0.5 * densite * vitesse^2 * Cd * aire
const float DENSITE_AIR_SOL = 1.225f; // densite de l'air au niveau de la mer (kg/m^3)
const float COEFF_TRAINEE = 0.5f;     // Cd : "forme" de la fusee (plus grand = plus de frein)
const float AIRE_FRONTALE = 5.0f;     // surface qui "pousse" contre l'air (m^2)
const float HAUTEUR_ECHELLE = 8500.0f;// hauteur typique ou l'air devient ~3x plus rare (m)

// Densite de l'air selon l'altitude.
// Plus on monte, plus l'air se rarefie (modele exponentiel simple).
float CalculerDensiteAir(float altitude)
{
    if (altitude < 0)
        altitude = 0;
    return DENSITE_AIR_SOL * expf(-altitude / HAUTEUR_ECHELLE);
}

// Force de resistance de l'air (toujours positive = magnitude).
// Elle freine TOUJOURS dans le sens inverse du mouvement.
float CalculerResistanceAir(float velocity, float altitude)
{
    float densite = CalculerDensiteAir(altitude);
    // 0.5 * rho * v^2 * Cd * A
    return 0.5f * densite * velocity * velocity * COEFF_TRAINEE * AIRE_FRONTALE;
}

// Plafond de vitesse "naturel" (vitesse terminale).
// C'est la vitesse ou poussee = poids + resistance :
//   thrust - masse*g = 0.5 * rho * vMax^2 * Cd * A
// Donc vMax depend de : thrust, masse (donc carburant), et densite (resistance).
float CalculerVitesseMax(float thrust, float totalMass, float altitude)
{
    float densite = CalculerDensiteAir(altitude);
    float forceExcedentaire = thrust - (GRAVITY * totalMass);

    // Pas assez de poussee pour monter
    if (forceExcedentaire <= 0.0f)
        return 0.0f;
    // Quasi-vide : pas de frein aerodynamique
    if (densite < 0.001f)
        return 99999.0f;

    return sqrtf((2.0f * forceExcedentaire) / (densite * COEFF_TRAINEE * AIRE_FRONTALE));
}

int main(void)
{
    Rocket rocket = {0};
    rocket.emptyMass = 50000; // masse a vide (kg)
    rocket.propellant = 142000; // en kg
    rocket.thrust = 800000;
    rocket.fuel = 15000;
    float time = 0; // temps ecoule (s)
    float targetAltitude = DIST_EARTH_MOON;
    float netForce = 0;
    float acceleration;
    float resistanceAir = 0;
    float vitesseMax = 0;
    float densiteAir = 0;

    while (rocket.altitude < targetAltitude && rocket.altitude >= 0)
    {
        if (rocket.fuel > 0)
        {
            rocket.fuel -= 200 * DT;

            if (rocket.fuel < 0)
                rocket.fuel = 0;
        }
        else
            rocket.thrust = 0;

        float totalMass = rocket.emptyMass + rocket.fuel;
        densiteAir = CalculerDensiteAir(rocket.altitude);
        resistanceAir = CalculerResistanceAir(rocket.velocity, rocket.altitude);
        vitesseMax = CalculerVitesseMax(rocket.thrust, totalMass, rocket.altitude);

        // Force nette :
        //   en montee  : poussee - poids - resistance
        //   en descente: poussee - poids + resistance  (l'air freine la chute)
        if (rocket.velocity > 0)
            netForce = rocket.thrust - (GRAVITY * totalMass) - resistanceAir;
        else if (rocket.velocity < 0)
            netForce = rocket.thrust - (GRAVITY * totalMass) + resistanceAir;
        else
            netForce = rocket.thrust - (GRAVITY * totalMass);

        // Acceleration = Force nette / Masse
        acceleration = netForce / totalMass;

        // Nouvelle vitesse
        rocket.velocity = rocket.velocity + (acceleration * DT);

        // Soft-plafond : on ne depasse pas la vitesse max theorique
        if (rocket.thrust > 0 && vitesseMax > 0 && rocket.velocity > vitesseMax)
            rocket.velocity = vitesseMax;

        // Nouvelle altitude
        rocket.altitude = rocket.altitude + (rocket.velocity * DT);
        time += DT;

        system("clear");
        printf("-----RocketSim-----");
        printf("\n\n");
        printf("Target Altitude     : %0.2fm\n", targetAltitude);
        printf("Courent Altitude    : %0.2fm\n", rocket.altitude);
        printf("Velocity            : %0.2fm/s\n", rocket.velocity);
        printf("Vitesse max         : %0.2fm/s\n", vitesseMax);
        printf("Air resistance      : %0.0fN\n", resistanceAir);
        printf("Air density         : %0.3fkg/m3\n", densiteAir);
        printf("Fuel left           : %0.1fkg\n", rocket.fuel);
        printf("Thrust              : %0.0fN\n", rocket.thrust);
        printf("Mass                : %0.1fkg\n", totalMass);
        printf("Time                : %0.1fs\n", time);
        usleep(100000);
    }
    if (!(rocket.altitude < targetAltitude))
        printf("\nSuccess!! :)\n");
    else
        printf("\nFailure.. :(\n");
}
