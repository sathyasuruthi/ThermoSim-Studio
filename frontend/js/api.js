const API_BASE = "https://thermosim-studio-1.onrender.com";

async function apiRequest(endpoint, options = {}) {
    const response = await fetch(`${API_BASE}${endpoint}`, {
        ...options,
        headers: {
            "Content-Type": "application/json",
            ...(options.headers || {})
        }
    });

    const data = await response.json();

    if (!response.ok || data.success === false) {
        throw new Error(data.message || `HTTP ${response.status}`);
    }

    return data.data ?? data;
}

async function checkBackend() {
    return await apiRequest("/api/health");
}

async function generateGeometry(parameters = {}) {
    return await apiRequest("/api/geometry/generate", {
        method: "POST",
        body: JSON.stringify(parameters)
    });
}

async function generateMesh(parameters = {}) {
    return await apiRequest("/api/mesh/generate", {
        method: "POST",
        body: JSON.stringify(parameters)
    });
}

async function runSolver(method, parameters = {}) {
    const allowed = ["fem", "fdm", "fvm"];

    if (!allowed.includes(method)) {
        throw new Error("Invalid solver method.");
    }

    return await apiRequest(`/api/thermal/${method}`, {
        method: "POST",
        body: JSON.stringify(parameters)
    });
}

async function getComparison() {
    return await apiRequest("/api/results/comparison");
}

async function exportComparison() {
    return await apiRequest("/api/results/export");
}
