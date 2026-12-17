import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";

let wasmModule = null;
let levels = [];
let controller = null;
let currentLevel = 1; // 1-indexed for campaign, 0 for custom
let customLevelData = null;
let autoSolveTimer = null;
let inputMode = "smart"; // "smart" | "pawn" | "tile"
let validPawnMoves = new Set();
let validTileMoves = new Set();

// 3D Scene state
let scene = null;
let camera = null;
let renderer = null;
let controls = null;
let glbTemplates = {};
let tileMeshes = new Map(); // tileId -> { obj, targetX, targetZ, targetRotY }
let pawnObj = null;
let pawnTarget = new THREE.Vector3(0, 0.015, 0);
let hoverMesh = null;
let hitPlanes = [];
const raycaster = new THREE.Raycaster();
const pointerNDC = new THREE.Vector2();
let pointerDownPos = { x: 0, y: 0 };

// Editor state
let selectedPiece = -1; // 1..8 for tiles, 100 for pawn
let placedTiles = [];   // [{ id, pos, orientation }]
let editorPawnPos = -1;

// ---------------- Coordinate & Orientation Helpers ----------------

function orientationToRotY(orient) {
  switch (orient) {
    case 1: return -Math.PI / 2;
    case 2: return Math.PI;
    case 3: return 0;
    case 4: return Math.PI / 2;
    default: return 0;
  }
}

function orientationToDeg(orient) {
  switch (orient) {
    case 1: return 90;
    case 2: return 180;
    case 3: return 0;
    case 4: return 270;
    default: return 0;
  }
}

function cellToWorldXZ(pos) {
  const col = (pos - 1) % 3;
  const row = Math.floor((pos - 1) / 3);
  return { x: (col - 1) * 0.1, z: (row - 1) * 0.1 };
}

function tileModelKey(id) {
  if (id === 1 || id === 2) return "tile_l_top";
  if (id === 3) return "tile_lane_top";
  if (id === 4 || id === 5) return "tile_stairs";
  return "tile_l_bottom"; // 6, 7, 8
}

function isTopTile(id) {
  return id === 1 || id === 2 || id === 3;
}

// ---------------- 3D Scene Setup ----------------

async function loadAllModels() {
  const loader = new GLTFLoader();
  const names = [
    "board_frame",
    "tile_l_top",
    "tile_lane_top",
    "tile_stairs",
    "tile_l_bottom",
    "pawn",
  ];
  const loaded = await Promise.all(
    names.map(
      (name) =>
        new Promise((resolve, reject) => {
          loader.load(
            `models/${name}.glb`,
            (gltf) => resolve([name, gltf.scene]),
            undefined,
            (err) => reject(new Error(`Failed to load models/${name}.glb: ${err}`))
          );
        })
    )
  );
  for (const [name, obj] of loaded) {
    obj.traverse((child) => {
      if (child.isMesh) {
        child.castShadow = true;
        child.receiveShadow = true;
      }
    });
    glbTemplates[name] = obj;
  }
}

function init3DScene() {
  const container = document.getElementById("viewport-3d");
  const w = container.clientWidth || 540;
  const h = container.clientHeight || 440;

  scene = new THREE.Scene();

  camera = new THREE.PerspectiveCamera(38, w / h, 0.01, 10);
  resetCamera();

  renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
  renderer.setSize(w, h);
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.15;
  container.appendChild(renderer.domElement);

  controls = new OrbitControls(camera, renderer.domElement);
  controls.enableDamping = true;
  controls.dampingFactor = 0.08;
  controls.enablePan = false; // keep right-click free for sliding tiles
  controls.minDistance = 0.35;
  controls.maxDistance = 1.15;
  controls.maxPolarAngle = Math.PI / 2.25;
  controls.target.set(0, 0.02, 0);
  controls.update();

  // Studio Lighting
  const hemi = new THREE.HemisphereLight(0xeef4ff, 0x262838, 0.9);
  scene.add(hemi);

  const keyLight = new THREE.DirectionalLight(0xfff6e5, 2.2);
  keyLight.position.set(0.35, 0.75, 0.45);
  keyLight.castShadow = true;
  keyLight.shadow.mapSize.set(1024, 1024);
  keyLight.shadow.camera.near = 0.1;
  keyLight.shadow.camera.far = 2.5;
  const d = 0.28;
  keyLight.shadow.camera.left = -d;
  keyLight.shadow.camera.right = d;
  keyLight.shadow.camera.top = d;
  keyLight.shadow.camera.bottom = -d;
  keyLight.shadow.bias = -0.0005;
  scene.add(keyLight);

  const rimLight = new THREE.DirectionalLight(0x89b4fa, 0.75);
  rimLight.position.set(-0.4, 0.4, -0.45);
  scene.add(rimLight);

  // Board frame
  const boardObj = glbTemplates.board_frame.clone(true);
  scene.add(boardObj);

  // Pawn
  pawnObj = glbTemplates.pawn.clone(true);
  scene.add(pawnObj);

  // Hover highlight ring
  const hoverGeo = new THREE.PlaneGeometry(0.096, 0.096);
  const hoverMat = new THREE.MeshBasicMaterial({
    color: 0xcba6f7,
    transparent: true,
    opacity: 0.28,
    depthWrite: false,
  });
  hoverMesh = new THREE.Mesh(hoverGeo, hoverMat);
  hoverMesh.rotation.x = -Math.PI / 2;
  hoverMesh.position.y = 0.046;
  hoverMesh.visible = false;
  scene.add(hoverMesh);

  // Invisible click/hover hit planes for cells 1..9 + Exit (pos 0)
  const cellGeo = new THREE.PlaneGeometry(0.098, 0.098);
  const cellMat = new THREE.MeshBasicMaterial({ visible: false });
  for (let pos = 1; pos <= 9; pos++) {
    const plane = new THREE.Mesh(cellGeo, cellMat);
    plane.rotation.x = -Math.PI / 2;
    const { x, z } = cellToWorldXZ(pos);
    plane.position.set(x, 0.044, z);
    plane.userData.pos = pos;
    scene.add(plane);
    hitPlanes.push(plane);
  }
  const exitGeo = new THREE.PlaneGeometry(0.04, 0.065);
  const exitPlane = new THREE.Mesh(exitGeo, cellMat);
  exitPlane.rotation.x = -Math.PI / 2;
  exitPlane.position.set(-0.164, 0.038, -0.1);
  exitPlane.userData.pos = 0;
  scene.add(exitPlane);
  hitPlanes.push(exitPlane);

  // Pointer interaction (click vs orbit drag; right-click slides tile in Smart mode)
  const dom = renderer.domElement;
  dom.addEventListener("contextmenu", (e) => e.preventDefault());

  dom.addEventListener("pointerdown", (e) => {
    pointerDownPos = { x: e.clientX, y: e.clientY };
  });

  dom.addEventListener("pointermove", (e) => {
    const pos = pickCell(e);
    if (pos !== null) {
      if (pos === 0) {
        hoverMesh.scale.set(0.42, 0.65, 1);
        hoverMesh.position.set(-0.164, 0.036, -0.1);
      } else {
        hoverMesh.scale.set(1, 1, 1);
        const { x, z } = cellToWorldXZ(pos);
        hoverMesh.position.set(x, 0.046, z);
      }
      const canPawn = validPawnMoves.has(pos);
      const canTile = validTileMoves.has(pos);
      let color = 0x6c7086;
      let opacity = 0.14;
      if (inputMode === "pawn") {
        if (canPawn) { color = 0xf38ba8; opacity = 0.36; }
      } else if (inputMode === "tile") {
        if (canTile) { color = 0x89b4fa; opacity = 0.36; }
      } else {
        if (canPawn && canTile) { color = 0xf9e2af; opacity = 0.42; }
        else if (canPawn) { color = 0xf38ba8; opacity = 0.36; }
        else if (canTile) { color = 0x89b4fa; opacity = 0.36; }
      }
      hoverMesh.material.color.setHex(color);
      hoverMesh.material.opacity = opacity;
      hoverMesh.visible = true;
    } else {
      hoverMesh.visible = false;
    }
  });

  dom.addEventListener("pointerleave", () => {
    hoverMesh.visible = false;
  });

  dom.addEventListener("pointerup", (e) => {
    const dx = e.clientX - pointerDownPos.x;
    const dy = e.clientY - pointerDownPos.y;
    if (Math.hypot(dx, dy) > 6) return; // orbit drag
    const pos = pickCell(e);
    if (pos !== null) {
      handleBoardClick(pos, e.button === 2);
    }
  });

  // Resize observer
  const ro = new ResizeObserver(() => {
    const nw = container.clientWidth;
    const nh = container.clientHeight;
    if (nw > 0 && nh > 0) {
      camera.aspect = nw / nh;
      camera.updateProjectionMatrix();
      renderer.setSize(nw, nh);
    }
  });
  ro.observe(container);

  // Animation loop
  function animate() {
    requestAnimationFrame(animate);
    const alpha = 0.22;

    for (const entry of tileMeshes.values()) {
      entry.obj.position.x = THREE.MathUtils.lerp(entry.obj.position.x, entry.targetX, alpha);
      entry.obj.position.z = THREE.MathUtils.lerp(entry.obj.position.z, entry.targetZ, alpha);
    }

    if (pawnObj) {
      pawnObj.position.lerp(pawnTarget, alpha);
    }

    controls.update();
    renderer.render(scene, camera);
  }
  animate();
}

function resetCamera() {
  if (!camera) return;
  camera.position.set(0.0, 0.56, 0.42);
  if (controls) {
    controls.target.set(0, 0.02, 0);
    controls.update();
  }
}

function pickCell(event) {
  const rect = renderer.domElement.getBoundingClientRect();
  pointerNDC.x = ((event.clientX - rect.left) / rect.width) * 2 - 1;
  pointerNDC.y = -((event.clientY - rect.top) / rect.height) * 2 + 1;
  raycaster.setFromCamera(pointerNDC, camera);
  const hits = raycaster.intersectObjects(hitPlanes, false);
  return hits.length > 0 ? hits[0].object.userData.pos : null;
}

function clear3DTiles() {
  for (const entry of tileMeshes.values()) {
    scene.remove(entry.obj);
  }
  tileMeshes.clear();
}

// ---------------- Game State Sync ----------------

function showScreen(id) {
  stopAutoSolve();
  document.querySelectorAll(".screen").forEach((el) => el.classList.remove("active"));
  document.getElementById(id).classList.add("active");
  if (id === "screen-game" && renderer && camera) {
    const container = document.getElementById("viewport-3d");
    const nw = container.clientWidth;
    const nh = container.clientHeight;
    if (nw > 0 && nh > 0) {
      camera.aspect = nw / nh;
      camera.updateProjectionMatrix();
      renderer.setSize(nw, nh);
    }
  }
}

function setMessage(text, kind = "info") {
  const el = document.getElementById("game-message");
  el.textContent = text;
  el.className = `message ${kind}`;
}

function stopAutoSolve() {
  if (autoSolveTimer !== null) {
    clearInterval(autoSolveTimer);
    autoSolveTimer = null;
    const btn = document.getElementById("btn-autosolve");
    if (btn) btn.textContent = "Auto-Solve";
  }
}

function replaceController(tilesArray, pawnPos) {
  if (controller) {
    controller.delete();
    controller = null;
  }
  controller = new wasmModule.GameController(tilesArray, pawnPos);
}

function loadCampaignLevel(levelNum) {
  stopAutoSolve();
  currentLevel = levelNum;
  const lvl = levels[levelNum - 1];
  clear3DTiles();
  replaceController(lvl.tiles, lvl.pawn);
  document.getElementById("level-label").textContent = `Level ${currentLevel} / ${levels.length}`;
  setMessage(`Level ${currentLevel} (${lvl.name}) Start!`, "info");
  renderGameState(true);
}

function renderGameState(snap = false) {
  if (!controller) return;
  const state = controller.getState();
  const valid = controller.getValidMoves();
  validPawnMoves = new Set(valid.pawnMoves);
  validTileMoves = new Set(valid.tileMoves);

  const tileAtPos = new Map();
  for (const t of state.tiles) {
    tileAtPos.set(t.pos, t);
    const { x, z } = cellToWorldXZ(t.pos);
    const rotY = orientationToRotY(t.orientation);

    let entry = tileMeshes.get(t.id);
    if (!entry) {
      const obj = glbTemplates[tileModelKey(t.id)].clone(true);
      obj.position.set(x, 0.0, z);
      obj.rotation.y = rotY;
      scene.add(obj);
      entry = { obj, targetX: x, targetZ: z, targetRotY: rotY };
      tileMeshes.set(t.id, entry);
    } else {
      entry.targetX = x;
      entry.targetZ = z;
      entry.obj.rotation.y = rotY;
      if (snap) {
        entry.obj.position.set(x, 0.0, z);
      }
    }
  }

  // Pawn position + height based on floor (Top walkway vs Ground hole vs Exit pad)
  if (state.pawnPos === 0) {
    pawnTarget.set(-0.164, 0.034, -0.1);
  } else {
    const { x, z } = cellToWorldXZ(state.pawnPos);
    const curTile = tileAtPos.get(state.pawnPos);
    let y = 0.005;
    let ox = 0;
    let oz = 0;
    if (curTile) {
      const r = orientationToRotY(curTile.orientation);
      if (curTile.id === 1 || curTile.id === 2) {
        // Top L-tile walkway center (+11mm, -11mm in local X, Z)
        y = 0.034;
        ox = Math.cos(r) * 0.011 + Math.sin(r) * (-0.011);
        oz = -Math.sin(r) * 0.011 + Math.cos(r) * (-0.011);
      } else if (curTile.id === 3) {
        // Top straight lane center
        y = 0.034;
      } else if (curTile.id === 4 || curTile.id === 5) {
        // Seated inside the stairs tile's hole (+14mm in local +X)
        y = 0.005;
        ox = Math.cos(r) * 0.014;
        oz = -Math.sin(r) * 0.014;
      } else {
        // Seated inside bottom L-tile hole (+8mm, -8mm in local X, Z)
        y = 0.005;
        ox = Math.cos(r) * 0.008 + Math.sin(r) * (-0.008);
        oz = -Math.sin(r) * 0.008 + Math.cos(r) * (-0.008);
      }
    }
    pawnTarget.set(x + ox, y, z + oz);
  }

  if (snap && pawnObj) {
    pawnObj.position.copy(pawnTarget);
  }

  // Hint / Next Level button state
  const hintBtn = document.getElementById("btn-hint");
  if (state.isGoal) {
    stopAutoSolve();
    setMessage("Level Complete!", "goal");
    hintBtn.className = "btn btn-goal";
    hintBtn.textContent =
      currentLevel > 0 && currentLevel < levels.length ? "Next Level" : "Finish";
  } else {
    hintBtn.className = "btn btn-primary";
    hintBtn.textContent = "Hint / Solve Next";
  }
}

function handleBoardClick(clickedPos, isRightClick = false) {
  if (!controller || controller.isGoal()) return;
  stopAutoSolve();

  if (inputMode === "pawn") {
    if (controller.movePawn(clickedPos)) {
      setMessage("Pawn moved.", "info");
      renderGameState();
    } else {
      setMessage("Pawn cannot move there!", "error");
    }
    return;
  }

  if (inputMode === "tile") {
    if (clickedPos > 0 && controller.moveTile(clickedPos)) {
      setMessage("Tile slid.", "info");
      renderGameState();
    } else {
      setMessage("That tile cannot slide!", "error");
    }
    return;
  }

  // Smart mode: right-click always slides tile; left-click prefers pawn if both are valid
  const canPawn = validPawnMoves.has(clickedPos);
  const canTile = clickedPos > 0 && validTileMoves.has(clickedPos);

  if (isRightClick) {
    if (canTile && controller.moveTile(clickedPos)) {
      setMessage("Tile slid.", "info");
      renderGameState();
    } else {
      setMessage("That tile cannot slide!", "error");
    }
    return;
  }

  if (canPawn && controller.movePawn(clickedPos)) {
    setMessage(
      canTile ? "Pawn moved. (Tip: Right-click or use Slide Tile to slide)" : "Pawn moved.",
      "info"
    );
    renderGameState();
  } else if (canTile && controller.moveTile(clickedPos)) {
    setMessage("Tile slid.", "info");
    renderGameState();
  } else {
    setMessage("Invalid move!", "error");
  }
}

// ---------------- 2D Custom Level Editor ----------------

function posTo2DXY(pos, offset) {
  const col = (pos - 1) % 3;
  const row = Math.floor((pos - 1) / 3);
  return { x: col * 100 + offset, y: row * 100 + offset };
}

function createTileInnerHTML(id, orientation) {
  const isTop = isTopTile(id);
  const isL = id === 1 || id === 2 || id >= 6;
  const isLane = id === 3;
  const isStairs = id === 4 || id === 5;
  const deg = orientationToDeg(orientation);

  let paths = "";
  if (isL) {
    paths = `<div class="path-bar path-l-h"></div><div class="path-bar path-l-v"></div>`;
  } else if (isLane) {
    paths = `<div class="path-bar path-lane"></div>`;
  } else if (isStairs) {
    paths = `<div class="path-bar path-stairs"></div>`;
  }

  return `
    <div class="tile-inner ${isTop ? "tile-top" : "tile-bottom"}" style="transform: rotate(${deg}deg)">
      <div class="tile-bg"></div>
      ${paths}
    </div>
  `;
}

function renderEditor() {
  const tilesEl = document.getElementById("editor-tiles");
  tilesEl.innerHTML = "";
  for (const t of placedTiles) {
    const tileEl = document.createElement("div");
    tileEl.className = "tile";
    const xy = posTo2DXY(t.pos, 12);
    tileEl.style.left = `${xy.x}px`;
    tileEl.style.top = `${xy.y}px`;
    tileEl.innerHTML = createTileInnerHTML(t.id, t.orientation);
    tilesEl.appendChild(tileEl);
  }

  const pawnEl = document.getElementById("editor-pawn");
  if (editorPawnPos === -1) {
    pawnEl.classList.add("hidden");
  } else {
    pawnEl.classList.remove("hidden");
    const pPos = posTo2DXY(editorPawnPos, 40);
    pawnEl.style.left = `${pPos.x}px`;
    pawnEl.style.top = `${pPos.y}px`;
  }

  const paletteEl = document.getElementById("editor-palette");
  paletteEl.innerHTML = "";

  for (let id = 1; id <= 8; id++) {
    const used = placedTiles.some((t) => t.id === id);
    const item = document.createElement("div");
    item.className = `palette-item${selectedPiece === id ? " selected" : ""}${used ? " used" : ""}`;
    item.innerHTML = `<div class="palette-tile-preview">${createTileInnerHTML(id, 1)}</div>`;
    item.addEventListener("click", () => {
      if (!used) {
        selectedPiece = id;
        renderEditor();
      }
    });
    paletteEl.appendChild(item);
  }

  const pawnUsed = editorPawnPos !== -1;
  const pawnItem = document.createElement("div");
  pawnItem.className = `palette-item${selectedPiece === 100 ? " selected" : ""}${pawnUsed ? " used" : ""}`;
  pawnItem.innerHTML = `<div class="palette-pawn-preview"></div>`;
  pawnItem.addEventListener("click", () => {
    if (!pawnUsed) {
      selectedPiece = 100;
      renderEditor();
    }
  });
  paletteEl.appendChild(pawnItem);

  document.getElementById("btn-play-custom").disabled =
    !(placedTiles.length === 8 && editorPawnPos !== -1);
}

function buildEditorGrid() {
  const grid = document.getElementById("editor-grid");
  grid.innerHTML = "";
  for (let pos = 1; pos <= 9; pos++) {
    const cell = document.createElement("div");
    cell.className = "grid-cell";

    cell.addEventListener("click", () => {
      document.getElementById("editor-error").textContent = "";

      if (selectedPiece === 100) {
        editorPawnPos = pos;
        selectedPiece = -1;
        renderEditor();
        return;
      }

      const existing = placedTiles.find((t) => t.pos === pos);
      if (existing) {
        existing.orientation = (existing.orientation % 4) + 1;
        renderEditor();
        return;
      }

      if (selectedPiece >= 1 && selectedPiece <= 8) {
        if (!placedTiles.some((t) => t.id === selectedPiece)) {
          placedTiles.push({ id: selectedPiece, pos, orientation: 1 });
          selectedPiece = -1;
          renderEditor();
        }
      }
    });

    const removeAtPos = (e) => {
      e.preventDefault();
      placedTiles = placedTiles.filter((t) => t.pos !== pos);
      if (editorPawnPos === pos) editorPawnPos = -1;
      renderEditor();
    };
    cell.addEventListener("dblclick", removeAtPos);
    cell.addEventListener("contextmenu", removeAtPos);
    grid.appendChild(cell);
  }
}

function launchCustomLevel() {
  const errEl = document.getElementById("editor-error");
  errEl.textContent = "";

  const inputData = Array.from({ length: 10 }, () => [0, 0]);
  const usedPos = new Set();
  for (const t of placedTiles) {
    inputData[t.id] = [t.pos, t.orientation];
    usedPos.add(t.pos);
  }
  let waterPos = -1;
  for (let p = 1; p <= 9; p++) {
    if (!usedPos.has(p)) {
      waterPos = p;
      inputData[9] = [p, 0];
      break;
    }
  }

  const pawnTile = placedTiles.find((t) => t.pos === editorPawnPos);
  if (editorPawnPos === waterPos || !pawnTile || isTopTile(pawnTile.id)) {
    errEl.textContent = "Pawn must start on a ground or stairs tile (not water or top corridor)!";
    return;
  }

  const candidate = new wasmModule.GameController(inputData, editorPawnPos);
  if (!candidate.isSolvable()) {
    candidate.delete();
    errEl.textContent = "This level is unsolvable!";
    return;
  }

  if (controller) controller.delete();
  controller = candidate;
  currentLevel = 0;
  customLevelData = { tiles: inputData, pawn: editorPawnPos };
  clear3DTiles();
  document.getElementById("level-label").textContent = "Custom Level";
  setMessage("Custom Level Start!", "info");
  showScreen("screen-game");
  renderGameState(true);
}

// ---------------- Bootstrap ----------------

async function init() {
  const [mod, levelsResp] = await Promise.all([
    window.createTempleTrapModule(),
    fetch("./levels.json").then((r) => r.json()),
    loadAllModels(),
  ]);

  wasmModule = mod;
  levels = levelsResp.levels;

  init3DScene();
  buildEditorGrid();
  renderEditor();

  document.getElementById("btn-play-campaign").addEventListener("click", () => {
    loadCampaignLevel(1);
    showScreen("screen-game");
  });

  document.getElementById("btn-custom-builder").addEventListener("click", () => {
    showScreen("screen-editor");
  });

  document.getElementById("btn-game-back").addEventListener("click", () => {
    showScreen("screen-menu");
  });

  document.getElementById("btn-editor-back").addEventListener("click", () => {
    showScreen("screen-menu");
  });

  document.getElementById("btn-reset-cam").addEventListener("click", resetCamera);

  document.querySelectorAll(".mode-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      inputMode = btn.dataset.mode;
      document.querySelectorAll(".mode-btn").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
    });
  });

  document.getElementById("btn-hint").addEventListener("click", () => {
    if (!controller) return;
    stopAutoSolve();
    if (controller.isGoal()) {
      if (currentLevel > 0 && currentLevel < levels.length) {
        loadCampaignLevel(currentLevel + 1);
      } else {
        showScreen("screen-menu");
      }
      return;
    }

    if (controller.applyHint()) {
      setMessage("Hint applied.", "info");
      renderGameState();
    } else {
      setMessage("No path found!", "error");
    }
  });

  document.getElementById("btn-autosolve").addEventListener("click", () => {
    if (!controller || controller.isGoal()) return;
    if (autoSolveTimer !== null) {
      stopAutoSolve();
      return;
    }
    const btn = document.getElementById("btn-autosolve");
    btn.textContent = "Stop";
    autoSolveTimer = setInterval(() => {
      if (!controller || controller.isGoal()) {
        stopAutoSolve();
        return;
      }
      if (controller.applyHint()) {
        setMessage("Auto-solving...", "info");
        renderGameState();
      } else {
        stopAutoSolve();
        setMessage("No path found!", "error");
      }
    }, 300);
  });

  document.getElementById("btn-reset").addEventListener("click", () => {
    clear3DTiles();
    if (currentLevel > 0) {
      loadCampaignLevel(currentLevel);
    } else if (customLevelData) {
      replaceController(customLevelData.tiles, customLevelData.pawn);
      setMessage("Custom Level Reset.", "info");
      renderGameState(true);
    }
  });

  document.getElementById("btn-play-custom").addEventListener("click", launchCustomLevel);

  showScreen("screen-menu");
}

init().catch((err) => {
  console.error(err);
  document.getElementById("loading-status").textContent =
    `Failed to initialize: ${err.message}`;
});
