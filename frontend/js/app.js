function setConnectionStatus(online, message = "") {
    const dot = document.getElementById("status-dot");
    const pulse = document.getElementById("backend-pulse");
    const label = document.getElementById("connection-label");
    const title = document.getElementById("backend-title");
    const description = document.getElementById("backend-description");
    const sidebarStatus = document.getElementById("sidebar-status");
    const sidebarIndicator = document.querySelector(".system-indicator");

    dot.className = "status-dot " + (online ? "online" : "offline");
    pulse.className = "backend-pulse " + (online ? "online" : "offline");

    label.textContent = online ? "Backend Online" : "Backend Offline";
    title.textContent = online ? "Connection Established" : "Server Unavailable";

    description.textContent = online
        ? "C++ simulation engine is responding"
        : message || "Start the ThermoSim Studio server";

    sidebarStatus.textContent = online ? "Connected" : "Disconnected";
    sidebarIndicator.style.background = online ? "#4bd6a0" : "#ff6c7b";
}

function formatNumber(value) {
    return Number(value).toLocaleString("en-US");
}

async function refreshDashboard() {
    try {
        const health = await checkBackend();

        setConnectionStatus(true);

        const geometry = await generateGeometry({});
        const mesh = await generateMesh({});

        document.getElementById("geometry-volume").textContent =
            formatNumber(geometry.volume);

        document.getElementById("mesh-nodes").textContent =
            formatNumber(mesh.nodeCount);

        document.getElementById("mesh-elements").textContent =
            formatNumber(mesh.elementCount);

        document.getElementById("control-volumes").textContent =
            formatNumber(mesh.controlVolumeCount);

        showToast("Dashboard data refreshed successfully.");

    } catch (error) {
        setConnectionStatus(false, error.message);

        console.error("Dashboard API error:", error);

        showToast("Backend unavailable. Start the C++ server.");
    }
}

function showToast(message) {
    const toast = document.getElementById("toast");

    toast.textContent = message;
    toast.classList.add("show");

    clearTimeout(window.toastTimer);

    window.toastTimer = setTimeout(() => {
        toast.classList.remove("show");
    }, 3000);
}

document.addEventListener("DOMContentLoaded", () => {
    document.getElementById("refresh-connection")
        .addEventListener("click", refreshDashboard);

    refreshDashboard();
});
