#!/usr/bin/env bash
set -euo pipefail

DB_NAME="${DB_NAME:-game}"
COLLECTION="${COLLECTION:-users}"

SHELL_BIN=""
if command -v mongosh >/dev/null 2>&1; then
  SHELL_BIN="mongosh"
elif command -v mongo >/dev/null 2>&1; then
  SHELL_BIN="mongo"
else
  echo "[ERR] Mongo shell not found (need mongosh or mongo)."
  exit 1
fi

echo "== ${DB_NAME}.${COLLECTION} (with password) =="
"${SHELL_BIN}" --quiet --eval "db=db.getSiblingDB('${DB_NAME}'); db.getCollection('${COLLECTION}').find({}, {account:1, password:1, created_at:1}).forEach(doc=>printjson(doc))"

echo
echo "== total users =="
"${SHELL_BIN}" --quiet --eval "db=db.getSiblingDB('${DB_NAME}'); print(db.getCollection('${COLLECTION}').countDocuments({}))"
