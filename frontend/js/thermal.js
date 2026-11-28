const thermalResults = {
    fem: null,
    fdm: null,
    fvm: null
};

window.thermalInitializedPages = window.thermalInitializedPages || new Set();

function initializeThermalSolverPage(method) {

    if (!["fem", "fdm", "fvm"].includes(method)) return;

    if (window.thermalInitializedPages.has(method)) return;

    const runButton = document.getElementById(`${method}-run`);
    const resetButton = document.getElementById(`${method}-reset`);

    if (!runButton || !resetButton) {
        console.error(`${method.toUpperCase()} controls not found.`);
        return;
    }

    runButton.addEventListener("click", () => {
        runThermalSolver(method);
    });

    resetButton.addEventListener("click", () => {
        resetThermalParameters(method);
    });

    window.thermalInitializedPages.add(method);
}

function getThermalParameters(method) {

    return {
        conductivity: Number(document.getElementById(`${method}-thermal-conductivity`).value),
        hotTemperature: Number(document.getElementById(`${method}-thermal-hot`).value),
        coldTemperature: Number(document.getElementById(`${method}-thermal-cold`).value),
        heatGeneration: Number(document.getElementById(`${method}-thermal-generation`).value),
        cellSize: Number(document.getElementById(`${method}-thermal-cell-size`).value),
        tolerance: Number(document.getElementById(`${method}-thermal-tolerance`).value),
        maxIterations: Number(document.getElementById(`${method}-thermal-iterations`).value),
        relaxationFactor: Number(document.getElementById(`${method}-thermal-relaxation`).value)
    };
}

function validateThermalParameters(parameters) {

    const numericValues = Object.values(parameters);

    if (!numericValues.every(Number.isFinite)) {
        throw new Error("All simulation parameters must be valid numbers.");
    }

    if (parameters.conductivity <= 0) {
        throw new Error("Thermal conductivity must be positive.");
    }

    if (parameters.cellSize < 0.5 || parameters.cellSize > 50) {
        throw new Error("Mesh cell size must be between 0.5 and 50 mm.");
    }

    if (parameters.tolerance <= 0) {
        throw new Error("Tolerance must be positive.");
    }

    if (!Number.isInteger(parameters.maxIterations) ||
        parameters.maxIterations < 1) {
        throw new Error("Maximum iterations must be a positive integer.");
    }

    if (parameters.relaxationFactor <= 0 ||
        parameters.relaxationFactor >= 2) {
        throw new Error("Relaxation factor must be between 0 and 2.");
    }

    if (parameters.hotTemperature <= parameters.coldTemperature) {
        throw new Error("Hot temperature must be greater than cold temperature.");
    }

    return true;
}

function setThermalExecutionStatus(message, state = "ready", method) {

    const element = document.getElementById(`${method}-execution-status`);

    if (!element) {
        console.error(`${method} execution status element not found.`);
        return;
    }

    let dot = element.querySelector(".execution-dot");

    if (!dot) {
        element.innerHTML = '<span class="execution-dot"></span>';
        dot = element.querySelector(".execution-dot");
    }

    element.lastChild.textContent = " " + message;

    dot.style.background =
        state === "error" ? "#ff6c7b" :
        state === "success" ? "#4bd6a0" : "#e9ad5b";

    element.style.color =
        state === "error" ? "#ff8a96" :
        state === "success" ? "#4bd6a0" : "#8494ab";
}

function formatThermalNumber(value, digits = 6) {

    if (value === null || value === undefined ||
        !Number.isFinite(Number(value))) {
        return "N/A";
    }

    const number = Number(value);

    if (number !== 0 && Math.abs(number) < 0.0001) {
        return number.toExponential(4);
    }

    return number.toLocaleString("en-US", {
        maximumFractionDigits: digits
    });
}

function formatThermalScientific(value) {

    if (value === null || value === undefined ||
        !Number.isFinite(Number(value))) {
        return "N/A";
    }

    return Number(value).toExponential(4);
}

function renderThermalResult(method, result) {

    const prefix = method;

    const update = (id, value) => {
        const element = document.getElementById(`${prefix}-${id}`);

        if (element) {
            element.textContent = value;
        }
    };

    update("min", formatThermalNumber(result.minimumTemperature));
    update("max", formatThermalNumber(result.maximumTemperature));
    update("avg", formatThermalNumber(result.averageTemperature));

    update(
        "time",
        `${formatThermalNumber(result.executionTimeMs, 3)} ms`
    );

    update("iterations", formatThermalNumber(result.iterations, 0));

    const residual = result.relativeResidual ?? result.residual;

    update("residual", formatThermalScientific(residual));

    const status = document.getElementById(`${prefix}-status`);

    if (status) {

        status.textContent =
            `${result.converged ? "Converged" : "Not converged"} · ` +
            `${result.energyBalanced ? "Energy balanced" : "Energy imbalance detected"}`;

        status.className = "result-footer " +
            (result.converged && result.energyBalanced ? "success" : "failure");
    }

    update(
        "energy",
        formatThermalNumber(result.energyImbalance, 10) + " W"
    );

    update(
        "algebraic",
        formatThermalNumber(result.algebraicResidual, 10) + " W"
    );
}

function drawThermalChart() {

    const canvas = document.getElementById("thermal-chart");
    const empty = document.getElementById("thermal-chart-empty");

    if (!canvas || !empty) return;

    const width = canvas.clientWidth;

    if (width <= 0) return;

    const height = 280;
    const ctx = canvas.getContext("2d");

    const ratio = Math.min(window.devicePixelRatio || 1, 2);

    canvas.width = width * ratio;
    canvas.height = height * ratio;

    ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    ctx.clearRect(0, 0, width, height);

    const series = [
        { name: "FEM", data: thermalResults.fem?.temperatures, color: "#a18dff" },
        { name: "FDM", data: thermalResults.fdm?.temperatures, color: "#65a8ff" },
        { name: "FVM", data: thermalResults.fvm?.temperatures, color: "#4dd6d0" }
    ].filter(item =>
        Array.isArray(item.data) &&
        item.data.length > 0 &&
        item.data.every(Number.isFinite)
    );

    if (series.length === 0) {
        empty.style.display = "grid";
        return;
    }

    empty.style.display = "none";

    const allValues = series.flatMap(item => item.data);

    let min = Math.min(...allValues);
    let max = Math.max(...allValues);

    if (max - min < 0.001) {
        min -= 1;
        max += 1;
    }

    const left = 55;
    const right = width - 18;
    const top = 15;
    const bottom = height - 35;

    const chartWidth = right - left;
    const chartHeight = bottom - top;

    ctx.font = "10px Segoe UI";
    ctx.fillStyle = "#8494ab";
    ctx.strokeStyle = "#2a3b52";
    ctx.lineWidth = 1;

    for (let i = 0; i <= 5; i++) {

        const y = top + chartHeight * i / 5;
        const value = max - (max - min) * i / 5;

        ctx.beginPath();
        ctx.moveTo(left, y);
        ctx.lineTo(right, y);
        ctx.stroke();

        ctx.fillText(value.toFixed(2), 4, y + 4);
    }

    ctx.fillStyle = "#8494ab";

    ctx.fillText(
        "Normalized sample index →",
        left + chartWidth / 2 - 65,
        height - 5
    );

    series.forEach(item => {

        const values = item.data;

        ctx.beginPath();
        ctx.strokeStyle = item.color;
        ctx.lineWidth = 2;

        values.forEach((value, index) => {

            const x = left + chartWidth *
                (values.length === 1 ? 0 : index / (values.length - 1));

            const y = top + chartHeight *
                (max - value) / (max - min);

            if (index === 0) {
                ctx.moveTo(x, y);
            } else {
                ctx.lineTo(x, y);
            }
        });

        ctx.stroke();
    });
}

async function executeThermalSolver(method, parameters) {

    setThermalExecutionStatus(
        `Executing ${method.toUpperCase()} solver...`,
        "ready",
        method
    );

    const result = await runSolver(method, parameters);

    if (!Array.isArray(result.temperatures) ||
        result.temperatures.length === 0) {
        throw new Error(`${method.toUpperCase()} returned no temperature array.`);
    }

    thermalResults[method] = result;

    renderThermalResult(method, result);

    if (typeof renderThermal3D === "function") {
        renderThermal3D(method, result);
    }

    drawThermalChart();

    return result;
}

async function refreshThermalComparison() {

    const comparison = await getComparison();

    if (!Array.isArray(comparison.solvers)) {
        throw new Error("Invalid solver comparison response.");
    }

    const solverMap = {
        FEM: "fem",
        FDM: "fdm",
        FVM: "fvm"
    };

    comparison.solvers.forEach(solver => {

        const prefix = solverMap[solver.name];

        if (!prefix) return;

        const energyElement =
            document.getElementById(`${prefix}-energy`);

        const algebraicElement =
            document.getElementById(`${prefix}-algebraic`);

        if (energyElement) {
            energyElement.textContent =
                formatThermalScientific(solver.energyImbalance) + " W";
        }

        if (algebraicElement) {
            algebraicElement.textContent =
                formatThermalScientific(solver.algebraicResidual) + " W";
        }

        const residualElement =
            document.getElementById(`${prefix}-residual`);

        if (residualElement && prefix !== "fem") {
            residualElement.textContent =
                formatThermalScientific(solver.relativeResidual);
        }
    });

    return comparison;
}

async function runThermalSolver(method) {

    let parameters;

    const runButton = document.getElementById(`${method}-run`);
    const resetButton = document.getElementById(`${method}-reset`);

    const buttons = [runButton, resetButton].filter(Boolean);

    try {

        parameters = getThermalParameters(method);
        validateThermalParameters(parameters);

    } catch (error) {

        showToast(error.message);
        setThermalExecutionStatus(error.message, "error", method);

        return;
    }

    buttons.forEach(button => {
        button.disabled = true;
    });

    try {

        const result = await executeThermalSolver(method, parameters);

        setThermalExecutionStatus(
            `${method.toUpperCase()} completed · ${formatThermalNumber(result.executionTimeMs, 3)} ms`,
            "success",
            method
        );

        showToast(`${method.toUpperCase()} simulation completed.`);

    } catch (error) {

        console.error(`${method} solver error:`, error);

        setThermalExecutionStatus(error.message, "error", method);

        showToast(`${method.toUpperCase()} failed: ${error.message}`);

    } finally {

        buttons.forEach(button => {
            button.disabled = false;
        });
    }
}

function resetThermalParameters(method) {

    const defaults = {
        conductivity: 205,
        hot: 80,
        cold: 25,
        generation: 0,
        "cell-size": 5,
        tolerance: 0.000000001,
        iterations: 5000,
        relaxation: 1
    };

    Object.entries(defaults).forEach(([key, value]) => {

        const element = document.getElementById(
            `${method}-thermal-${key}`
        );

        if (element) {
            element.value = value;
        }
    });

    showToast(`${method.toUpperCase()} parameters reset.`);
}

window.initializeThermalSolverPage = initializeThermalSolverPage;
window.thermalResults = thermalResults;
window.drawThermalChart = drawThermalChart;
