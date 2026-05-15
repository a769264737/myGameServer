#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_DIR="${ROOT_DIR}/run_pids"
LOG_DIR="${ROOT_DIR}/run_logs"

show_proc() {
  local name="$1"
  local file="$2"
  if [[ ! -f "${file}" ]]; then
    echo "[INFO] ${name}: pid file missing"
    return
  fi
  local pid
  pid="$(cat "${file}")"
  if kill -0 "${pid}" 2>/dev/null; then
    echo "[OK] ${name}: running pid=${pid}"
  else
    echo "[WARN] ${name}: not running (stale pid=${pid})"
  fi
}

echo "== process status =="
show_proc "mmo_server" "${PID_DIR}/mmo_server.pid"
show_proc "ws_gateway" "${PID_DIR}/ws_gateway.pid"

echo
echo "== listening ports (5000/5001) =="
ss -lntp '( sport = :5000 or sport = :5001 )' || true

echo
echo "== recent logs =="
if [[ -f "${LOG_DIR}/mmo_server.out.log" ]]; then
  echo "--- mmo_server.out.log (last 8 lines) ---"
  tail -n 8 "${LOG_DIR}/mmo_server.out.log"
else
  echo "[INFO] no mmo_server log yet"
fi

if [[ -f "${LOG_DIR}/ws_gateway.out.log" ]]; then
  echo "--- ws_gateway.out.log (last 8 lines) ---"
  tail -n 8 "${LOG_DIR}/ws_gateway.out.log"
else
  echo "[INFO] no ws_gateway log yet"
fi
