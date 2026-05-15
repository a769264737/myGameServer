#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PID_DIR="${ROOT_DIR}/run_pids"

SERVER_PORT="${SERVER_PORT:-5000}"
WS_PORT="${WS_PORT:-5001}"
HTTP_PORT="${HTTP_PORT:-8080}"

mkdir -p "${PID_DIR}"

stop_pid_file() {
  local name="$1"
  local file="$2"
  if [[ ! -f "${file}" ]]; then
    return 0
  fi
  local pid
  pid="$(cat "${file}" 2>/dev/null || true)"
  if [[ -n "${pid}" ]] && kill -0 "${pid}" 2>/dev/null; then
    kill "${pid}" 2>/dev/null || true
    sleep 0.2
    kill -9 "${pid}" 2>/dev/null || true
    echo "[OK] stopped ${name} pid=${pid}"
  fi
  rm -f "${file}" || true
}

kill_pids_listening_port() {
  local port="$1"
  # Extract pid=xxxx from ss output for the listening socket on this port.
  # Note: ss output format is stable enough for the pid=... regex.
  local pids
  pids="$(ss -lntp "( sport = :${port} )" 2>/dev/null | awk -v port=":${port}" '$0 ~ port && match($0, /pid=([0-9]+)/, a) { print a[1] }' | sort -u)"
  if [[ -z "${pids}" ]]; then
    return 0
  fi
  for pid in ${pids}; do
    kill "${pid}" 2>/dev/null || true
  done
  sleep 0.2
  for pid in ${pids}; do
    kill -9 "${pid}" 2>/dev/null || true
  done
}

stop_pid_file "mmo_server" "${PID_DIR}/mmo_server.pid"
stop_pid_file "ws_gateway" "${PID_DIR}/ws_gateway.pid"
stop_pid_file "http_8080" "${PID_DIR}/http_8080.pid"

# Extra cleanup by listening ports (covers stale processes without pid files).
kill_pids_listening_port "${SERVER_PORT}"
kill_pids_listening_port "${WS_PORT}"
kill_pids_listening_port "${HTTP_PORT}"

echo "== remaining listeners =="
ss -lntp "( sport = :${SERVER_PORT} or sport = :${WS_PORT} or sport = :${HTTP_PORT} )" 2>/dev/null || true

