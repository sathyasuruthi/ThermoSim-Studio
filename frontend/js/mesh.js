let meshScene = null;
let meshCamera = null;
let meshRenderer = null;
let meshGroup = null;
let meshInitialized = false;

let meshRotationX = -0.45;
let meshRotationY = 0.65;
let meshDistance = 230;

let meshDragging = false;
let meshPreviousX = 0;
let meshPreviousY = 0;

function initializeMeshViewer() {
    const viewport = document.getElementById("mesh-viewport");

    if (!viewport || typeof THREE === "undefined") {
        const loading = document.getElementById("mesh-loading");

        if (loading) {
            loading.textContent = "3D library unavailable. Check internet connection.";
        }

        return;
    }

    if (meshInitialized) {
        resizeMeshRenderer();
        return;
    }

    meshScene = new THREE.Scene();
    meshScene.background = new THREE.Color(0x101b2b);

    meshCamera = new THREE.PerspectiveCamera(
        40,
        viewport.clientWidth / viewport.clientHeight,
        0.1,
        2000
    );

    meshRenderer = new THREE.WebGLRenderer({
        antialias: true,
        alpha: false
    });

    meshRenderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    meshRenderer.setSize(viewport.clientWidth, viewport.clientHeight);

    viewport.insertBefore(
        meshRenderer.domElement,
        viewport.querySelector(".viewport-controls")
    );

    meshScene.add(new THREE.AmbientLight(0xffffff, 1.5));

    const light = new THREE.DirectionalLight(0xffffff, 2);
    light.position.set(100, 150, 120);
    meshScene.add(light);

    const fill = new THREE.DirectionalLight(0x719cff, 1);
    fill.position.set(-100, 50, -100);
    meshScene.add(fill);

    const grid = new THREE.GridHelper(220, 22, 0x405779, 0x263b56);
    grid.position.y = -40;
    meshScene.add(grid);

    meshGroup = new THREE.Group();
    meshScene.add(meshGroup);

    setupMeshMouseControls();

    document.getElementById("mesh-reset-camera").addEventListener("click", () => {
        meshRotationX = -0.45;
        meshRotationY = 0.65;
        meshDistance = 230;
        updateMeshCamera();
    });

    document.getElementById("generate-mesh").addEventListener(
        "click",
        generateComputationalMesh
    );

    window.addEventListener("resize", resizeMeshRenderer);

    meshInitialized = true;

    updateMeshCamera();

    document.getElementById("mesh-loading").style.display = "none";

    animateMeshViewer();

    generateComputationalMesh();
}

function updateMeshCamera() {
    if (!meshCamera) return;

    meshCamera.position.set(
        meshDistance * Math.sin(meshRotationY) * Math.cos(meshRotationX),
        meshDistance * Math.sin(-meshRotationX),
        meshDistance * Math.cos(meshRotationY) * Math.cos(meshRotationX)
    );

    meshCamera.lookAt(0, 0, 0);
}

function setupMeshMouseControls() {
    const canvas = meshRenderer.domElement;

    canvas.addEventListener("pointerdown", event => {
        meshDragging = true;
        meshPreviousX = event.clientX;
        meshPreviousY = event.clientY;
        canvas.setPointerCapture(event.pointerId);
    });

    canvas.addEventListener("pointermove", event => {
        if (!meshDragging) return;

        meshRotationY += (event.clientX - meshPreviousX) * 0.008;

        meshRotationX = Math.max(
            -1.35,
            Math.min(
                1.35,
                meshRotationX + (event.clientY - meshPreviousY) * 0.008
            )
        );

        meshPreviousX = event.clientX;
        meshPreviousY = event.clientY;

        updateMeshCamera();
    });

    canvas.addEventListener("pointerup", () => meshDragging = false);
    canvas.addEventListener("pointercancel", () => meshDragging = false);

    canvas.addEventListener("wheel", event => {
        event.preventDefault();

        meshDistance = Math.max(
            90,
            Math.min(600, meshDistance + event.deltaY * 0.25)
        );

        updateMeshCamera();
    }, { passive: false });
}

function resizeMeshRenderer() {
    if (!meshRenderer || !meshCamera) return;

    const viewport = document.getElementById("mesh-viewport");

    meshCamera.aspect = viewport.clientWidth / viewport.clientHeight;
    meshCamera.updateProjectionMatrix();

    meshRenderer.setSize(viewport.clientWidth, viewport.clientHeight);
}

function animateMeshViewer() {
    requestAnimationFrame(animateMeshViewer);

    if (meshRenderer && meshScene && meshCamera) {
        meshRenderer.render(meshScene, meshCamera);
    }
}

function clearMeshPreview() {
    while (meshGroup.children.length > 0) {
        const object = meshGroup.children[0];

        meshGroup.remove(object);

        if (object.geometry) object.geometry.dispose();

        if (object.material) {
            if (Array.isArray(object.material)) {
                object.material.forEach(m => m.dispose());
            } else {
                object.material.dispose();
            }
        }
    }
}

function addMeshLine(points, material) {
    const geometry = new THREE.BufferGeometry().setFromPoints(points);

    const line = new THREE.Line(geometry, material);

    meshGroup.add(line);
}

function createStructuredMeshPreview(cellSize) {
    clearMeshPreview();

    const L = 125;
    const W = 100;
    const B = 6.25;
    const H = 37.5;
    const F = 2.5;
    const finCount = 8;

    const xDivisions = Math.max(2, Math.min(25, Math.ceil(L / (cellSize * 1.25))));
    const yDivisions = Math.max(2, Math.min(25, Math.ceil(W / (cellSize * 1.25))));
    const zDivisions = Math.max(2, Math.min(15, Math.ceil((B + H) / (cellSize * 1.25))));

    const wireMaterial = new THREE.LineBasicMaterial({
        color: 0x59c8e8,
        transparent: true,
        opacity: 0.8
    });

    const finMaterial = new THREE.LineBasicMaterial({
        color: 0x8a9bff,
        transparent: true,
        opacity: 0.85
    });

    const solidMaterial = new THREE.MeshStandardMaterial({
        color: 0x526d96,
        metalness: 0.65,
        roughness: 0.35,
        transparent: true,
        opacity: 0.28
    });

    const base = new THREE.Mesh(
        new THREE.BoxGeometry(L, B, W),
        solidMaterial
    );

    base.position.y = B / 2;

    meshGroup.add(base);

    // Base grid lines along X
    for (let i = 0; i <= xDivisions; i++) {
        const x = -L / 2 + L * i / xDivisions;

        addMeshLine([
            new THREE.Vector3(x, B + 0.1, -W / 2),
            new THREE.Vector3(x, B + 0.1, W / 2)
        ], wireMaterial);
    }

    // Base grid lines along Y
    for (let j = 0; j <= yDivisions; j++) {
        const z = -W / 2 + W * j / yDivisions;

        addMeshLine([
            new THREE.Vector3(-L / 2, B + 0.1, z),
            new THREE.Vector3(L / 2, B + 0.1, z)
        ], wireMaterial);
    }

    const spacing = (W - F) / (finCount - 1);

    for (let fin = 0; fin < finCount; fin++) {
        const z = -W / 2 + F / 2 + spacing * fin;

        const finMesh = new THREE.Mesh(
            new THREE.BoxGeometry(L, H, F),
            solidMaterial
        );

        finMesh.position.set(0, B + H / 2, z);

        meshGroup.add(finMesh);

        // Grid lines across the fin surface
        for (let i = 0; i <= xDivisions; i++) {
            const x = -L / 2 + L * i / xDivisions;

            addMeshLine([
                new THREE.Vector3(x, B, z),
                new THREE.Vector3(x, B + H, z)
            ], finMaterial);
        }

        for (let k = 0; k <= zDivisions; k++) {
            const y = B + H * k / zDivisions;

            addMeshLine([
                new THREE.Vector3(-L / 2, y, z),
                new THREE.Vector3(L / 2, y, z)
            ], finMaterial);
        }
    }

    meshGroup.position.y = -(B + H) / 2;

    meshDistance = 260;

    updateMeshCamera();
}

async function generateComputationalMesh() {
    const button = document.getElementById("generate-mesh");

    const cellSize = Number(
        document.getElementById("mesh-cell-size").value
    );

    if (!Number.isFinite(cellSize) || cellSize < 0.5 || cellSize > 50) {
        showToast("Cell size must be between 0.5 and 50 mm.");
        return;
    }

    button.disabled = true;
    button.innerHTML = "Generating Mesh...";

    try {
        const result = await generateMesh({ cellSize });

        document.getElementById("mesh-stat-nodes").textContent =
            formatNumber(result.nodeCount);

        document.getElementById("mesh-stat-elements").textContent =
            formatNumber(result.elementCount);

        document.getElementById("mesh-stat-volumes").textContent =
            formatNumber(result.controlVolumeCount);

        document.getElementById("mesh-stat-volume").textContent =
            formatNumber(result.meshVolume);

        document.getElementById("mesh-nx").textContent = result.nx;
        document.getElementById("mesh-ny").textContent = result.ny;
        document.getElementById("mesh-nz").textContent = result.nz;

        const volumeMatches = Math.abs(result.meshVolume - 88000) < 0.001;

        const validation = document.getElementById("mesh-validation");

        validation.className = "mesh-validation " +
            (volumeMatches ? "valid" : "invalid");

        validation.textContent = volumeMatches
            ? "✓ Mesh volume matches the default geometry volume (88,000 mm³)."
            : "⚠ Mesh volume differs from the default geometry reference. Check the geometry configuration.";

        createStructuredMeshPreview(cellSize);

        document.getElementById("mesh-view-status").textContent =
            `Mesh generated · ${formatNumber(result.elementCount)} tetrahedral elements`;

        showToast("Computational mesh generated successfully.");

    } catch (error) {
        console.error("Mesh generation error:", error);

        showToast("Mesh generation failed: " + error.message);
    } finally {
        button.disabled = false;
        button.innerHTML = 'Generate Mesh <span>→</span>';
    }
}

window.initializeMeshViewer = initializeMeshViewer;
