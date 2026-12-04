const STANDARD_GRAVITY = 9.80665;

const DEFAULT_CONFIG = {
    emptyMass: 50000,
    propellantMass: 15000,
    referenceArea: 5,
    dragCoefficient: 0.5,
    specificImpulse: 408,
    massFlowRate: 200,
    burnDuration: 75,
    targetAltitude: 384467000,
};

const fields = {
    altitude: document.querySelector("#altitude"),
    targetAltitude: document.querySelector("#target-altitude"),
    velocity: document.querySelector("#velocity"),
    acceleration: document.querySelector("#acceleration"),
    maxVelocity: document.querySelector("#max-velocity"),
    airDensity: document.querySelector("#air-density"),
    drag: document.querySelector("#drag"),
    fuel: document.querySelector("#fuel"),
    fuelCapacity: document.querySelector("#fuel-capacity"),
    fuelUsed: document.querySelector("#fuel-used"),
    thrust: document.querySelector("#thrust"),
    mass: document.querySelector("#mass"),
    missionTime: document.querySelector("#mission-time"),
    flightStatus: document.querySelector("#flight-status"),
    altitudeProgress: document.querySelector("#altitude-progress"),
    altitudeProgressLabel: document.querySelector("#altitude-progress-label"),
    fuelProgress: document.querySelector("#fuel-progress"),
    fuelPercent: document.querySelector("#fuel-percent"),
    fuelGauge: document.querySelector(".fuel-gauge"),
    flightProgress: document.querySelector("#flight-progress"),
    rocketMarker: document.querySelector("#rocket-marker"),
    connection: document.querySelector("#connection"),
    missionResult: document.querySelector("#mission-result"),
    chartElapsed: document.querySelector("#chart-elapsed"),
    configForm: document.querySelector("#config-form"),
    configError: document.querySelector("#config-error"),
    launchButton: document.querySelector("#launch-button"),
    resetButton: document.querySelector("#reset-button"),
    defaultsButton: document.querySelector("#defaults-button"),
    previewTotalMass: document.querySelector("#preview-total-mass"),
    previewPropellantUse: document.querySelector("#preview-propellant-use"),
    previewNominalThrust: document.querySelector("#preview-nominal-thrust"),
    previewTwr: document.querySelector("#preview-twr"),
};

const configInputs = {
    emptyMass: document.querySelector("#input-empty-mass"),
    propellantMass: document.querySelector("#input-propellant-mass"),
    referenceArea: document.querySelector("#input-reference-area"),
    dragCoefficient: document.querySelector("#input-drag-coefficient"),
    specificImpulse: document.querySelector("#input-specific-impulse"),
    massFlowRate: document.querySelector("#input-mass-flow-rate"),
    burnDuration: document.querySelector("#input-burn-duration"),
    targetAltitude: document.querySelector("#input-target-altitude"),
};

const chart = document.querySelector("#trajectory-chart");
const chartContext = chart.getContext("2d");
const themeToggle = document.querySelector("#theme-toggle");
const altitudeHistory = [];
const numberFormat = new Intl.NumberFormat("fr-FR", { maximumFractionDigits: 1 });
let lastChartDraw = 0;
let lastRenderedTime = -1;
let lastMissionStatus = null;
let hasSyncedConfig = false;
let isSubmitting = false;

function applyTheme(theme) {
    const isDark = theme === "dark";
    document.documentElement.dataset.theme = isDark ? "dark" : "light";
    themeToggle.setAttribute("aria-pressed", String(isDark));
    themeToggle.setAttribute("aria-label", isDark ? "Activer le mode clair" : "Activer le mode sombre");
    themeToggle.textContent = isDark ? "MODE CLAIR" : "MODE SOMBRE";
    document.querySelector('meta[name="theme-color"]').content = isDark ? "#191915" : "#e8dfca";
    drawChart();
}

function initializeTheme() {
    let theme = "light";
    try {
        theme = localStorage.getItem("rocketsim-theme") === "dark" ? "dark" : "light";
    } catch (error) {
        console.warn("Impossible de lire le theme enregistre :", error);
    }
    applyTheme(theme);
}

function setNumber(element, value, digits = 1) {
    element.textContent = new Intl.NumberFormat("fr-FR", {
        minimumFractionDigits: digits,
        maximumFractionDigits: digits,
    }).format(value);
}

function setStatus(status) {
    const labels = {
        BOOST: "PROPULSION",
        COAST: "PHASE BALISTIQUE",
        DESCENT: "DESCENTE",
        "ON GROUND": "AU SOL",
    };
    fields.flightStatus.textContent = labels[status] ?? status;
    fields.flightStatus.className = "status-pill";
    if (status === "COAST") fields.flightStatus.classList.add("coast");
    if (status === "DESCENT" || status === "ON GROUND") fields.flightStatus.classList.add("descent");
}

function drawChart() {
    const bounds = chart.getBoundingClientRect();
    if (!bounds.width || !bounds.height) return;

    const pixelRatio = window.devicePixelRatio || 1;
    chart.width = Math.round(bounds.width * pixelRatio);
    chart.height = Math.round(bounds.height * pixelRatio);
    chartContext.setTransform(pixelRatio, 0, 0, pixelRatio, 0, 0);

    const width = bounds.width;
    const height = bounds.height;
    chartContext.clearRect(0, 0, width, height);
    const themeStyles = getComputedStyle(document.documentElement);
    chartContext.strokeStyle = themeStyles.getPropertyValue("--chart-grid").trim();
    chartContext.lineWidth = 1;

    for (let row = 0; row <= 3; row += 1) {
        const y = Math.round((height * row) / 3) + 0.5;
        chartContext.beginPath();
        chartContext.moveTo(0, y);
        chartContext.lineTo(width, y);
        chartContext.stroke();
    }

    if (altitudeHistory.length < 2) return;

    const maxAltitude = Math.max(...altitudeHistory.map((point) => point.altitude), 1);
    const points = altitudeHistory.map((point, index) => ({
        x: (index / (altitudeHistory.length - 1)) * width,
        y: height - (point.altitude / maxAltitude) * (height - 8) - 4,
    }));

    const fill = chartContext.createLinearGradient(0, 0, 0, height);
    fill.addColorStop(0, themeStyles.getPropertyValue("--chart-fill").trim());
    fill.addColorStop(1, themeStyles.getPropertyValue("--chart-fill-clear").trim());
    chartContext.beginPath();
    chartContext.moveTo(points[0].x, height);
    points.forEach((point) => chartContext.lineTo(point.x, point.y));
    chartContext.lineTo(points[points.length - 1].x, height);
    chartContext.closePath();
    chartContext.fillStyle = fill;
    chartContext.fill();

    chartContext.beginPath();
    points.forEach((point, index) => {
        if (index === 0) chartContext.moveTo(point.x, point.y);
        else chartContext.lineTo(point.x, point.y);
    });
    chartContext.strokeStyle = themeStyles.getPropertyValue("--chart-line").trim();
    chartContext.lineWidth = 2;
    chartContext.stroke();
}

function showConfigError(message) {
    fields.configError.textContent = message;
    fields.configError.hidden = false;
}

function clearConfigError() {
    fields.configError.textContent = "";
    fields.configError.hidden = true;
}

function readConfigFromForm() {
    return {
        emptyMass: Number(configInputs.emptyMass.value),
        propellantMass: Number(configInputs.propellantMass.value),
        referenceArea: Number(configInputs.referenceArea.value),
        dragCoefficient: Number(configInputs.dragCoefficient.value),
        specificImpulse: Number(configInputs.specificImpulse.value),
        massFlowRate: Number(configInputs.massFlowRate.value),
        burnDuration: Number(configInputs.burnDuration.value),
        targetAltitude: Number(configInputs.targetAltitude.value),
    };
}

function applyConfigToForm(config) {
    Object.keys(configInputs).forEach((key) => {
        if (Number.isFinite(config[key])) {
            configInputs[key].value = String(config[key]);
        }
    });
    updatePreflightSummary();
}

function updatePreflightSummary() {
    const cfg = readConfigFromForm();
    const validMasses = Number.isFinite(cfg.emptyMass) && Number.isFinite(cfg.propellantMass);
    const totalMass = validMasses ? cfg.emptyMass + cfg.propellantMass : 0;
    const plannedPropellant = Number.isFinite(cfg.massFlowRate) && Number.isFinite(cfg.burnDuration)
        ? cfg.massFlowRate * cfg.burnDuration
        : 0;
    const nominalThrust = Number.isFinite(cfg.massFlowRate) && Number.isFinite(cfg.specificImpulse)
        ? Math.max(cfg.massFlowRate, 0) * Math.max(cfg.specificImpulse, 0) * STANDARD_GRAVITY
        : 0;
    const weight = totalMass * 9.81;
    const twr = weight > 0 ? nominalThrust / weight : 0;

    fields.previewTotalMass.textContent = `${numberFormat.format(totalMass)} kg`;
    fields.previewPropellantUse.textContent =
        `${numberFormat.format(plannedPropellant)} / ${numberFormat.format(cfg.propellantMass || 0)} kg`;
    fields.previewPropellantUse.classList.toggle(
        "warn",
        plannedPropellant > (cfg.propellantMass || 0) + 0.01
    );
    fields.previewNominalThrust.textContent = `${new Intl.NumberFormat("fr-FR", {
        maximumFractionDigits: 0,
    }).format(nominalThrust)} N`;
    fields.previewTwr.textContent = new Intl.NumberFormat("fr-FR", {
        minimumFractionDigits: 2,
        maximumFractionDigits: 2,
    }).format(twr);
    fields.previewTwr.classList.toggle("warn", nominalThrust > 0 && twr <= 1);
}

function validateConfig(cfg) {
    for (const value of Object.values(cfg)) {
        if (!Number.isFinite(value)) {
            return "Tous les champs doivent contenir des nombres valides.";
        }
    }
    if (cfg.emptyMass <= 0) return "La masse a vide doit etre > 0 kg.";
    if (cfg.propellantMass < 0) return "La masse de propergol doit etre >= 0 kg.";
    if (cfg.referenceArea <= 0) return "L'aire de reference doit etre > 0 m².";
    if (cfg.dragCoefficient < 0) return "Le coefficient de trainee doit etre >= 0.";
    if (cfg.specificImpulse < 0) return "L'impulsion specifique doit etre >= 0 s.";
    if (cfg.massFlowRate < 0) return "Le debit massique doit etre >= 0 kg/s.";
    if (cfg.burnDuration < 0) return "La duree de combustion doit etre >= 0 s.";
    if (cfg.massFlowRate > 0 && (cfg.specificImpulse <= 0 || cfg.burnDuration <= 0)) {
        return "Un moteur avec debit > 0 exige une Isp > 0 et une duree > 0.";
    }
    if (cfg.massFlowRate * cfg.burnDuration > cfg.propellantMass + 0.01) {
        return "La combustion prevue (debit x duree) depasse le propergol embarque.";
    }
    if (cfg.targetAltitude <= 0) return "L'altitude cible doit etre > 0 m.";
    return null;
}

function resetChart() {
    altitudeHistory.length = 0;
    lastRenderedTime = -1;
    lastChartDraw = 0;
    drawChart();
}

function render(state) {
    if (!hasSyncedConfig && Number.isFinite(state.emptyMass)) {
        applyConfigToForm(state);
        hasSyncedConfig = true;
    }

    const altitudeKm = Math.max(state.altitude, 0) / 1000;
    const targetKm = state.targetAltitude / 1000;
    const altitudeRatio = state.targetAltitude > 0
        ? Math.min(Math.max(state.altitude / state.targetAltitude, 0), 1)
        : 0;
    const fuelRatio = state.propellantMass > 0
        ? Math.min(Math.max(state.remainingPropellant / state.propellantMass, 0), 1)
        : 0;
    const minutes = Math.floor(state.time / 60);
    const seconds = state.time % 60;

    setNumber(fields.altitude, altitudeKm, 2);
    fields.targetAltitude.textContent = `${numberFormat.format(targetKm)} km`;
    setNumber(fields.velocity, state.velocity, 2);
    setNumber(fields.acceleration, state.acceleration, 2);
    setNumber(fields.maxVelocity, state.maxVelocity, 1);
    setNumber(fields.airDensity, state.airDensity, 3);
    setNumber(fields.drag, state.airResistance, 0);
    setNumber(fields.fuel, state.remainingPropellant, 0);
    setNumber(fields.fuelCapacity, state.propellantMass, 0);
    setNumber(fields.fuelUsed, state.propellantMass - state.remainingPropellant, 0);
    setNumber(fields.thrust, state.currentThrust, 0);
    setNumber(fields.mass, state.currentMass, 0);
    fields.missionTime.textContent = `T+ ${String(minutes).padStart(2, "0")}:${seconds.toFixed(1).padStart(4, "0")}`;
    fields.chartElapsed.textContent = `${numberFormat.format(state.time)} s`;

    const altitudePercent = altitudeRatio * 100;
    const fuelPercent = fuelRatio * 100;
    fields.altitudeProgress.style.width = `${altitudePercent}%`;
    fields.altitudeProgressLabel.textContent = `${numberFormat.format(altitudePercent)}%`;
    fields.flightProgress.style.height = `${altitudePercent}%`;
    fields.rocketMarker.style.bottom = `${altitudePercent}%`;
    fields.fuelProgress.style.width = `${fuelPercent}%`;
    fields.fuelPercent.textContent = `${Math.round(fuelPercent)}%`;
    fields.fuelGauge.style.background = `conic-gradient(var(--orange) ${fuelPercent}%, #283449 0)`;

    if (state.missionStatus === "IDLE") {
        fields.missionResult.hidden = true;
        fields.flightStatus.textContent = "PRET";
        fields.flightStatus.className = "status-pill idle";
        fields.launchButton.textContent = "Lancer la simulation";
        fields.resetButton.disabled = true;
        if (lastMissionStatus !== "IDLE") {
            resetChart();
        }
    } else if (state.missionStatus === "RUNNING") {
        fields.missionResult.hidden = true;
        setStatus(state.flightStatus);
        fields.launchButton.textContent = "Relancer avec ces valeurs";
        fields.resetButton.disabled = false;
        if (state.time < lastRenderedTime) {
            resetChart();
        }
    } else {
        fields.missionResult.hidden = false;
        const succeeded = state.missionStatus === "SUCCESS";
        fields.missionResult.textContent = succeeded
            ? "OBJECTIF ATTEINT — MISSION REUSSIE"
            : "VOL TERMINE — OBJECTIF NON ATTEINT";
        fields.missionResult.classList.toggle("failure", !succeeded);
        fields.flightStatus.textContent = succeeded ? "MISSION REUSSIE" : "VOL TERMINE";
        fields.flightStatus.className = `status-pill ${succeeded ? "success" : "failure"}`;
        fields.launchButton.textContent = "Lancer la simulation";
        fields.resetButton.disabled = false;
    }

    if (state.missionStatus !== "IDLE" && state.time !== lastRenderedTime) {
        altitudeHistory.push({ altitude: altitudeKm, time: state.time });
        if (altitudeHistory.length > 120) altitudeHistory.shift();
        lastRenderedTime = state.time;

        const now = performance.now();
        if (now - lastChartDraw > 450 || state.missionStatus !== "RUNNING") {
            drawChart();
            lastChartDraw = now;
        }
    }

    lastMissionStatus = state.missionStatus;
}

async function handleLaunch(event) {
    event.preventDefault();
    if (isSubmitting) return;

    const cfg = readConfigFromForm();
    const validationError = validateConfig(cfg);
    if (validationError) {
        showConfigError(validationError);
        return;
    }

    clearConfigError();
    isSubmitting = true;
    fields.launchButton.disabled = true;

    try {
        const response = await fetch("/api/start", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify(cfg),
        });
        const payload = await response.json();
        if (!response.ok) {
            showConfigError(payload.error || `Erreur serveur (HTTP ${response.status}).`);
            return;
        }
        resetChart();
        render(payload);
    } catch (error) {
        showConfigError("Impossible de contacter le serveur RocketSim.");
        console.error("Erreur lors du lancement :", error);
    } finally {
        isSubmitting = false;
        fields.launchButton.disabled = false;
    }
}

async function handleReset() {
    if (isSubmitting) return;
    clearConfigError();
    isSubmitting = true;
    fields.resetButton.disabled = true;

    try {
        const response = await fetch("/api/reset", { method: "POST" });
        const payload = await response.json();
        if (!response.ok) {
            showConfigError(payload.error || `Erreur serveur (HTTP ${response.status}).`);
            return;
        }
        resetChart();
        render(payload);
    } catch (error) {
        showConfigError("Impossible de reinitialiser la simulation.");
        console.error("Erreur lors de la reinitialisation :", error);
    } finally {
        isSubmitting = false;
    }
}

function handleDefaults() {
    clearConfigError();
    applyConfigToForm(DEFAULT_CONFIG);
}

async function updateTelemetry() {
    try {
        const response = await fetch("/api/state", { cache: "no-store" });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const state = await response.json();
        fields.connection.classList.remove("offline");
        fields.connection.innerHTML = "<i></i> TELEMETRIE ACTIVE";
        render(state);
    } catch (error) {
        fields.connection.classList.add("offline");
        fields.connection.innerHTML = "<i></i> SERVEUR INDISPONIBLE";
        console.error("Impossible de recuperer la telemetrie RocketSim :", error);
    }
}

Object.values(configInputs).forEach((input) => {
    input.addEventListener("input", () => {
        clearConfigError();
        updatePreflightSummary();
    });
});
fields.configForm.addEventListener("submit", handleLaunch);
fields.resetButton.addEventListener("click", handleReset);
fields.defaultsButton.addEventListener("click", handleDefaults);
themeToggle.addEventListener("click", () => {
    const theme = document.documentElement.dataset.theme === "dark" ? "light" : "dark";
    applyTheme(theme);
    try {
        localStorage.setItem("rocketsim-theme", theme);
    } catch (error) {
        console.warn("Impossible d'enregistrer le theme :", error);
    }
});
window.addEventListener("resize", drawChart);

initializeTheme();
updatePreflightSummary();
updateTelemetry();
window.setInterval(updateTelemetry, 250);
