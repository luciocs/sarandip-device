#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Pairing contract test: firmware request/parse code (include/provision.h) against a LOCAL copy of the voice server
# (wrangler dev --local, stub providers, throwaway admin token). No network keys, no board, nothing printed that is secret.
#   SERVER_DIR=/path/to/sarandip-casa-server test/integration/pair_contract.sh
set -euo pipefail
FW=$(cd "$(dirname "$0")/../.." && pwd)
: "${SERVER_DIR:?set SERVER_DIR to the server checkout}"
PORT=${PORT:-8799}
W=$(mktemp -d)
cleanup() { [ -n "${DEV_PID:-}" ] && kill -- -"$DEV_PID" 2>/dev/null; sleep 1; rm -rf "$W"; }
trap cleanup EXIT
if curl -s -m 15 -m 2 -o /dev/null "http://127.0.0.1:$PORT/" 2>/dev/null; then echo "port $PORT busy"; exit 1; fi
umask 077
mkdir -p "$W/srv"; tar -C "$SERVER_DIR" --exclude=./node_modules --exclude=./.wrangler --exclude=./dist --exclude=./.dev.vars -cf - . | tar -C "$W/srv" -xf -
ln -s "$SERVER_DIR/node_modules" "$W/srv/node_modules"
ADMIN=$(head -c 32 /dev/urandom | base64 | tr -d '/+=' | head -c 40)
printf 'ADMIN_TOKEN=%s\nREPLY_SECRET=%s\n' "$ADMIN" "$(head -c 32 /dev/urandom | base64 | tr -d '/+=')" > "$W/srv/.dev.vars"
g++ -std=c++17 -Wall -Wextra -Werror -I"$FW/include" "$FW/test/integration/pair_probe.cpp" -o "$W/probe"
(cd "$W/srv" && exec setsid npx wrangler dev --local -c wrangler.example.toml --port "$PORT" \
   --var STT_PROVIDER:stub --var LLM_PROVIDER:stub --var TTS_PROVIDER:stub --var TZ:America/Sao_Paulo > "$W/dev.log" 2>&1) &
DEV_PID=$!; sleep 1; DEV_PID=$(ps -o pgid= -p $(pgrep -n -f "wrangler dev --local -c wrangler.example.toml --port $PORT" ) | tr -d ' ')
for i in $(seq 1 90); do curl -sf -m 2 "http://127.0.0.1:$PORT/health" >/dev/null && break; sleep 1; done
curl -sf -m 2 "http://127.0.0.1:$PORT/health" >/dev/null || { echo "server did not start"; tail -20 "$W/dev.log"; exit 1; }
B="http://127.0.0.1:$PORT"
pass=0; fail=0
check() { if [ "$1" = "$2" ]; then echo "PASS $3"; pass=$((pass+1)); else echo "FAIL $3 (got '$1', want '$2')"; fail=$((fail+1)); fi; }
code() { printf 'Authorization: Bearer %s\n' "$ADMIN" | curl -s -m 15 -H @- -X POST "$B/v1/admin/pairing-codes" -H 'content-type: application/json' -d '{"ttl_s":600}' \
          | python3 -c 'import json,sys; print(json.load(sys.stdin)["pairing_code"])'; }
pair() { # $1 code (as a person would type it), $2 device id -> status; body in $W/resp.json
  "$W/probe" request "$1" "$2" "0.1.0-dev" > "$W/req.json"
  curl -s -m 15 -o "$W/resp.json" -w '%{http_code}' -X POST "$B/v1/devices/pair" -H 'content-type: application/json' --data-binary @"$W/req.json"; }

C=$(code)
lower=$(echo "$C" | tr 'A-Z' 'a-z' | sed 's/-/ /')   # typed in lower case with a space instead of the dash
st=$(pair "$lower" "sc-a0b1c2d3e4f5")
strict=$("$W/probe" parse "$st" "$W/resp.json" || true)
check "$(echo "$strict" | cut -d' ' -f1)" "bad_response" "release build (https only) refuses the local http:// base"
out=$("$W/probe" parse "$st" "$W/resp.json" allow_http || true)   # = the sarandip-s3-dev-http env
check "$st" "200" "pair with a valid code (lower case, space)"
check "$(echo "$out" | cut -d' ' -f1)" "ok" "firmware parser (dev-http) accepts the 200 body"
echo "  $out"
check "$(echo "$out" | grep -o 'tz=[^ ]*')" "tz=America/Sao_Paulo" "tz from the server TZ"
"$W/probe" header "$W/resp.json" > "$W/auth.hdr"
check "$(curl -s -m 15 -o /dev/null -w '%{http_code}' -H @"$W/auth.hdr" "$B/bloco/config")" "200" "issued token works on GET /bloco/config (Wi-Fi-only verify path)"
check "$(curl -s -m 15 -o /dev/null -w '%{http_code}' -H @"$W/auth.hdr" "$B/v1/devices/status")" "200" "issued token works on GET /v1/devices/status"
st=$(pair "$C" "sc-a0b1c2d3e4f5"); out=$("$W/probe" parse "$st" "$W/resp.json" || true)
check "$st" "410" "same code again -> 410"; check "$(echo "$out" | cut -d' ' -f1)" "code_expired" "firmware maps 410 to code_expired"
st=$(pair "ZZZZ-ZZZZ" "sc-a0b1c2d3e4f5"); out=$("$W/probe" parse "$st" "$W/resp.json" || true)
check "$st" "404" "unknown code -> 404"; check "$(echo "$out" | cut -d' ' -f1)" "code_invalid" "firmware maps 404 to code_invalid"
C2=$(code); st=$(pair "$C2" "sc-a0b1c2d3e4f5")
check "$st" "200" "re-pair same device id"
check "$(curl -s -m 15 -o /dev/null -w '%{http_code}' -H @"$W/auth.hdr" "$B/bloco/config")" "401" "old token invalid after re-pair"
last=""
for i in $(seq 1 12); do last=$(pair "YYYY-YYYY" "sc-a0b1c2d3e4f5"); [ "$last" = "429" ] && break; done
out=$("$W/probe" parse "$last" "$W/resp.json" || true)
check "$last" "429" "rate limit reached -> 429"; check "$(echo "$out" | cut -d' ' -f1)" "rate_limited" "firmware maps 429 to rate_limited"
rm -f "$W/auth.hdr" "$W/resp.json"
echo "passed $pass, failed $fail"
[ "$fail" -eq 0 ]
