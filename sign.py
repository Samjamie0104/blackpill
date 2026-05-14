#!/usr/bin/env python3
"""
BlackPill HMAC-SHA256 signing utility.

All signing is done over the file's SHA-256 digest (32 bytes), so arbitrarily
large files can be verified by the device without streaming.

Subcommands
-----------
  keygen          Generate a new 32-byte signing key
  show-key        Print the key as hex
  fingerprint     Print the key fingerprint (SHA-256 of key, first 16 hex chars)
  sign            Sign a file offline (no device needed)
  verify          Verify a signature offline
  rotate          Destructively rotate the signing key (archives old, generates new)
  load-key        Send the key to the device via serial (destructive on device)
  lock-key        Lock the device key — disables setkey until device reset
  sign-device     Sign a file using the device
  verify-device   Verify a signature using the device

Signature file format (.sig)
----------------------------
JSON with keys: algorithm, file, sha256, hmac, key_id, signed_at[, signed_by]

key_id is the first 16 hex chars of SHA-256(key) — lets you audit which key
signed a file without exposing the key itself.
"""

import argparse
import hashlib
import hmac as _hmac
import json
import os
import secrets
import sys
import time

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------

KEY_FILE = "signing.key"
KEY_LEN  = 32   # bytes — must match _sign_key[32] on device


# ---------------------------------------------------------------------------
# Key helpers
# ---------------------------------------------------------------------------

def _load_key(path: str) -> bytes:
    try:
        with open(path, "rb") as f:
            key = f.read()
    except FileNotFoundError:
        sys.exit(f"ERROR: key file not found: {path}")
    if len(key) != KEY_LEN:
        sys.exit(f"ERROR: key must be {KEY_LEN} bytes, got {len(key)}")
    return key


def _key_fingerprint(key: bytes) -> str:
    """First 16 hex chars of SHA-256(key) — identifies the key without exposing it."""
    return hashlib.sha256(key).hexdigest()[:16]


def cmd_keygen(args):
    path = args.output or KEY_FILE
    key  = secrets.token_bytes(KEY_LEN)
    with open(path, "wb") as f:
        f.write(key)
    print(f"key (hex)   : {key.hex()}")
    print(f"fingerprint : {_key_fingerprint(key)}")
    print(f"saved       : {path}")


def cmd_show_key(args):
    key = _load_key(args.key)
    print(f"key (hex)   : {key.hex()}")
    print(f"fingerprint : {_key_fingerprint(key)}")


def cmd_fingerprint(args):
    key = _load_key(args.key)
    print(_key_fingerprint(key))


def cmd_rotate(args):
    """Archive old key, generate new key, optionally load to device (destructive)."""
    old_path = args.key
    new_path = args.output or old_path

    # Archive existing key before overwriting
    if os.path.exists(old_path):
        ts       = time.strftime("%Y%m%d_%H%M%S", time.gmtime())
        arc_path = f"{old_path}.{ts}"
        with open(old_path, "rb") as f:
            old_key = f.read()
        with open(arc_path, "wb") as f:
            f.write(old_key)
        print(f"archived    : {old_path} → {arc_path}  [{_key_fingerprint(old_key)}]")
    else:
        print("(no existing key to archive)")

    new_key = secrets.token_bytes(KEY_LEN)
    with open(new_path, "wb") as f:
        f.write(new_key)
    print(f"new key     : {new_key.hex()}")
    print(f"fingerprint : {_key_fingerprint(new_key)}")
    print(f"saved       : {new_path}")

    if args.port:
        s    = _open_port(args.port)
        resp = _send(s, f"setkey {new_key.hex()}")
        if resp != "ok":
            sys.exit(f"ERROR: device setkey failed — '{resp}'")
        print(f"loaded onto : {args.port}  (old key destroyed on device)")


# ---------------------------------------------------------------------------
# Crypto helpers (mirror the device's HMAC-SHA256 implementation)
# ---------------------------------------------------------------------------

def _file_sha256(path: str) -> bytes:
    """SHA-256 of an entire file, streamed in 64 KiB chunks."""
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.digest()


def _hmac_sha256(key: bytes, data: bytes) -> str:
    """HMAC-SHA256, returned as lowercase hex."""
    return _hmac.new(key, data, hashlib.sha256).hexdigest()


def _make_sig(filename: str, digest: bytes, mac: str, key: bytes,
              signed_by: str = "offline") -> dict:
    return {
        "algorithm":  "HMAC-SHA256",
        "file":       os.path.basename(filename),
        "sha256":     digest.hex(),
        "hmac":       mac,
        "key_id":     _key_fingerprint(key),
        "signed_at":  time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "signed_by":  signed_by,
    }


def _write_sig(sig: dict, path: str):
    with open(path, "w") as f:
        json.dump(sig, f, indent=2)
    print(f"sha256      : {sig['sha256']}")
    print(f"hmac        : {sig['hmac']}")
    print(f"key_id      : {sig['key_id']}")
    print(f"sig         : {path}")


def _read_sig(path: str) -> dict:
    try:
        with open(path, "r") as f:
            return json.load(f)
    except FileNotFoundError:
        sys.exit(f"ERROR: signature file not found: {path}")
    except json.JSONDecodeError as e:
        sys.exit(f"ERROR: bad signature file: {e}")


# ---------------------------------------------------------------------------
# Offline sign / verify
# ---------------------------------------------------------------------------

def cmd_sign(args):
    key    = _load_key(args.key)
    digest = _file_sha256(args.file)
    mac    = _hmac_sha256(key, digest)
    out    = args.output or args.file + ".sig"
    _write_sig(_make_sig(args.file, digest, mac, key), out)


def cmd_verify(args):
    key    = _load_key(args.key)
    sig    = _read_sig(args.sigfile)
    digest = _file_sha256(args.file)

    if digest.hex() != sig.get("sha256", ""):
        sys.exit("FAIL: file hash mismatch (file may be corrupted or wrong file)")

    # Warn if the sig was made with a different key
    sig_kid = sig.get("key_id", "")
    cur_kid = _key_fingerprint(key)
    if sig_kid and sig_kid != cur_kid:
        print(f"WARNING: key_id mismatch — sig={sig_kid}, current key={cur_kid}",
              file=sys.stderr)

    computed = _hmac_sha256(key, digest)
    if _hmac.compare_digest(computed, sig["hmac"]):
        print("ok")
    else:
        sys.exit("fail")


# ---------------------------------------------------------------------------
# Device interaction
# ---------------------------------------------------------------------------

def _require_serial():
    try:
        import serial
        return serial
    except ImportError:
        sys.exit("ERROR: pyserial not installed — run: pip install pyserial")


def _open_port(port: str, baud: int = 115200, timeout: float = 3.0):
    serial = _require_serial()
    try:
        s = serial.Serial(port, baud, timeout=timeout)
    except Exception as e:
        sys.exit(f"ERROR: cannot open {port}: {e}")
    time.sleep(0.15)
    s.reset_input_buffer()
    return s


def _send(s, cmd: str) -> str:
    s.write((cmd + "\n").encode())
    line = s.readline()
    if not line:
        sys.exit("ERROR: device timed out (no response)")
    return line.decode(errors="replace").strip()


def cmd_load_key(args):
    key  = _load_key(args.key)
    s    = _open_port(args.port)
    resp = _send(s, f"setkey {key.hex()}")
    if resp == "ERR: locked":
        sys.exit("ERROR: device key is locked — reset the device first")
    if resp != "ok":
        sys.exit(f"ERROR: device replied '{resp}'")
    print(f"key loaded  : {args.port}  [{_key_fingerprint(key)}]  (old key destroyed)")


def cmd_lock_key(args):
    """Send 'lockkey' to device — disables setkey/clearkey until reset."""
    s    = _open_port(args.port)
    resp = _send(s, "lockkey")
    if resp != "ok":
        sys.exit(f"ERROR: device replied '{resp}'")
    print(f"key locked  : {args.port}  (setkey disabled until device reset)")


def cmd_sign_device(args):
    key    = _load_key(args.key)
    digest = _file_sha256(args.file)
    s      = _open_port(args.port)

    resp = _send(s, f"setkey {key.hex()}")
    if resp == "ERR: locked":
        sys.exit("ERROR: device key is locked — reset the device first")
    if resp != "ok":
        sys.exit(f"ERROR: setkey failed — '{resp}'")

    resp = _send(s, f"sign {digest.hex()}")
    if len(resp) != 64 or not all(c in "0123456789abcdef" for c in resp):
        sys.exit(f"ERROR: unexpected sign response — '{resp}'")

    out = args.output or args.file + ".sig"
    _write_sig(_make_sig(args.file, digest, resp, key, signed_by=args.port), out)


def cmd_verify_device(args):
    key    = _load_key(args.key)
    sig    = _read_sig(args.sigfile)
    digest = _file_sha256(args.file)

    if digest.hex() != sig.get("sha256", ""):
        sys.exit("FAIL: file hash mismatch")

    sig_kid = sig.get("key_id", "")
    cur_kid = _key_fingerprint(key)
    if sig_kid and sig_kid != cur_kid:
        print(f"WARNING: key_id mismatch — sig={sig_kid}, current key={cur_kid}",
              file=sys.stderr)

    s    = _open_port(args.port)
    resp = _send(s, f"setkey {key.hex()}")
    if resp == "ERR: locked":
        sys.exit("ERROR: device key is locked — reset the device first")
    if resp != "ok":
        sys.exit(f"ERROR: setkey failed — '{resp}'")

    resp = _send(s, f"verify {sig['hmac']} {digest.hex()}")
    if resp == "ok":
        print("ok")
    elif resp == "fail":
        sys.exit("fail")
    else:
        sys.exit(f"ERROR: unexpected verify response — '{resp}'")


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main():
    p = argparse.ArgumentParser(
        prog="sign",
        description="BlackPill HMAC-SHA256 signing utility",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    sub = p.add_subparsers(dest="cmd", required=True, metavar="subcommand")

    # keygen
    sp = sub.add_parser("keygen", help="Generate a 32-byte signing key")
    sp.add_argument("-o", "--output", metavar="FILE",
                    help=f"Output path (default: {KEY_FILE})")
    sp.set_defaults(func=cmd_keygen)

    # show-key
    sp = sub.add_parser("show-key", help="Print key as hex + fingerprint")
    sp.add_argument("-k", "--key", metavar="FILE", default=KEY_FILE,
                    help=f"Key file (default: {KEY_FILE})")
    sp.set_defaults(func=cmd_show_key)

    # fingerprint
    sp = sub.add_parser("fingerprint",
                        help="Print key fingerprint only (safe to share)")
    sp.add_argument("-k", "--key", metavar="FILE", default=KEY_FILE)
    sp.set_defaults(func=cmd_fingerprint)

    # rotate
    sp = sub.add_parser("rotate",
                        help="Archive old key, generate new key (destructive rotation)")
    sp.add_argument("-k", "--key",    metavar="FILE", default=KEY_FILE,
                    help=f"Key file to rotate (default: {KEY_FILE})")
    sp.add_argument("-o", "--output", metavar="FILE",
                    help="Write new key here (default: same as --key)")
    sp.add_argument("-p", "--port",   metavar="PORT",
                    help="Load new key onto device immediately after rotation")
    sp.set_defaults(func=cmd_rotate)

    # sign (offline)
    sp = sub.add_parser("sign", help="Sign a file offline")
    sp.add_argument("file",  help="File to sign")
    sp.add_argument("-k", "--key",    metavar="FILE", default=KEY_FILE)
    sp.add_argument("-o", "--output", metavar="FILE",
                    help="Signature output path (default: <file>.sig)")
    sp.set_defaults(func=cmd_sign)

    # verify (offline)
    sp = sub.add_parser("verify", help="Verify a file signature offline")
    sp.add_argument("file",    help="File to verify")
    sp.add_argument("sigfile", help="Signature file (.sig)")
    sp.add_argument("-k", "--key", metavar="FILE", default=KEY_FILE)
    sp.set_defaults(func=cmd_verify)

    # load-key
    sp = sub.add_parser("load-key",
                        help="Send key to device via serial (destroys old key on device)")
    sp.add_argument("port", help="Serial port (e.g. /dev/ttyACM0 or COM3)")
    sp.add_argument("-k", "--key", metavar="FILE", default=KEY_FILE)
    sp.set_defaults(func=cmd_load_key)

    # lock-key
    sp = sub.add_parser("lock-key",
                        help="Lock device key — disables setkey until device reset")
    sp.add_argument("port", help="Serial port")
    sp.set_defaults(func=cmd_lock_key)

    # sign-device
    sp = sub.add_parser("sign-device",
                        help="Sign a file using the device (device holds the key)")
    sp.add_argument("port")
    sp.add_argument("file")
    sp.add_argument("-k", "--key",    metavar="FILE", default=KEY_FILE)
    sp.add_argument("-o", "--output", metavar="FILE")
    sp.set_defaults(func=cmd_sign_device)

    # verify-device
    sp = sub.add_parser("verify-device",
                        help="Verify a signature using the device")
    sp.add_argument("port")
    sp.add_argument("file")
    sp.add_argument("sigfile")
    sp.add_argument("-k", "--key", metavar="FILE", default=KEY_FILE)
    sp.set_defaults(func=cmd_verify_device)

    args = p.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
