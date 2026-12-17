#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/web/public/models"
mkdir -p "${OUT_DIR}"

for name in tile_l_top tile_lane_top tile_stairs tile_l_bottom board_frame pawn; do
  echo "Generating ${name}.glb..."
  npx -y sculta-3d eval --scene --strict \
    --out "${OUT_DIR}/${name}.glb" \
    "${ROOT_DIR}/assets/sculta/${name}.sculta"
done

echo "All GLB assets generated in ${OUT_DIR}"
