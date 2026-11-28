
function setComparisonSectionVisibility(show) {
    const executionChart = document.getElementById("execution-chart");
    const temperatureTable = document.getElementById("temperature-differences");

    const executionSection =
        executionChart?.closest(".results-section");

    const temperatureSection =
        temperatureTable?.closest(".results-section");

    if (executionSection) {
        executionSection.hidden = !show;
    }

    if (temperatureSection) {
        temperatureSection.hidden = !show;
    }
}

function getExecutedSolverResults() {
    const names = {
        fem: "FEM",
        fdm: "FDM",
        fvm: "FVM"
    };

    return Object.entries(names)
        .filter(([key]) =>
            thermalResults[key] &&
            Array.isArray(thermalResults[key].temperatures) &&
            thermalResults[key].temperatures.length > 0
        )
        .map(([key, name]) => ({
            ...thermalResults[key],
            name
        }));
}

function buildSessionComparison(solvers) {
    const fastest = [...solvers]
        .sort((a, b) => Number(a.executionTimeMs) - Number(b.executionTimeMs))[0];

    const energyCandidates = solvers.filter(
        solver => Number.isFinite(Number(solver.energyImbalance))
    );

    const energyWinner = [...energyCandidates]
        .sort((a, b) =>
            Math.abs(Number(a.energyImbalance)) -
            Math.abs(Number(b.energyImbalance))
        )[0];

    const residualCandidates = solvers.filter(
        solver => solver.name !== "FEM" &&
            Number.isFinite(Number(solver.relativeResidual))
    );

    const residualWinner = [...residualCandidates]
        .sort((a, b) =>
            Number(a.relativeResidual) - Number(b.relativeResidual)
        )[0];

    const differences = [];

    for (let i = 0; i < solvers.length; i++) {
        for (let j = i + 1; j < solvers.length; j++) {
            const a = solvers[i];
            const b = solvers[j];

            const difference = Math.abs(
                Number(a.averageTemperature) -
                Number(b.averageTemperature)
            );

            const average = (
                Math.abs(Number(a.averageTemperature)) +
                Math.abs(Number(b.averageTemperature))
            ) / 2;

            differences.push({
                solverA: a.name,
                solverB: b.name,
                averageTemperatureDifference: difference,
                differencePercent: average > 0
                    ? difference / average * 100
                    : 0
            });
        }
    }

    return {
        solvers,
        fastestSolver: fastest?.name || null,
        lowestResidualSolver: residualWinner?.name || null,
        lowestEnergyImbalanceSolver: energyWinner?.name || null,
        differences
    };
}

function clearResultsDisplay() {
    renderWinners({});
    renderSolverCards([]);
    renderExecutionChart([]);
    renderTemperatureDifferences([]);
    renderDiagnostics([]);
}
let resultsInitialized = false;
let resultsLoading = false;

function resultNumber(value, digits = 6) {
    if (value === null || value === undefined || !Number.isFinite(Number(value))) {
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

function resultStatus(message, type = "") {
    const element = document.getElementById("results-status");

    if (!element) return;

    element.textContent = message;
    element.className = "results-status " + type;
}

function resultValue(value, suffix = "") {
    return value === null || value === undefined
        ? "N/A"
        : `${resultNumber(value)}${suffix}`;
}

function renderWinners(data) {
    document.getElementById("winner-fastest").textContent =
        data.fastestSolver || "N/A";

    document.getElementById("winner-residual").textContent =
        data.lowestResidualSolver || "N/A";

    document.getElementById("winner-energy").textContent =
        data.lowestEnergyImbalanceSolver || "N/A";
}

function renderSolverCards(solvers) {
    const container = document.getElementById("solver-comparison-cards");
    if (!container) return;

    const colors = {
        FEM: "fem",
        FDM: "fdm",
        FVM: "fvm"
    };

    const names = ["FEM", "FDM", "FVM"];

    container.innerHTML = names.map(name => {
        const solver = solvers.find(item => item.name === name);
        const hasRun = solver && solver.hasRun !== false;

        const value = (field, suffix = "") =>
            hasRun ? resultValue(solver[field], suffix) : "--";

        const residual = !hasRun
            ? "--"
            : name === "FEM"
                ? resultValue(solver.residual)
                : resultValue(solver.relativeResidual);

        const status = !hasRun
            ? "Not Run"
            : solver.converged && solver.energyBalanced
                ? "Converged Â· Energy balanced"
                : "Validation requires attention";

        return `
            <div class="results-card">
                <div class="solver-card-title">
                    <div class="solver-badge ${colors[name]}">
                        ${{ FEM: "F", FDM: "D", FVM: "V" }[name]}
                    </div>
                    <h3>${name} Results</h3>
                </div>

                <div class="solver-metric-grid">
                    <div class="solver-metric">
                        <span>MINIMUM</span>
                        <strong>${value("minimumTemperature")}</strong>
                    </div>

                    <div class="solver-metric">
                        <span>MAXIMUM</span>
                        <strong>${value("maximumTemperature")}</strong>
                    </div>

                    <div class="solver-metric">
                        <span>AVERAGE</span>
                        <strong>${value("averageTemperature")}</strong>
                    </div>

                    <div class="solver-metric">
                        <span>EXECUTION</span>
                        <strong>${value("executionTimeMs", " ms")}</strong>
                    </div>

                    <div class="solver-metric">
                        <span>ITERATIONS</span>
                        <strong>${value("iterations", "")}</strong>
                    </div>

                    <div class="solver-metric">
                        <span>${name === "FEM" ? "RESIDUAL" : "RELATIVE RESIDUAL"}</span>
                        <strong>${residual}</strong>
                    </div>
                </div>

                <div class="solver-card-footer ${
                    !hasRun ? "" :
                    solver.converged && solver.energyBalanced
                        ? "validation-good"
                        : "validation-bad"
                }">
                    ${status}
                </div>
            </div>
        `;
    }).join("");
}

function renderExecutionChart(solvers) {
    const container = document.getElementById("execution-chart");

    if (!container) return;

    const maximum = Math.max(
        ...solvers.map(s => Number(s.executionTimeMs) || 0),
        1
    );

    const colors = {
        FEM: "#a995ff",
        FDM: "#5795f1",
        FVM: "#42d6cc"
    };

    container.innerHTML = solvers.map(solver => {
        const time = Number(solver.executionTimeMs) || 0;
        const width = Math.max((time / maximum) * 100, 1);

        return `
            <div class="chart-row">
                <span class="chart-label">${solver.name}</span>
                <div class="chart-track">
                    <div class="chart-bar"
                         style="width:${width}%;background:${colors[solver.name] || "#8270ec"}">
                    </div>
                </div>
                <span class="chart-value">${resultNumber(time, 3)} ms</span>
            </div>
        `;
    }).join("");
}

function renderTemperatureDifferences(differences) {
    const tbody = document.getElementById("temperature-differences");

    if (!tbody) return;

    if (!differences || differences.length === 0) {
        tbody.innerHTML = `
            <tr><td colspan="4">No comparison data available.</td></tr>
        `;
        return;
    }

    tbody.innerHTML = differences.map(item => `
        <tr>
            <td>${item.solverA}</td>
            <td>${item.solverB}</td>
            <td>${resultValue(item.averageTemperatureDifference)} Â°C</td>
            <td>${resultValue(item.differencePercent)}%</td>
        </tr>
    `).join("");
}

function renderDiagnostics(solvers) {
    const tbody = document.getElementById("diagnostics-table");

    if (!tbody) return;

    tbody.innerHTML = solvers.map(solver => {
        const relativeResidual = solver.relativeResidual;

        return `
            <tr>
                <td>${solver.name}</td>
                <td>${resultValue(solver.iterations, "")}</td>
                <td>${resultValue(relativeResidual)}</td>
                <td>${resultValue(solver.energyImbalance)}</td>
                <td class="${solver.converged ? "validation-good" : "validation-bad"}">
                    ${solver.converged ? "YES" : "NO"}
                </td>
                <td class="${solver.energyBalanced ? "validation-good" : "validation-bad"}">
                    ${solver.energyBalanced ? "YES" : "NO"}
                </td>
            </tr>
        `;
    }).join("");
}

async function refreshResults() {
    if (resultsLoading) return;

    resultsLoading = true;

    try {
        const executed = getExecutedSolverResults();

        if (typeof renderThermalComparison3D === "function") {
            renderThermalComparison3D(executed);
        }

        if (typeof drawThermalChart === "function") drawThermalChart();
        const names = ["FEM", "FDM", "FVM"];

        const allCards = names.map(name => {
            const result = executed.find(item => item.name === name);

            return result
                ? { ...result, hasRun: true }
                : { name, hasRun: false };
        });

        // Always display all three solver cards.
        renderSolverCards(allCards);

        // Comparison sections require at least two executed solvers.
        const canCompare = executed.length >= 2;

        setComparisonSectionVisibility(canCompare);

        if (executed.length === 0) {
            renderWinners({});
            renderExecutionChart([]);
            renderTemperatureDifferences([]);
            renderDiagnostics([]);

            resultStatus(
                "No solver results in this simulation session. Run FEM, FDM or FVM from their independent solver pages first.",
                "error"
            );

            return;
        }

        const data = buildSessionComparison(executed);

        renderWinners(data);

        if (canCompare) {
            renderExecutionChart(executed);
            renderTemperatureDifferences(data.differences);
        } else {
            renderExecutionChart([]);
            renderTemperatureDifferences([]);
        }

        renderDiagnostics(executed);

        resultStatus(
            `${executed.length} of 3 solver results loaded from the current simulation session.`,
            "success"
        );

    } catch (error) {
        console.error("Results display error:", error);

        clearResultsDisplay();
        setComparisonSectionVisibility(false);

        resultStatus(
            "Unable to display results: " + error.message,
            "error"
        );

    } finally {
        resultsLoading = false;
    }
}

function downloadComparisonCSV(data) {
    const columns = [
        ["Solver", "name"],
        ["Minimum_Temperature_C", "minimumTemperature"],
        ["Maximum_Temperature_C", "maximumTemperature"],
        ["Average_Temperature_C", "averageTemperature"],
        ["Execution_Time_ms", "executionTimeMs"],
        ["Iterations", "iterations"],
        ["Residual", "residual"],
        ["Temperature_Change_Residual", "temperatureChangeResidual"],
        ["Algebraic_Residual_Max_W", "algebraicResidual"],
        ["Algebraic_Residual_L2_W", "algebraicResidualL2"],
        ["Relative_Residual", "relativeResidual"],
        ["Energy_Imbalance", "energyImbalance"],
        ["Converged", "converged"],
        ["Energy_Balanced", "energyBalanced"]
    ];

    const escapeCSV = value => {
        if (value === null || value === undefined) return "";
        const text = String(value);
        return `"${text.replace(/"/g, '""')}"`;
    };

    const rows = [
        columns.map(column => escapeCSV(column[0])).join(",")
    ];

    data.solvers.forEach(solver => {
        rows.push(
            columns.map(column =>
                escapeCSV(solver[column[1]])
            ).join(",")
        );
    });

    const csvContent = "\uFEFF" + rows.join("\r\n");

    const blob = new Blob([csvContent], {
        type: "text/csv;charset=utf-8;"
    });

    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");

    link.href = url;
    link.download = "ThermoSim_Solver_Comparison.csv";

    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);

    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

async function handleResultsExport() {
    const button = document.getElementById("export-results");

    if (button) {
        button.disabled = true;
        button.textContent = "Preparing CSV...";
    }

    try {
        const solvers = getExecutedSolverResults();

        if (solvers.length === 0) {
            throw new Error("Run at least one solver before exporting.");
        }

        const data = buildSessionComparison(solvers);

        downloadComparisonCSV(data);

        resultStatus(
            `CSV downloaded with ${solvers.length} executed solver(s).`,
            "success"
        );

        showToast("Current-session solver results exported!");

    } catch (error) {
        console.error("CSV download error:", error);
        resultStatus("CSV download failed: " + error.message, "error");
        showToast(error.message);

    } finally {
        if (button) {
            button.disabled = false;
            button.textContent = "â†“ Export CSV";
        }
    }
}

function initializeResultsPage() {
    if (!resultsInitialized) {
        const refreshButton = document.getElementById("refresh-results");
        const exportButton = document.getElementById("export-results");

        if (refreshButton) {
            refreshButton.addEventListener("click", refreshResults);
        }

        if (exportButton) {
            exportButton.addEventListener("click", handleResultsExport);
        }

        resultsInitialized = true;
    }

    refreshResults();
}

window.initializeResultsPage = initializeResultsPage;
window.refreshResults = refreshResults;









