#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_DIR="${ROOT_DIR}/run_pids"
LOG_DIR="${ROOT_DIR}/run_logs"

SERVER_BIN="${ROOT_DIR}/build/mmo_server"
GATEWAY_DIR="${ROOT_DIR}/web/ws_gateway"

SERVER_PORT="${SERVER_PORT:-5000}"
WS_PORT="${WS_PORT:-5001}"
HTTP_PORT="${HTTP_PORT:-8080}"
TCP_HOST="${TCP_HOST:-127.0.0.1}"
TCP_PORT="${TCP_PORT:-${SERVER_PORT}}"

START_MONGO="${START_MONGO:-1}"

mkdir -p "${PID_DIR}" "${LOG_DIR}"

if [[ ! -x "${SERVER_BIN}" ]]; then
  echo "[ERR] server binary not found: ${SERVER_BIN}"
  echo "Build first: cmake --build ${ROOT_DIR}/build -j4"
  exit 1
fi

if [[ ! -f "${GATEWAY_DIR}/server.js" ]]; then
  echo "[ERR] ws_gateway server.js not found: ${GATEWAY_DIR}/server.js"
  exit 1
fi

if [[ ! -d "${GATEWAY_DIR}/node_modules" ]]; then
  echo "[INFO] installing ws_gateway deps..."
  (cd "${GATEWAY_DIR}" && npm install)
fi

if [[ "${START_MONGO}" == "1" ]]; then
  if command -v systemctl >/dev/null 2>&1; then
    if systemctl is-active --quiet mongod; then
      echo "[INFO] mongod already running"
    else
      echo "[INFO] starting mongod"
      systemctl start mongod
    fi
  else
    echo "[WARN] systemctl not found; skip mongod startup"
  fi
fi

echo "[INFO] cleaning ports/processes first..."
"${ROOT_DIR}/scripts/clean_stop_stack.sh" || true

echo "[INFO] starting mmo_server on :${SERVER_PORT}"
nohup bash -c "tail -f /dev/null | exec \"${SERVER_BIN}\" \"${SERVER_PORT}\"" \
  > "${LOG_DIR}/mmo_server.out.log" 2>&1 &
echo $! > "${PID_DIR}/mmo_server.pid"

echo "[INFO] starting ws_gateway on :${WS_PORT} -> ${TCP_HOST}:${TCP_PORT}"
(
  cd "${GATEWAY_DIR}"
  nohup env WS_PORT="${WS_PORT}" TCP_HOST="${TCP_HOST}" TCP_PORT="${TCP_PORT}" node server.js \
    > "${LOG_DIR}/ws_gateway.out.log" 2>&1 &
  echo $! > "${PID_DIR}/ws_gateway.pid"
)

echo "[INFO] starting static http server on :${HTTP_PORT}"
(
  cd "${ROOT_DIR}"
  nohup python3 -m http.server "${HTTP_PORT}" \
    > "${LOG_DIR}/http_8080.out.log" 2>&1 &
  echo $! > "${PID_DIR}/http_8080.pid"
)

echo "[OK] clean stack started"
echo "mmo_server pid: $(cat "${PID_DIR}/mmo_server.pid" 2>/dev/null || true)"
echo "ws_gateway pid: $(cat "${PID_DIR}/ws_gateway.pid" 2>/dev/null || true)"
echo "http_server pid: $(cat "${PID_DIR}/http_8080.pid" 2>/dev/null || true)"
echo "web url: http://<ECS-public-ip>:${HTTP_PORT}/web/frame_sync_tester.html"
echo "ws url: ws://<ECS-public-ip>:${WS_PORT}"
echo
ss -lntp "( sport = :${SERVER_PORT} or sport = :${WS_PORT} or sport = :${HTTP_PORT} )" 2>/dev/null || true

