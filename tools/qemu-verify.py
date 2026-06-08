#!/usr/bin/env python3
"""Run QEMU and verify CSMOS boot through serial/QMP automation."""

from __future__ import annotations

import argparse
import json
import os
import selectors
import shutil
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("bios", "uefi"), required=True)
    parser.add_argument("--image", required=True)
    parser.add_argument("--expect", default="csmos> ")
    parser.add_argument("--send")
    parser.add_argument("--expect-after-send")
    parser.add_argument("--qmp-key-script", choices=("help",))
    parser.add_argument("--timeout", type=float, default=30.0)
    parser.add_argument("--qemu", default=os.environ.get("QEMU", "qemu-system-x86_64"))
    parser.add_argument("--ovmf-code", default=os.environ.get("OVMF_CODE"))
    parser.add_argument("--ovmf-vars", default=os.environ.get("OVMF_VARS"))
    parser.add_argument("--memory", default="128M")
    return parser.parse_args()


def wait_for_socket(path: Path, deadline: float) -> socket.socket:
    last_error: OSError | None = None
    while time.monotonic() < deadline:
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            sock.connect(str(path))
            sock.setblocking(False)
            return sock
        except OSError as exc:
            last_error = exc
            sock.close()
            time.sleep(0.05)
    raise RuntimeError(f"timed out waiting for socket {path}: {last_error}")


def read_until(sock: socket.socket, needle: bytes, deadline: float, log: bytearray) -> None:
    selector = selectors.DefaultSelector()
    selector.register(sock, selectors.EVENT_READ)
    try:
        while time.monotonic() < deadline:
            for key, _ in selector.select(timeout=0.1):
                chunk = key.fileobj.recv(4096)
                if not chunk:
                    raise RuntimeError("serial socket closed before expected output")
                log.extend(chunk)
                if needle in log:
                    return
        tail = bytes(log[-2048:]).decode("utf-8", errors="replace")
        raise RuntimeError(f"timed out waiting for {needle!r}; serial tail:\n{tail}")
    finally:
        selector.unregister(sock)


def qmp_recv(qmp: socket.socket, deadline: float) -> dict:
    data = bytearray()
    while time.monotonic() < deadline:
        try:
            chunk = qmp.recv(4096)
        except BlockingIOError:
            time.sleep(0.05)
            continue
        if not chunk:
            raise RuntimeError("QMP socket closed")
        data.extend(chunk)
        if b"\r\n" in data or b"\n" in data:
            line, _, rest = data.partition(b"\n")
            del rest
            return json.loads(line.decode("utf-8"))
    raise RuntimeError("timed out waiting for QMP response")


def qmp_send(qmp: socket.socket, command: dict) -> None:
    payload = json.dumps(command, separators=(",", ":")).encode("utf-8") + b"\r\n"
    qmp.sendall(payload)


def qmp_command(qmp: socket.socket, command: dict, deadline: float) -> dict:
    qmp_send(qmp, command)
    while True:
        response = qmp_recv(qmp, deadline)
        if "event" in response:
            continue
        return response


def qmp_key(qmp: socket.socket, qcode: str, deadline: float) -> None:
    events = [
        {"type": "key", "data": {"down": True, "key": {"type": "qcode", "data": qcode}}},
        {"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": qcode}}},
    ]
    response = qmp_command(qmp, {"execute": "input-send-event", "arguments": {"events": events}}, deadline)
    if "error" in response:
        raise RuntimeError(f"QMP key injection failed for {qcode}: {response}")


def run_qmp_key_script(qmp_path: Path, script: str, deadline: float) -> None:
    qmp = wait_for_socket(qmp_path, deadline)
    try:
        qmp_recv(qmp, deadline)
        response = qmp_command(qmp, {"execute": "qmp_capabilities"}, deadline)
        if "error" in response:
            raise RuntimeError(f"QMP capabilities failed: {response}")
        if script == "help":
            for qcode in ("h", "e", "l", "p", "ret"):
                qmp_key(qmp, qcode, deadline)
                time.sleep(0.03)
    finally:
        qmp.close()


def build_qemu_command(args: argparse.Namespace, serial_path: Path, qmp_path: Path) -> list[str]:
    cmd = [
        args.qemu,
        "-no-reboot",
        "-no-shutdown",
        "-display",
        "none",
        "-monitor",
        "none",
        "-m",
        args.memory,
        "-chardev",
        f"socket,id=serial0,path={serial_path},server=on,wait=off",
        "-serial",
        "chardev:serial0",
        "-qmp",
        f"unix:{qmp_path},server=on,wait=off",
    ]

    if args.mode == "bios":
        cmd += ["-drive", f"format=raw,file={args.image}"]
    else:
        if not args.ovmf_code:
            raise RuntimeError("--ovmf-code or OVMF_CODE is required for UEFI mode")
        cmd += ["-drive", f"if=pflash,format=raw,readonly=on,file={args.ovmf_code}"]
        if args.ovmf_vars:
            cmd += ["-drive", f"if=pflash,format=raw,file={args.ovmf_vars}"]
        cmd += ["-drive", f"format=raw,file={args.image}"]
    return cmd


def terminate(proc: subprocess.Popen[bytes]) -> None:
    if proc.poll() is not None:
        return
    proc.terminate()
    try:
        proc.wait(timeout=2)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=2)


def main() -> int:
    args = parse_args()
    if not shutil.which(args.qemu):
        print(f"{args.qemu} not found. Run 'make install-deps' first.", file=sys.stderr)
        return 1
    image = Path(args.image)
    if not image.is_file():
        print(f"image not found: {image}", file=sys.stderr)
        return 1

    build_dir = Path("build")
    build_dir.mkdir(exist_ok=True)
    serial_path = build_dir / "qemu-serial.sock"
    qmp_path = build_dir / "qemu-qmp.sock"
    serial_log_path = build_dir / "qemu-serial.log"
    for path in (serial_path, qmp_path):
        try:
            path.unlink()
        except FileNotFoundError:
            pass

    deadline = time.monotonic() + args.timeout
    log = bytearray()
    proc: subprocess.Popen[bytes] | None = None
    try:
        cmd = build_qemu_command(args, serial_path, qmp_path)
        proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        serial = wait_for_socket(serial_path, deadline)
        try:
            read_until(serial, args.expect.encode("utf-8"), deadline, log)
            if args.send:
                serial.sendall(args.send.encode("utf-8").decode("unicode_escape").encode("utf-8"))
            if args.qmp_key_script:
                run_qmp_key_script(qmp_path, args.qmp_key_script, deadline)
            if args.expect_after_send:
                read_until(serial, args.expect_after_send.encode("utf-8"), deadline, log)
        finally:
            serial.close()
        serial_log_path.write_bytes(log)
        return 0
    except Exception as exc:
        if log:
            serial_log_path.write_bytes(log)
        if proc is not None:
            terminate(proc)
        stderr = b""
        if proc is not None and proc.stderr is not None:
            try:
                stderr = proc.stderr.read(4096)
            except Exception:
                stderr = b""
        print(f"qemu verify failed: {exc}", file=sys.stderr)
        if stderr:
            print(stderr.decode("utf-8", errors="replace"), file=sys.stderr)
        return 1
    finally:
        if proc is not None:
            terminate(proc)
        for path in (serial_path, qmp_path):
            try:
                path.unlink()
            except FileNotFoundError:
                pass


if __name__ == "__main__":
    raise SystemExit(main())
