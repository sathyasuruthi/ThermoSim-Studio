const pageInformation = {
    dashboard: {
        title: "Dashboard",
        description: "Simulation overview and system monitoring."
    },
    geometry: {
        title: "Geometry Viewer",
        description: "Generate and visualize finned thermal geometry."
    },
    mesh: {
        title: "Mesh Viewer",
        description: "Inspect computational grids, nodes and elements."
    },
    fem: {
        title: "Finite Element Method",
        description: "Configure and execute FEM thermal simulations."
    },
    fdm: {
        title: "Finite Difference Method",
        description: "Configure and execute FDM thermal simulations."
    },
    fvm: {
        title: "Finite Volume Method",
        description: "Configure and execute FVM thermal simulations."
    },
    results: {
        title: "Results & Comparison",
        description: "Analyze solver performance and compare results."
    }
};

function navigateTo(page) {
    const info = pageInformation[page];

    if (!info) return;

    document.querySelectorAll(".nav-item").forEach(button => {
        button.classList.toggle("active", button.dataset.page === page);
    });

    const pages = {
        dashboard: document.getElementById("dashboard-page"),
        geometry: document.getElementById("geometry-page"),
        mesh: document.getElementById("mesh-page"),
        fem: document.getElementById("fem-page"),
        fdm: document.getElementById("fdm-page"),
        fvm: document.getElementById("fvm-page"),
        results: document.getElementById("results-page")
    };

    Object.entries(pages).forEach(([name, element]) => {
        if (element) {
            element.classList.toggle("hidden", name !== page);
        }
    });

    const placeholder = document.getElementById("placeholder-page");

    if (placeholder) {
        placeholder.classList.add("hidden");
    }

    const breadcrumb = document.getElementById("breadcrumb-title");

    if (breadcrumb) {
        breadcrumb.textContent = info.title;
    }

    if (page === "geometry" && window.initializeGeometryViewer) {
        window.initializeGeometryViewer();
    }

    if (page === "mesh" && window.initializeMeshViewer) {
        window.initializeMeshViewer();
    }

    if (["fem", "fdm", "fvm"].includes(page) &&
        window.initializeThermalSolverPage) {
        window.initializeThermalSolverPage(page);
    }

    if (page === "results" && window.initializeResultsPage) {
        window.initializeResultsPage();
    }

    window.scrollTo({ top: 0, behavior: "smooth" });
}

document.addEventListener("click", event => {
    const button = event.target.closest("[data-page]");

    if (button) {
        navigateTo(button.dataset.page);
    }
});
