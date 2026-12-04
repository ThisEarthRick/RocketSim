#include "display.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define DISPLAY_PORT 8080
#define REQUEST_SIZE 4096

static bool SendAll(int socketFd, const char *data, size_t length)
{
    while (length > 0)
    {
        ssize_t sent = send(socketFd, data, length, MSG_NOSIGNAL);
        if (sent <= 0)
            return false;

        data += sent;
        length -= (size_t)sent;
    }

    return true;
}

static bool SendResponse(int socketFd, const char *status, const char *contentType,
                         const char *body, size_t bodyLength)
{
    char header[256];
    int headerLength = snprintf(header, sizeof(header),
                                "HTTP/1.1 %s\r\n"
                                "Content-Type: %s\r\n"
                                "Content-Length: %zu\r\n"
                                "Cache-Control: no-store\r\n"
                                "Connection: close\r\n"
                                "X-Content-Type-Options: nosniff\r\n\r\n",
                                status, contentType, bodyLength);
    if (headerLength < 0 || (size_t)headerLength >= sizeof(header))
        return false;

    return SendAll(socketFd, header, (size_t)headerLength) &&
           SendAll(socketFd, body, bodyLength);
}

static void SendNotFound(int socketFd)
{
    static const char body[] = "Not found\n";
    SendResponse(socketFd, "404 Not Found", "text/plain; charset=utf-8",
                 body, sizeof(body) - 1);
}

static void SendFile(int socketFd, const char *path, const char *contentType)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
    {
        SendNotFound(socketFd);
        return;
    }

    if (fseek(file, 0, SEEK_END) != 0)
    {
        fclose(file);
        SendNotFound(socketFd);
        return;
    }

    long fileLength = ftell(file);
    if (fileLength < 0 || fseek(file, 0, SEEK_SET) != 0)
    {
        fclose(file);
        SendNotFound(socketFd);
        return;
    }

    char *contents = malloc((size_t)fileLength);
    if (contents == NULL)
    {
        fclose(file);
        static const char body[] = "Internal server error\n";
        SendResponse(socketFd, "500 Internal Server Error",
                     "text/plain; charset=utf-8", body, sizeof(body) - 1);
        return;
    }

    size_t readLength = fread(contents, 1, (size_t)fileLength, file);
    fclose(file);

    if (readLength != (size_t)fileLength)
    {
        free(contents);
        SendNotFound(socketFd);
        return;
    }

    SendResponse(socketFd, "200 OK", contentType, contents, readLength);
    free(contents);
}

static const char *GetFlightStatus(const Rocket *rocket, MissionStatus status)
{
    if (status == MISSION_IDLE)
        return "ON GROUND";
    if (rocket->currentThrust > 0.0f)
        return "BOOST";
    if (rocket->velocity > 0.0f)
        return "COAST";
    if (rocket->velocity < 0.0f)
        return "DESCENT";
    return "ON GROUND";
}

static const char *GetMissionStatusString(MissionStatus status)
{
    switch (status)
    {
    case MISSION_IDLE:
        return "IDLE";
    case MISSION_RUNNING:
        return "RUNNING";
    case MISSION_SUCCESS:
        return "SUCCESS";
    case MISSION_FAILURE:
        return "FAILURE";
    default:
        return "IDLE";
    }
}

static void SendJsonError(int socketFd, const char *status, const char *message)
{
    char body[512];
    int bodyLength = snprintf(body, sizeof(body), "{\"error\":\"%s\"}", message);
    if (bodyLength < 0 || (size_t)bodyLength >= sizeof(body))
    {
        static const char fallback[] = "{\"error\":\"Invalid request\"}";
        SendResponse(socketFd, status, "application/json; charset=utf-8",
                     fallback, sizeof(fallback) - 1);
        return;
    }

    SendResponse(socketFd, status, "application/json; charset=utf-8",
                 body, (size_t)bodyLength);
}

static void SendSimulationState(int socketFd, const Rocket *rocket,
                                const SimulationState *sim,
                                MissionStatus status)
{
    float displayedThrust = (status == MISSION_IDLE) ? 0.0f : rocket->currentThrust;
    float displayedMassFlow = (status == MISSION_IDLE) ? 0.0f : rocket->currentMassFlowRate;
    bool displayedEngineActive = (status == MISSION_IDLE) ? false : rocket->engineActive;
    char body[2048];
    int bodyLength = snprintf(
        body, sizeof(body),
        "{\"time\":%.2f,\"targetAltitude\":%.2f,\"altitude\":%.2f,"
        "\"velocity\":%.2f,\"acceleration\":%.2f,\"maxVelocity\":%.2f,"
        "\"airDensity\":%.4f,\"airResistance\":%.2f,"
        "\"remainingPropellant\":%.2f,\"propellantMass\":%.2f,"
        "\"currentThrust\":%.2f,\"currentMassFlowRate\":%.2f,"
        "\"engineActive\":%s,\"currentMass\":%.2f,"
        "\"emptyMass\":%.2f,\"referenceArea\":%.4f,\"dragCoefficient\":%.4f,"
        "\"specificImpulse\":%.2f,\"nominalThrust\":%.2f,"
        "\"massFlowRate\":%.2f,\"burnDuration\":%.2f,"
        "\"flightStatus\":\"%s\",\"missionStatus\":\"%s\"}",
        sim->time, sim->targetAltitude, rocket->altitude, rocket->velocity,
        sim->acceleration, sim->maxVelocity, sim->airDensity,
        sim->airResistance, rocket->remainingPropellant,
        rocket->vehicle.propellantMass, displayedThrust, displayedMassFlow,
        displayedEngineActive ? "true" : "false", rocket->currentMass,
        rocket->vehicle.emptyMass, rocket->vehicle.referenceArea,
        rocket->vehicle.dragCoefficient, rocket->engine.specificImpulse,
        rocket->engine.nominalThrust, rocket->engine.massFlowRate,
        rocket->engine.burnDuration, GetFlightStatus(rocket, status),
        GetMissionStatusString(status));

    if (bodyLength < 0 || (size_t)bodyLength >= sizeof(body))
    {
        static const char errorBody[] = "Unable to serialize simulation state\n";
        SendResponse(socketFd, "500 Internal Server Error",
                     "text/plain; charset=utf-8", errorBody,
                     sizeof(errorBody) - 1);
        return;
    }

    SendResponse(socketFd, "200 OK", "application/json; charset=utf-8",
                 body, (size_t)bodyLength);
}

static bool StartsWithIgnoreCase(const char *str, const char *prefix)
{
    while (*prefix != '\0')
    {
        if (tolower((unsigned char)*str) != tolower((unsigned char)*prefix))
            return false;
        ++str;
        ++prefix;
    }
    return true;
}

static const char *FindHeaderBodySplit(const char *request, size_t *splitLen)
{
    const char *crlf = strstr(request, "\r\n\r\n");
    if (crlf != NULL)
    {
        *splitLen = 4;
        return crlf;
    }

    const char *lf = strstr(request, "\n\n");
    if (lf != NULL)
    {
        *splitLen = 2;
        return lf;
    }

    return NULL;
}

static bool ParseContentLength(const char *headers, const char *headersEnd,
                               size_t *outLength)
{
    *outLength = 0;
    const char *line = headers;
    while (line < headersEnd)
    {
        if (StartsWithIgnoreCase(line, "Content-Length:"))
        {
            const char *value = line + strlen("Content-Length:");
            while (*value == ' ' || *value == '\t')
                ++value;
            char *endPtr = NULL;
            unsigned long parsed = strtoul(value, &endPtr, 10);
            if (endPtr == value)
                return false;
            *outLength = (size_t)parsed;
            return true;
        }

        const char *nextLine = strchr(line, '\n');
        if (nextLine == NULL || nextLine >= headersEnd)
            break;
        line = nextLine + 1;
    }
    return true;
}

static bool ReadHttpRequest(int clientFd, char *buffer, size_t capacity,
                            const char **outBody, bool *outTooLarge)
{
    *outBody = NULL;
    *outTooLarge = false;

    size_t totalRead = 0;
    const char *headersEnd = NULL;
    size_t splitLen = 0;
    size_t contentLength = 0;
    bool hasHeaders = false;

    while (totalRead < capacity - 1)
    {
        ssize_t received = recv(clientFd, buffer + totalRead,
                                capacity - 1 - totalRead, 0);
        if (received <= 0)
            break;

        totalRead += (size_t)received;
        buffer[totalRead] = '\0';

        if (!hasHeaders)
        {
            headersEnd = FindHeaderBodySplit(buffer, &splitLen);
            if (headersEnd != NULL)
            {
                hasHeaders = true;
                if (!ParseContentLength(buffer, headersEnd, &contentLength))
                    return false;

                size_t headerSize = (size_t)(headersEnd - buffer) + splitLen;
                if (headerSize + contentLength >= capacity)
                {
                    *outTooLarge = true;
                    return false;
                }
            }
        }

        if (hasHeaders)
        {
            size_t headerSize = (size_t)(headersEnd - buffer) + splitLen;
            if (totalRead >= headerSize + contentLength)
            {
                *outBody = buffer + headerSize;
                return true;
            }
        }
    }

    if (totalRead >= capacity - 1)
        *outTooLarge = true;
    return false;
}

static bool ParseJsonFloat(const char *json, const char *key, float *outValue)
{
    char pattern[64];
    int patternLen = snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    if (patternLen <= 0 || (size_t)patternLen >= sizeof(pattern))
        return false;

    const char *cursor = json;
    while ((cursor = strstr(cursor, pattern)) != NULL)
    {
        if (cursor > json)
        {
            const char *prev = cursor - 1;
            while (prev > json && isspace((unsigned char)*prev))
                --prev;
            if (*prev != '{' && *prev != ',' && !isspace((unsigned char)*prev))
            {
                cursor += patternLen;
                continue;
            }
        }

        const char *afterKey = cursor + patternLen;
        while (isspace((unsigned char)*afterKey))
            ++afterKey;

        if (*afterKey != ':')
        {
            cursor += patternLen;
            continue;
        }

        const char *valueStart = afterKey + 1;
        while (isspace((unsigned char)*valueStart))
            ++valueStart;

        char *endPtr = NULL;
        errno = 0;
        float parsed = strtof(valueStart, &endPtr);
        if (endPtr == valueStart || errno == ERANGE || !isfinite(parsed))
            return false;

        const char *afterValue = endPtr;
        while (isspace((unsigned char)*afterValue))
            ++afterValue;
        if (*afterValue != ',' && *afterValue != '}' && *afterValue != '\0')
            return false;

        *outValue = parsed;
        return true;
    }

    return false;
}

static bool ValidateConfig(const VehicleParams *v, const EngineParams *e,
                           float targetAltitude, char *errBuf, size_t errSize)
{
    if (!isfinite(v->emptyMass) || v->emptyMass <= 0.0f)
    {
        snprintf(errBuf, errSize, "La masse a vide doit etre > 0 kg.");
        return false;
    }
    if (!isfinite(v->propellantMass) || v->propellantMass < 0.0f)
    {
        snprintf(errBuf, errSize, "La masse de propergol doit etre >= 0 kg.");
        return false;
    }
    if (!isfinite(v->referenceArea) || v->referenceArea <= 0.0f)
    {
        snprintf(errBuf, errSize, "L'aire de reference doit etre > 0 m2.");
        return false;
    }
    if (!isfinite(v->dragCoefficient) || v->dragCoefficient < 0.0f)
    {
        snprintf(errBuf, errSize, "Le coefficient de trainee doit etre >= 0.");
        return false;
    }
    if (!isfinite(e->specificImpulse) || e->specificImpulse < 0.0f)
    {
        snprintf(errBuf, errSize, "L'impulsion specifique doit etre >= 0 s.");
        return false;
    }
    if (!isfinite(e->massFlowRate) || e->massFlowRate < 0.0f)
    {
        snprintf(errBuf, errSize, "Le debit massique doit etre >= 0 kg/s.");
        return false;
    }
    if (!isfinite(e->burnDuration) || e->burnDuration < 0.0f)
    {
        snprintf(errBuf, errSize, "La duree de combustion doit etre >= 0 s.");
        return false;
    }
    if (e->massFlowRate > 0.0f && (e->specificImpulse <= 0.0f || e->burnDuration <= 0.0f))
    {
        snprintf(errBuf, errSize,
                 "Un moteur avec debit > 0 exige une Isp > 0 et une duree > 0.");
        return false;
    }
    if (e->massFlowRate * e->burnDuration > v->propellantMass + MASS_EPSILON)
    {
        snprintf(errBuf, errSize,
                 "Combustion prevue (%.1f kg) > propergol embarque (%.1f kg).",
                 e->massFlowRate * e->burnDuration, v->propellantMass);
        return false;
    }
    if (!isfinite(targetAltitude) || targetAltitude <= 0.0f)
    {
        snprintf(errBuf, errSize, "L'altitude cible doit etre > 0 m.");
        return false;
    }

    return true;
}

static void HandleStartRequest(int clientFd, const char *body,
                               Rocket *rocket, SimulationState *sim,
                               MissionStatus *status)
{
    if (body == NULL || *body == '\0')
    {
        SendJsonError(clientFd, "400 Bad Request",
                      "Corps JSON manquant pour lancer la simulation.");
        return;
    }

    VehicleParams vehicle = {0};
    EngineParams engine = {0};
    float targetAltitude = 0.0f;

    if (!ParseJsonFloat(body, "emptyMass", &vehicle.emptyMass) ||
        !ParseJsonFloat(body, "propellantMass", &vehicle.propellantMass) ||
        !ParseJsonFloat(body, "referenceArea", &vehicle.referenceArea) ||
        !ParseJsonFloat(body, "dragCoefficient", &vehicle.dragCoefficient) ||
        !ParseJsonFloat(body, "specificImpulse", &engine.specificImpulse) ||
        !ParseJsonFloat(body, "massFlowRate", &engine.massFlowRate) ||
        !ParseJsonFloat(body, "burnDuration", &engine.burnDuration) ||
        !ParseJsonFloat(body, "targetAltitude", &targetAltitude))
    {
        SendJsonError(clientFd, "400 Bad Request",
                      "Parametres manquants ou invalides dans la requete.");
        return;
    }

    char errorMessage[256];
    if (!ValidateConfig(&vehicle, &engine, targetAltitude,
                        errorMessage, sizeof(errorMessage)))
    {
        SendJsonError(clientFd, "400 Bad Request", errorMessage);
        return;
    }

    Rocket candidate = InitRocket(vehicle, engine);
    if (!VerifyRocketParameters(&candidate))
    {
        SendJsonError(clientFd, "400 Bad Request",
                      "Parametres vehicule/moteur refuses par la verification.");
        return;
    }

    *rocket = candidate;
    *sim = InitSimulation(targetAltitude);
    *status = MISSION_RUNNING;

    printf("\nNouvelle simulation lancee : cible %.0f m, masse %.0f kg, poussee %.0f N\n",
           targetAltitude, rocket->initialMass, rocket->engine.nominalThrust);
    fflush(stdout);

    SendSimulationState(clientFd, rocket, sim, *status);
}

static void HandleResetRequest(int clientFd, Rocket *rocket,
                               SimulationState *sim, MissionStatus *status)
{
    *rocket = InitRocket(rocket->vehicle, rocket->engine);
    *sim = InitSimulation(sim->targetAltitude);
    *status = MISSION_IDLE;

    SendSimulationState(clientFd, rocket, sim, *status);
}

static void HandleClient(int clientFd, Rocket *rocket,
                         SimulationState *sim, MissionStatus *status)
{
    struct timeval timeout = {.tv_sec = 0, .tv_usec = 250000};
    setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(clientFd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    char request[REQUEST_SIZE];
    const char *body = NULL;
    bool tooLarge = false;
    if (!ReadHttpRequest(clientFd, request, sizeof(request), &body, &tooLarge))
    {
        if (tooLarge)
            SendJsonError(clientFd, "413 Payload Too Large", "Requete trop volumineuse.");
        else
            SendJsonError(clientFd, "400 Bad Request", "Requete HTTP invalide.");
        close(clientFd);
        return;
    }

    char method[8];
    char path[128];
    if (sscanf(request, "%7s %127s", method, path) != 2)
    {
        SendNotFound(clientFd);
    }
    else if (strcmp(method, "GET") == 0)
    {
        if (strcmp(path, "/api/state") == 0)
            SendSimulationState(clientFd, rocket, sim, *status);
        else if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)
            SendFile(clientFd, "web/index.html", "text/html; charset=utf-8");
        else if (strcmp(path, "/style.css") == 0)
            SendFile(clientFd, "web/style.css", "text/css; charset=utf-8");
        else if (strcmp(path, "/app.js") == 0)
            SendFile(clientFd, "web/app.js", "text/javascript; charset=utf-8");
        else
            SendNotFound(clientFd);
    }
    else if (strcmp(method, "POST") == 0)
    {
        if (strcmp(path, "/api/start") == 0)
            HandleStartRequest(clientFd, body, rocket, sim, status);
        else if (strcmp(path, "/api/reset") == 0)
            HandleResetRequest(clientFd, rocket, sim, status);
        else
            SendNotFound(clientFd);
    }
    else
    {
        static const char errBody[] = "Method not allowed\n";
        SendResponse(clientFd, "405 Method Not Allowed",
                     "text/plain; charset=utf-8", errBody, sizeof(errBody) - 1);
    }

    close(clientFd);
}

bool StartDisplay(DisplayServer *server)
{
    const char *assets[] = {
        "web/index.html",
        "web/style.css",
        "web/app.js",
    };
    for (size_t i = 0; i < sizeof(assets) / sizeof(assets[0]); ++i)
    {
        if (access(assets[i], R_OK) != 0)
        {
            perror(assets[i]);
            return false;
        }
    }

    server->socketFd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->socketFd < 0)
    {
        perror("Impossible de creer le serveur web");
        return false;
    }

    int reuseAddress = 1;
    setsockopt(server->socketFd, SOL_SOCKET, SO_REUSEADDR,
               &reuseAddress, sizeof(reuseAddress));

    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(DISPLAY_PORT);

    if (bind(server->socketFd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        perror("Impossible d'ouvrir http://127.0.0.1:8080");
        close(server->socketFd);
        server->socketFd = -1;
        return false;
    }

    if (listen(server->socketFd, 8) < 0)
    {
        perror("Impossible de demarrer le serveur web");
        close(server->socketFd);
        server->socketFd = -1;
        return false;
    }

    int flags = fcntl(server->socketFd, F_GETFL, 0);
    if (flags < 0 || fcntl(server->socketFd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        perror("Impossible de configurer le serveur web");
        close(server->socketFd);
        server->socketFd = -1;
        return false;
    }

    return true;
}

void HandleDisplayRequests(DisplayServer *server, Rocket *rocket,
                           SimulationState *sim, MissionStatus *status)
{
    for (;;)
    {
        int clientFd = accept(server->socketFd, NULL, NULL);
        if (clientFd < 0)
        {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                perror("Erreur lors de l'acceptation d'une requete web");
            return;
        }

        HandleClient(clientFd, rocket, sim, status);
    }
}

void StopDisplay(DisplayServer *server)
{
    if (server->socketFd >= 0)
    {
        close(server->socketFd);
        server->socketFd = -1;
    }
}

void DisplayMissionResult(bool success)
{
    printf("\nMission %s.\n", success ? "reussie" : "echouee");
    fflush(stdout);
}
