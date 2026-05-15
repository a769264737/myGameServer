#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LOG_DIR="${ROOT_DIR}/run_logs"
PID_DIR="${ROOT_DIR}/run_pids"

SERVER_BIN="${ROOT_DIR}/build/mmo_server"
GATEWAY_DIR="${ROOT_DIR}/web/ws_gateway"

SERVER_PORT="${SERVER_PORT:-5000}"
WS_PORT="${WS_PORT:-5001}"
HTTP_PORT="${HTTP_PORT:-8080}"
TCP_HOST="${TCP_HOST:-127.0.0.1}"
TCP_PORT="${TCP_PORT:-${SERVER_PORT}}"

mkdir -p "${LOG_DIR}" "${PID_DIR}"

if [[ ! -x "${SERVER_BIN}" ]]; then
  echo "[ERR] server binary not found: ${SERVER_BIN}"
  echo "Please build first: cmake --build ${ROOT_DIR}/build -j4"
  exit 1
fi

if [[ ! -f "${GATEWAY_DIR}/package.json" ]]; then
  echo "[ERR] gateway package.json missing: ${GATEWAY_DIR}/package.json"
  exit 1
fi

if ! command -v node >/dev/null 2>&1; then
  echo "[ERR] node is required but not found"
  exit 1
fi

if [[ ! -d "${GATEWAY_DIR}/node_modules" ]]; then
  echo "[INFO] installing gateway deps..."
  (cd "${GATEWAY_DIR}" && npm install)
fi

# Start MongoDB first (login system depends on it)
if command -v systemctl >/dev/null 2>&1; then
  if systemctl is-active --quiet mongod; then
    echo "[WARN] mongod already running"
  else
    echo "[INFO] starting mongod"
    systemctl start mongod
  fi
else
  echo "[WARN] systemctl not found, skip mongod startup"
fi

if [[ -f "${PID_DIR}/mmo_server.pid" ]] && kill -0 "$(cat "${PID_DIR}/mmo_server.pid")" 2>/dev/null; then
  echo "[WARN] mmo_server already running (pid=$(cat "${PID_DIR}/mmo_server.pid"))"
else
  echo "[INFO] starting mmo_server on :${SERVER_PORT}"
  nohup bash -c "tail -f /dev/null | exec \"${SERVER_BIN}\" \"${SERVER_PORT}\"" \
    > "${LOG_DIR}/mmo_server.out.log" 2>&1 &
  echo $! > "${PID_DIR}/mmo_server.pid"
fi

if [[ -f "${PID_DIR}/ws_gateway.pid" ]] && kill -0 "$(cat "${PID_DIR}/ws_gateway.pid")" 2>/dev/null; then
  echo "[WARN] ws_gateway already running (pid=$(cat "${PID_DIR}/ws_gateway.pid"))"
else
  echo "[INFO] starting ws_gateway on :${WS_PORT} -> ${TCP_HOST}:${TCP_PORT}"
  (
    cd "${GATEWAY_DIR}"
    nohup env WS_PORT="${WS_PORT}" TCP_HOST="${TCP_HOST}" TCP_PORT="${TCP_PORT}" node server.js \
      > "${LOG_DIR}/ws_gateway.out.log" 2>&1 &
    echo $! > "${PID_DIR}/ws_gateway.pid"
  )
fi

if [[ -f "${PID_DIR}/http_8080.pid" ]] && kill -0 "$(cat "${PID_DIR}/http_8080.pid")" 2>/dev/null; then
  echo "[WARN] web http server already running (pid=$(cat "${PID_DIR}/http_8080.pid"))"
else
  echo "[INFO] starting static web server on :${HTTP_PORT}"
  nohup python3 -m http.server "${HTTP_PORT}" -d "${ROOT_DIR}" > "${LOG_DIR}/http_8080.out.log" 2>&1 &
  echo $! > "${PID_DIR}/http_8080.pid"
fi

echo "[OK] started"
echo "mmo_server pid: $(cat "${PID_DIR}/mmo_server.pid")"
echo "ws_gateway pid: $(cat "${PID_DIR}/ws_gateway.pid")"
echo "http_server pid: $(cat "${PID_DIR}/http_8080.pid")"
echo "web url: http://<ECS-public-ip>:${HTTP_PORT}/web/frame_sync_tester.html"
echo "ws url: ws://<ECS-public-ip>:${WS_PORT}"
echo "logs:"
echo "  ${LOG_DIR}/mmo_server.out.log"
echo "  ${LOG_DIR}/ws_gateway.out.log"
echo "  ${LOG_DIR}/http_8080.out.log"
