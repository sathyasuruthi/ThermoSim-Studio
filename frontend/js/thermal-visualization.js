const thermal3DViewers = {};

const thermal3DMethods = ["fem", "fdm", "fvm"];

function thermal3DColor(value, minimum, maximum) {
    const stops = [
        { p: 0.00, c: [0.08, 0.25, 1.00] },
        { p: 0.25, c: [0.05, 0.85, 0.55] },
        { p: 0.50, c: [1.00, 0.95, 0.05] },
        { p: 0.75, c: [1.00, 0.48, 0.02] },
        { p: 1.00, c: [1.00, 0.04, 0.03] }
    ];

    const range = maximum - minimum;
    const t = range > 1e-12
        ? Math.max(0, Math.min(1, (value - minimum) / range))
        : 0.5;

    let lower = stops[0];
    let upper = stops[stops.length - 1];

    for (let i = 0; i < stops.length - 1; i++) {
        if (t >= stops[i].p && t <= stops[i + 1].p) {
            lower = stops[i];
            upper = stops[i + 1];
            break;
        }
    }

    const localT = (t - lower.p) / (upper.p - lower.p);

    return new THREE.Color(
        lower.c[0] + (upper.c[0] - lower.c[0]) * localT,
        lower.c[1] + (upper.c[1] - lower.c[1]) * localT,
        lower.c[2] + (upper.c[2] - lower.c[2]) * localT
    );
}

function thermal3DDispose(viewer) {
    if (!viewer) return;

    while (viewer.group.children.length) {
        const object = viewer.group.children[0];
        viewer.group.remove(object);

        object.geometry?.dispose();

        if (Array.isArray(object.material)) {
            object.material.forEach(m => m.dispose());
        } else {
            object.material?.dispose();
        }
    }
}

function thermal3DDraw(viewer) {
    if (!viewer) return;

    viewer.renderer.render(viewer.scene, viewer.camera);
}

function thermal3DResize(viewer) {
    if (!viewer) return;

    const width = Math.max(viewer.container.clientWidth, 1);
    const height = Math.max(viewer.container.clientHeight, 1);

    viewer.camera.aspect = width / height;
    viewer.camera.updateProjectionMatrix();

    viewer.renderer.setSize(width, height, false);
    thermal3DDraw(viewer);
}

function thermal3DCreateViewer(containerId) {
    const container = document.getElementById(containerId);

    if (!container || !window.THREE) return null;

    if (thermal3DViewers[containerId]) {
        return thermal3DViewers[containerId];
    }

    const scene = new THREE.Scene();
    scene.background = new THREE.Color(0x0b1422);

    const camera = new THREE.PerspectiveCamera(40, 1, 0.1, 3000);
    camera.position.set(145, 125, 155);
    camera.lookAt(0, 0, 0);

    const renderer = new THREE.WebGLRenderer({
        antialias: true,
        alpha: false
    });

    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    renderer.outputEncoding = THREE.sRGBEncoding;

    container.innerHTML = "";
    container.appendChild(renderer.domElement);

    scene.add(new THREE.AmbientLight(0xffffff, 0.75));

    const keyLight = new THREE.DirectionalLight(0xffffff, 1.1);
    keyLight.position.set(120, 160, 100);
    scene.add(keyLight);

    const fillLight = new THREE.DirectionalLight(0x7daaff, 0.45);
    fillLight.position.set(-100, 50, -80);
    scene.add(fillLight);

    const group = new THREE.Group();
    scene.add(group);

    const viewer = {
        container,
        scene,
        camera,
        renderer,
        group,
        dragging: false,
        previousPointer: { x: 0, y: 0 }
    };

    thermal3DViewers[containerId] = viewer;

    container.addEventListener("pointerdown", event => {
        viewer.dragging = true;
        viewer.previousPointer = {
            x: event.clientX,
            y: event.clientY
        };

        container.setPointerCapture(event.pointerId);
    });

    container.addEventListener("pointermove", event => {
        if (!viewer.dragging) return;

        const dx = event.clientX - viewer.previousPointer.x;
        const dy = event.clientY - viewer.previousPointer.y;

        group.rotation.y += dx * 0.008;
        group.rotation.x += dy * 0.008;

        viewer.previousPointer = {
            x: event.clientX,
            y: event.clientY
        };

        thermal3DDraw(viewer);
    });

    container.addEventListener("pointerup", () => {
        viewer.dragging = false;
    });

    container.addEventListener("pointercancel", () => {
        viewer.dragging = false;
    });

    container.addEventListener("wheel", event => {
        event.preventDefault();

        camera.position.multiplyScalar(
            event.deltaY > 0 ? 1.08 : 0.92
        );

        thermal3DDraw(viewer);
    }, { passive: false });

    if (window.ResizeObserver) {
        viewer.resizeObserver = new ResizeObserver(() => {
            thermal3DResize(viewer);
        });

        viewer.resizeObserver.observe(container);
    }

    thermal3DResize(viewer);

    return viewer;
}

function thermal3DRenderFEM(viewer, data, minimum, maximum) {
    const points = data.points;
    const elements = data.elements;
    const temperatures = data.temperatures;

    if (!points?.length || !elements?.length ||
        points.length !== temperatures.length) {
        throw new Error("Invalid FEM visualization data.");
    }

    const faces = new Map();

    const tetraFaces = [
        [0, 1, 2],
        [0, 1, 3],
        [0, 2, 3],
        [1, 2, 3]
    ];

    for (const element of elements) {
        if (!Array.isArray(element) || element.length !== 4) {
            throw new Error("Invalid FEM tetrahedral element.");
        }

        for (const localFace of tetraFaces) {
            const face = localFace.map(index => element[index]);
            const key = [...face].sort((a, b) => a - b).join(",");

            if (faces.has(key)) {
                faces.get(key).count++;
            } else {
                faces.set(key, { face, count: 1 });
            }
        }
    }

    const positions = [];
    const colors = [];

    for (const entry of faces.values()) {
        if (entry.count !== 1) continue;

        for (const nodeIndex of entry.face) {
            const point = points[nodeIndex];
            const temperature = temperatures[nodeIndex];

            if (!point || !Number.isFinite(temperature)) {
                throw new Error("Invalid FEM node temperature.");
            }

            positions.push(
                point[0] - 50,
                point[2] - 17,
                point[1] - 40
            );

            const color = thermal3DColor(
                temperature,
                minimum,
                maximum
            );

            colors.push(color.r, color.g, color.b);
        }
    }

    if (!positions.length) {
        throw new Error("No exterior FEM faces were generated.");
    }

    const geometry = new THREE.BufferGeometry();

    geometry.setAttribute(
        "position",
        new THREE.Float32BufferAttribute(positions, 3)
    );

    geometry.setAttribute(
        "color",
        new THREE.Float32BufferAttribute(colors, 3)
    );

    geometry.computeVertexNormals();

    const material = new THREE.MeshStandardMaterial({
        vertexColors: true,
        side: THREE.DoubleSide,
        roughness: 0.65,
        metalness: 0.05
    });

    viewer.group.add(new THREE.Mesh(geometry, material));
}

function thermal3DRenderCells(viewer, data, minimum, maximum) {
    const cells = data.cells;

    if (!Array.isArray(cells) || !cells.length) {
        throw new Error("Invalid cell visualization data.");
    }

    for (const cell of cells) {
        if (!Array.isArray(cell) || cell.length < 7) {
            throw new Error("Invalid thermal cell data.");
        }

        const [x, y, z, dx, dy, dz, temperature] = cell;

        if (![x, y, z, dx, dy, dz, temperature].every(Number.isFinite) ||
            dx <= 0 || dy <= 0 || dz <= 0) {
            throw new Error("Invalid thermal cell dimensions or temperature.");
        }

        const geometry = new THREE.BoxGeometry(dx, dz, dy);

        const color = thermal3DColor(
            temperature,
            minimum,
            maximum
        );

        const material = new THREE.MeshStandardMaterial({
            color,
            roughness: 0.72,
            metalness: 0.02
        });

        const mesh = new THREE.Mesh(geometry, material);

        mesh.position.set(
            x - 50,
            z - 17,
            y - 40
        );

        viewer.group.add(mesh);
    }
}

function thermal3DUpdateLegend(prefix, minimum, maximum) {
    const minElement = document.getElementById(prefix + "-min");
    const maxElement = document.getElementById(prefix + "-max");

    if (minElement) minElement.textContent = minimum.toFixed(2) + " Â°C";
    if (maxElement) maxElement.textContent = maximum.toFixed(2) + " Â°C";
}

function thermal3DRenderInto(containerId, method, result, minimum, maximum, labelPrefix) {
    const data = result?.visualization;

    if (!data) {
        throw new Error(method.toUpperCase() + " visualization data is missing.");
    }

    const temperatures = data.temperatures;

    if (!Array.isArray(temperatures) || !temperatures.length) {
        throw new Error("Visualization temperature data is empty.");
    }

    const viewer = thermal3DCreateViewer(containerId);
    if (!viewer) return;

    thermal3DDispose(viewer);

    if (data.type === "fem") {
        thermal3DRenderFEM(viewer, data, minimum, maximum);
    } else if (data.type === "cell") {
        thermal3DRenderCells(viewer, data, minimum, maximum);
    } else {
        throw new Error("Unknown visualization type: " + data.type);
    }

    thermal3DUpdateLegend(labelPrefix, minimum, maximum);
    thermal3DDraw(viewer);
}

function renderThermal3D(method, result) {
    const key = method.toLowerCase();

    if (!thermal3DMethods.includes(key)) return;

    const temperatures = result?.visualization?.temperatures;

    if (!Array.isArray(temperatures) || !temperatures.length) {
        console.error("Missing 3D temperatures for " + key);
        return;
    }

    const minimum = Math.min(...temperatures);
    const maximum = Math.max(...temperatures);

    thermal3DRenderInto(
        "thermal-3d-" + key,
        key,
        result,
        minimum,
        maximum,
        "thermal-3d-" + key
    );

    const title = document.getElementById("thermal-3d-solver-" + key);

    if (title) title.textContent = key.toUpperCase() + " COMPLETED";
}

function renderThermalComparison3D(solvers) {
    const executed = (solvers || []).filter(solver =>
        solver.visualization &&
        Array.isArray(solver.visualization.temperatures) &&
        solver.visualization.temperatures.length > 0
    );

    const methods = {
        FEM: "fem",
        FDM: "fdm",
        FVM: "fvm"
    };

    for (const [name, key] of Object.entries(methods)) {
        const result = executed.find(solver => solver.name === name);

        const status = document.getElementById(
            "comparison-3d-status-" + key
        );

        if (!result) {
            const viewer = thermal3DViewers["comparison-3d-" + key];

            if (viewer) {
                thermal3DDispose(viewer);
                thermal3DDraw(viewer);
            }

            const container = document.getElementById(
                "comparison-3d-" + key
            );

            if (container) {
                container.innerHTML =
                    '<div class="thermal-3d-loading">' +
                    name + ' results will appear here.</div>';
            }

            if (status) status.textContent = "NOT RUN";

            thermal3DUpdateLegend(
                "comparison-3d-" + key,
                0,
                0
            );

            continue;
        }

        try {
            const temperatures = result.visualization.temperatures;

            const solverMin = Math.min(...temperatures);
            const solverMax = Math.max(...temperatures);

            thermal3DRenderInto(
                "comparison-3d-" + key,
                key,
                result,
                solverMin,
                solverMax,
                "comparison-3d-" + key
            );

            if (status) status.textContent = "COMPLETED";
        } catch (error) {
            console.error(name + " comparison visualization error:", error);

            if (status) status.textContent = "RENDER ERROR";
        }
    }
}
