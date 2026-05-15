#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_DIR="${ROOT_DIR}/run_pids"

stop_one() {
  local name="$1"
  local file="$2"
  if [[ ! -f "${file}" ]]; then
    echo "[INFO] ${name} pid file not found"
    return
  fi
  local pid
  pid="$(cat "${file}")"
  if kill -0 "${pid}" 2>/dev/null; then
    kill "${pid}" || true
    echo "[OK] stopped ${name} pid=${pid}"
  else
    echo "[INFO] ${name} already stopped pid=${pid}"
  fi
  rm -f "${file}"
}

stop_one "ws_gateway" "${PID_DIR}/ws_gateway.pid"
stop_one "mmo_server" "${PID_DIR}/mmo_server.pid"
stop_one "http_server" "${PID_DIR}/http_8080.pid"

pkill -f "node ${ROOT_DIR}/web/ws_gateway/server.js" >/dev/null 2>&1 || true
pkill -f "python3 -m http.server 8080" >/dev/null 2>&1 || true
pkill -x mmo_server >/dev/null 2>&1 || true

if command -v systemctl >/dev/null 2>&1; then
  if systemctl is-active --quiet mongod; then
    systemctl stop mongod
    echo "[OK] stopped mongod"
  else
    echo "[INFO] mongod already stopped"
  fi
fi

echo
echo "== listening ports (5000/5001/8080/27017) =="
ss -lntp '( sport = :5000 or sport = :5001 or sport = :8080 or sport = :27017 )' || true
