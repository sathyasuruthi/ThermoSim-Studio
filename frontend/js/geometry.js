let geometryScene = null;
let geometryCamera = null;
let geometryRenderer = null;
let geometryModelGroup = null;
let geometryAnimationFrame = null;

let geometryInitialized = false;

let cameraRotationX = -0.45;
let cameraRotationY = 0.65;
let cameraDistance = 230;

let dragging = false;
let previousMouseX = 0;
let previousMouseY = 0;

function initializeGeometryViewer() {
    const viewport = document.getElementById("geometry-viewport");

    if (!viewport || typeof THREE === "undefined") {
        const loading = document.getElementById("viewport-loading");

        if (loading) {
            loading.textContent = "3D library unavailable. Check internet connection.";
        }

        return;
    }

    if (geometryInitialized) {
        resizeGeometryRenderer();
        return;
    }

    geometryScene = new THREE.Scene();
    geometryScene.background = new THREE.Color(0x101b2b);

    geometryCamera = new THREE.PerspectiveCamera(
        40,
        viewport.clientWidth / viewport.clientHeight,
        0.1,
        2000
    );

    geometryRenderer = new THREE.WebGLRenderer({
        antialias: true,
        alpha: false
    });

    geometryRenderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    geometryRenderer.setSize(viewport.clientWidth, viewport.clientHeight);

    viewport.insertBefore(
        geometryRenderer.domElement,
        viewport.querySelector(".viewport-controls")
    );

    geometryScene.add(new THREE.AmbientLight(0xffffff, 1.5));

    const mainLight = new THREE.DirectionalLight(0xffffff, 2.0);
    mainLight.position.set(100, 150, 120);
    geometryScene.add(mainLight);

    const fillLight = new THREE.DirectionalLight(0x719cff, 1.0);
    fillLight.position.set(-100, 50, -100);
    geometryScene.add(fillLight);

    const grid = new THREE.GridHelper(220, 22, 0x405779, 0x263b56);
    grid.position.y = -40;
    geometryScene.add(grid);

    geometryModelGroup = new THREE.Group();
    geometryScene.add(geometryModelGroup);

    setupGeometryMouseControls();

    window.addEventListener("resize", resizeGeometryRenderer);

    document.getElementById("reset-camera").addEventListener("click", () => {
        cameraRotationX = -0.45;
        cameraRotationY = 0.65;
        cameraDistance = 230;
        updateGeometryCamera();
    });

    document.getElementById("generate-geometry").addEventListener(
        "click",
        generateGeometryModel
    );

    geometryInitialized = true;

    updateGeometryCamera();

    document.getElementById("viewport-loading").style.display = "none";

    animateGeometryViewer();

    generateGeometryModel();
}

function updateGeometryCamera() {
    if (!geometryCamera) return;

    geometryCamera.position.set(
        cameraDistance * Math.sin(cameraRotationY) * Math.cos(cameraRotationX),
        cameraDistance * Math.sin(-cameraRotationX),
        cameraDistance * Math.cos(cameraRotationY) * Math.cos(cameraRotationX)
    );

    geometryCamera.lookAt(0, 0, 0);
}

function setupGeometryMouseControls() {
    const canvas = geometryRenderer.domElement;

    canvas.addEventListener("pointerdown", event => {
        dragging = true;
        previousMouseX = event.clientX;
        previousMouseY = event.clientY;
        canvas.setPointerCapture(event.pointerId);
    });

    canvas.addEventListener("pointermove", event => {
        if (!dragging) return;

        const deltaX = event.clientX - previousMouseX;
        const deltaY = event.clientY - previousMouseY;

        cameraRotationY += deltaX * 0.008;
        cameraRotationX = Math.max(
            -1.35,
            Math.min(1.35, cameraRotationX + deltaY * 0.008)
        );

        previousMouseX = event.clientX;
        previousMouseY = event.clientY;

        updateGeometryCamera();
    });

    canvas.addEventListener("pointerup", () => dragging = false);
    canvas.addEventListener("pointercancel", () => dragging = false);

    canvas.addEventListener("wheel", event => {
        event.preventDefault();

        cameraDistance = Math.max(
            90,
            Math.min(600, cameraDistance + event.deltaY * 0.25)
        );

        updateGeometryCamera();
    }, { passive: false });
}

function resizeGeometryRenderer() {
    if (!geometryRenderer || !geometryCamera) return;

    const viewport = document.getElementById("geometry-viewport");

    geometryCamera.aspect = viewport.clientWidth / viewport.clientHeight;
    geometryCamera.updateProjectionMatrix();

    geometryRenderer.setSize(viewport.clientWidth, viewport.clientHeight);
}

function animateGeometryViewer() {
    geometryAnimationFrame = requestAnimationFrame(animateGeometryViewer);

    if (geometryRenderer && geometryScene && geometryCamera) {
        geometryRenderer.render(geometryScene, geometryCamera);
    }
}

function clearGeometryModel() {
    while (geometryModelGroup.children.length > 0) {
        const object = geometryModelGroup.children[0];

        geometryModelGroup.remove(object);

        if (object.geometry) object.geometry.dispose();

        if (object.material) {
            if (Array.isArray(object.material)) {
                object.material.forEach(material => material.dispose());
            } else {
                object.material.dispose();
            }
        }
    }
}

function addGeometryBox(group, x, y, z, width, height, depth, material) {
    const mesh = new THREE.Mesh(
        new THREE.BoxGeometry(width, height, depth),
        material
    );

    mesh.position.set(x, y, z);

    group.add(mesh);

    const edges = new THREE.EdgesGeometry(mesh.geometry);

    const outline = new THREE.LineSegments(
        edges,
        new THREE.LineBasicMaterial({ color: 0x9cb8dc, transparent: true, opacity: 0.35 })
    );

    outline.position.copy(mesh.position);

    group.add(outline);
}

function createGeometryPreview(parameters) {
    clearGeometryModel();

    const {
        length,
        width,
        baseThickness,
        finHeight,
        finThickness,
        finCount
    } = parameters;

    const scale = 1.25;

    const L = length * scale;
    const W = width * scale;
    const B = baseThickness * scale;
    const H = finHeight * scale;
    const F = finThickness * scale;

    const baseMaterial = new THREE.MeshStandardMaterial({
        color: 0x647fa8,
        metalness: 0.72,
        roughness: 0.3
    });

    const finMaterial = new THREE.MeshStandardMaterial({
        color: 0x7b91c2,
        metalness: 0.68,
        roughness: 0.28
    });

    // Base plate
    addGeometryBox(
        geometryModelGroup,
        0,
        B / 2,
        0,
        L,
        B,
        W,
        baseMaterial
    );

    // Fins distributed across the width
    const spacing = finCount > 1
        ? (W - F) / (finCount - 1)
        : 0;

    for (let i = 0; i < finCount; i++) {
        const z = finCount > 1
            ? -W / 2 + F / 2 + spacing * i
            : 0;

        addGeometryBox(
            geometryModelGroup,
            0,
            B + H / 2,
            z,
            L,
            H,
            F,
            finMaterial
        );
    }

    const totalHeight = B + H;

    geometryModelGroup.position.set(
        0,
        -totalHeight / 2,
        0
    );

    const maxDimension = Math.max(L, W, totalHeight);

    cameraDistance = Math.max(150, maxDimension * 2.1);

    updateGeometryCamera();
}

async function generateGeometryModel() {
    const button = document.getElementById("generate-geometry");

    const parameters = {
        length: Number(document.getElementById("geo-length").value),
        width: Number(document.getElementById("geo-width").value),
        baseThickness: Number(document.getElementById("geo-base").value),
        finHeight: Number(document.getElementById("geo-fin-height").value),
        finThickness: Number(document.getElementById("geo-fin-thickness").value),
        finCount: Number(document.getElementById("geo-fin-count").value)
    };

    for (const [key, value] of Object.entries(parameters)) {
        if (!Number.isFinite(value) || value <= 0) {
            showToast(`Invalid geometry parameter: ${key}`);
            return;
        }
    }

    if (!Number.isInteger(parameters.finCount)) {
        showToast("Fin count must be a whole number.");
        return;
    }

    button.disabled = true;
    button.innerHTML = "Generating Geometry...";

    try {
        const result = await generateGeometry(parameters);

        createGeometryPreview(parameters);

        document.getElementById("geo-vertices").textContent =
            formatNumber(result.vertexCount);

        document.getElementById("geo-triangles").textContent =
            formatNumber(result.triangleCount);

        document.getElementById("geo-volume").textContent =
            formatNumber(result.volume);

        document.getElementById("geo-surface").textContent =
            formatNumber(result.surfaceArea);

        document.getElementById("bound-min-x").textContent =
            result.bounds.minimum.x;

        document.getElementById("bound-min-y").textContent =
            result.bounds.minimum.y;

        document.getElementById("bound-min-z").textContent =
            result.bounds.minimum.z;

        document.getElementById("bound-max-x").textContent =
            result.bounds.maximum.x;

        document.getElementById("bound-max-y").textContent =
            result.bounds.maximum.y;

        document.getElementById("bound-max-z").textContent =
            result.bounds.maximum.z;

        document.getElementById("geometry-view-status").textContent =
            "Geometry generated successfully · " + result.finCount + " fins";

        showToast("Geometry generated successfully.");

    } catch (error) {
        console.error("Geometry generation error:", error);

        showToast("Geometry generation failed: " + error.message);
    } finally {
        button.disabled = false;
        button.innerHTML = 'Generate Geometry <span>→</span>';
    }
}

window.initializeGeometryViewer = initializeGeometryViewer;
