#!/usr/bin/env bash
# BlackPill build-and-sign pipeline.
# Usage: ./sign.sh [options]
#
# Default steps:
#   1. make  (build firmware)
#   2. sign  (HMAC-SHA256 .sig)
#   3. flash (if --flash given)
#
# Options:
#   -b, --bin      FILE     Firmware binary (default: blackpill.bin)
#   -k, --key      FILE     Signing key (default: signing.key)
#   -o, --out      FILE     Signature output (default: <bin>.sig)
#   -p, --port     PORT     Serial port for device operations
#       --flasher  dfu|stlink  Flash method (default: dfu)
#       --keygen              Generate a new signing key and exit
#       --rotate              Archive old key, generate new (destructive rotation)
#       --load-key            Send key to device and exit
#       --lock-key            Lock device key (disables setkey until reset) and exit
#       --no-build            Skip make, just sign [+ flash]
#       --flash               Flash firmware after signing (requires device in DFU/SWD)
#       --verify              Verify an existing .sig file and exit
#       --device              Sign/verify using the device
#   -h, --help               Show this help

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SIGN_PY="$SCRIPT_DIR/sign.py"

FLASH_ADDR="0x08000000"

BIN="$SCRIPT_DIR/blackpill.bin"
KEY="$SCRIPT_DIR/signing.key"
OUT=""
PORT=""
FLASHER="dfu"
NO_BUILD=0
DO_KEYGEN=0
DO_ROTATE=0
DO_LOAD_KEY=0
DO_LOCK_KEY=0
DO_VERIFY=0
DO_DEVICE=0
DO_FLASH=0

# ---- arg parse ----
while [[ $# -gt 0 ]]; do
    case "$1" in
        -b|--bin)      BIN="$2";     shift 2 ;;
        -k|--key)      KEY="$2";     shift 2 ;;
        -o|--out)      OUT="$2";     shift 2 ;;
        -p|--port)     PORT="$2";    shift 2 ;;
        --flasher)     FLASHER="$2"; shift 2 ;;
        --keygen)      DO_KEYGEN=1;   shift ;;
        --rotate)      DO_ROTATE=1;   shift ;;
        --load-key)    DO_LOAD_KEY=1; shift ;;
        --lock-key)    DO_LOCK_KEY=1; shift ;;
        --no-build)    NO_BUILD=1;    shift ;;
        --flash)       DO_FLASH=1;    shift ;;
        --verify)      DO_VERIFY=1;   shift ;;
        --device)      DO_DEVICE=1;   shift ;;
        -h|--help)
            sed -n '2,/^$/p' "$0" | sed 's/^# \?//'
            exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 1 ;;
    esac
done

# ---- helpers ----
die()       { echo "ERROR: $*" >&2; exit 1; }
need_port() { [[ -n "$PORT" ]] || die "--port required for device operations"; }

python3 "$SIGN_PY" --help >/dev/null 2>&1 || die "sign.py not found: $SIGN_PY"

do_flash() {
    local bin="$1"
    echo "==> Flashing $bin via $FLASHER ..."
    case "$FLASHER" in
        dfu)
            command -v dfu-util >/dev/null 2>&1 || die "dfu-util not found (apt install dfu-util)"
            # :leave resets the device into application mode after flash
            dfu-util -a 0 -s "${FLASH_ADDR}:leave" -D "$bin"
            ;;
        stlink)
            command -v st-flash >/dev/null 2>&1 || die "st-flash not found (apt install stlink-tools)"
            st-flash write "$bin" "$FLASH_ADDR"
            ;;
        *)
            die "unknown flasher '$FLASHER' — use dfu or stlink"
            ;;
    esac
    echo "==> Flash OK"
}

# ---- keygen ----
if [[ $DO_KEYGEN -eq 1 ]]; then
    python3 "$SIGN_PY" keygen -o "$KEY"
    exit 0
fi

# ---- rotate (destructive key rotation) ----
if [[ $DO_ROTATE -eq 1 ]]; then
    ROTATE_ARGS=("rotate" "-k" "$KEY")
    [[ -n "$PORT" ]] && ROTATE_ARGS+=("-p" "$PORT")
    python3 "$SIGN_PY" "${ROTATE_ARGS[@]}"
    exit 0
fi

# ---- load-key ----
if [[ $DO_LOAD_KEY -eq 1 ]]; then
    need_port
    python3 "$SIGN_PY" load-key "$PORT" -k "$KEY"
    exit 0
fi

# ---- lock-key ----
if [[ $DO_LOCK_KEY -eq 1 ]]; then
    need_port
    python3 "$SIGN_PY" lock-key "$PORT"
    exit 0
fi

# ---- verify only ----
if [[ $DO_VERIFY -eq 1 ]]; then
    SIG="${OUT:-${BIN}.sig}"
    [[ -f "$SIG" ]] || die "signature file not found: $SIG"
    if [[ $DO_DEVICE -eq 1 ]]; then
        need_port
        python3 "$SIGN_PY" verify-device "$PORT" "$BIN" "$SIG" -k "$KEY"
    else
        python3 "$SIGN_PY" verify "$BIN" "$SIG" -k "$KEY"
    fi
    exit 0
fi

# ---- build ----
if [[ $NO_BUILD -eq 0 ]]; then
    echo "==> Building firmware..."
    make -C "$SCRIPT_DIR" 2>&1
    echo "==> Build OK"
fi

[[ -f "$BIN" ]] || die "firmware binary not found: $BIN"

# ---- sign ----
echo "==> Signing $BIN ..."
if [[ $DO_DEVICE -eq 1 ]]; then
    need_port
    SIGN_ARGS=("sign-device" "$PORT" "$BIN" "-k" "$KEY")
    [[ -n "$OUT" ]] && SIGN_ARGS+=("-o" "$OUT")
    python3 "$SIGN_PY" "${SIGN_ARGS[@]}"
else
    SIGN_ARGS=("sign" "$BIN" "-k" "$KEY")
    [[ -n "$OUT" ]] && SIGN_ARGS+=("-o" "$OUT")
    python3 "$SIGN_PY" "${SIGN_ARGS[@]}"
fi

# ---- flash (only after a clean sign) ----
if [[ $DO_FLASH -eq 1 ]]; then
    do_flash "$BIN"
fi

echo "==> Done"
