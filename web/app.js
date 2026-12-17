let wasmModule = null;
let levels = [];
let controller = null;
let currentLevel = 1; // 1-indexed for campaign, 0 for custom
let customLevelData = null;
let autoSolveTimer = null;

// Editor state
let selectedPiece = -1; // 1..8 for tiles, 100 for pawn
let placedTiles = [];   // [{ id, pos, orientation }]
let editorPawnPos = -1;

function orientationToDeg(orient) {
  switch (orient) {
    case 1: return 90;
    case 2: return 180;
    case 3: return 0;
    case 4: return 270;
    default: return 0;
  }
}

function posToXY(pos, offset) {
  const col = (pos - 1) % 3;
  const row = Math.floor((pos - 1) / 3);
  return { x: col * 100 + offset, y: row * 100 + offset };
}

function createTileInnerHTML(id, orientation) {
  const isTop = id === 1 || id === 2 || id === 3;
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

function showScreen(id) {
  stopAutoSolve();
  document.querySelectorAll(".screen").forEach((el) => el.classList.remove("active"));
  document.getElementById(id).classList.add("active");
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
  replaceController(lvl.tiles, lvl.pawn);
  document.getElementById("level-label").textContent = `Level ${currentLevel} / ${levels.length}`;
  setMessage(`Level ${currentLevel} (${lvl.name}) Start!`, "info");
  renderGameState();
}

function renderGameState() {
  if (!controller) return;
  const state = controller.getState();

  // Water
  const waterEl = document.getElementById("game-water");
  const wPos = posToXY(state.waterPos, 10);
  waterEl.style.left = `${wPos.x}px`;
  waterEl.style.top = `${wPos.y}px`;

  // Pawn
  const pawnEl = document.getElementById("game-pawn");
  if (state.pawnPos === 0) {
    pawnEl.style.left = "-10px";
    pawnEl.style.top = "40px";
  } else {
    const pPos = posToXY(state.pawnPos, 40);
    pawnEl.style.left = `${pPos.x}px`;
    pawnEl.style.top = `${pPos.y}px`;
  }

  // Tiles (reuse DOM nodes by tile id for smooth sliding transitions)
  const container = document.getElementById("game-tiles");
  const seenIds = new Set();

  for (const t of state.tiles) {
    seenIds.add(t.id);
    let tileEl = container.querySelector(`.tile[data-id="${t.id}"]`);
    if (!tileEl) {
      tileEl = document.createElement("div");
      tileEl.className = "tile";
      tileEl.dataset.id = String(t.id);
      tileEl.innerHTML = createTileInnerHTML(t.id, t.orientation);
      container.appendChild(tileEl);
    } else {
      const inner = tileEl.querySelector(".tile-inner");
      if (inner) {
        inner.style.transform = `rotate(${orientationToDeg(t.orientation)}deg)`;
      }
    }
    const xy = posToXY(t.pos, 12);
    tileEl.style.left = `${xy.x}px`;
    tileEl.style.top = `${xy.y}px`;
  }

  for (const child of Array.from(container.children)) {
    if (!seenIds.has(Number(child.dataset.id))) {
      child.remove();
    }
  }

  // Hint / Next Level button state
  const hintBtn = document.getElementById("btn-hint");
  if (state.isGoal) {
    stopAutoSolve();
    setMessage("Level Complete!", "goal");
    hintBtn.className = "btn btn-goal";
    if (currentLevel > 0 && currentLevel < levels.length) {
      hintBtn.textContent = "Next Level";
    } else {
      hintBtn.textContent = "Finish";
    }
  } else {
    hintBtn.className = "btn btn-primary";
    hintBtn.textContent = "Hint / Solve Next";
  }
}

function handleBoardClick(clickedPos) {
  if (!controller || controller.isGoal()) return;
  stopAutoSolve();

  if (controller.movePawn(clickedPos)) {
    setMessage("Pawn moved.", "info");
    renderGameState();
  } else if (controller.moveTile(clickedPos)) {
    setMessage("Tile moved.", "info");
    renderGameState();
  } else {
    setMessage("Invalid move!", "error");
  }
}

function buildGameClickGrid() {
  const grid = document.getElementById("game-click-grid");
  grid.innerHTML = "";
  for (let pos = 1; pos <= 9; pos++) {
    const cell = document.createElement("div");
    cell.className = "grid-cell";
    cell.addEventListener("click", () => handleBoardClick(pos));
    grid.appendChild(cell);
  }
}

// ---------------- Custom Level Editor ----------------

function renderEditor() {
  const tilesEl = document.getElementById("editor-tiles");
  tilesEl.innerHTML = "";
  for (const t of placedTiles) {
    const tileEl = document.createElement("div");
    tileEl.className = "tile";
    const xy = posToXY(t.pos, 12);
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
    const pPos = posToXY(editorPawnPos, 40);
    pawnEl.style.left = `${pPos.x}px`;
    pawnEl.style.top = `${pPos.y}px`;
  }

  // Palette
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

  // Pawn palette item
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
  for (let p = 1; p <= 9; p++) {
    if (!usedPos.has(p)) {
      inputData[9] = [p, 0];
      break;
    }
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
  document.getElementById("level-label").textContent = "Custom Level";
  setMessage("Custom Level Start!", "info");
  document.getElementById("game-tiles").innerHTML = "";
  showScreen("screen-game");
  renderGameState();
}

// ---------------- Bootstrap ----------------

async function init() {
  const [mod, levelsResp] = await Promise.all([
    createTempleTrapModule(),
    fetch("levels.json").then((r) => r.json()),
  ]);

  wasmModule = mod;
  levels = levelsResp.levels;

  buildGameClickGrid();
  buildEditorGrid();
  renderEditor();

  document.getElementById("btn-play-campaign").addEventListener("click", () => {
    document.getElementById("game-tiles").innerHTML = "";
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

  document.getElementById("btn-hint").addEventListener("click", () => {
    if (!controller) return;
    stopAutoSolve();
    if (controller.isGoal()) {
      if (currentLevel > 0 && currentLevel < levels.length) {
        document.getElementById("game-tiles").innerHTML = "";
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
    }, 280);
  });

  document.getElementById("btn-reset").addEventListener("click", () => {
    document.getElementById("game-tiles").innerHTML = "";
    if (currentLevel > 0) {
      loadCampaignLevel(currentLevel);
    } else if (customLevelData) {
      replaceController(customLevelData.tiles, customLevelData.pawn);
      setMessage("Custom Level Reset.", "info");
      renderGameState();
    }
  });

  document.getElementById("btn-play-custom").addEventListener("click", launchCustomLevel);

  showScreen("screen-menu");
}

init().catch((err) => {
  console.error(err);
  document.querySelector("#screen-loading .subtitle").textContent =
    `Failed to initialize WebAssembly module: ${err.message}`;
});
