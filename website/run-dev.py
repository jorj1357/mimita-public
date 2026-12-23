"""Start the website development server and optional SSH API tunnel."""

import argparse
import os
from pathlib import Path
import shutil
import signal
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
import webbrowser


ROOT = Path(__file__).resolve().parent


def require_tool(name):
    path = shutil.which(name)
    if not path:
        raise RuntimeError(f"{name} is missing. Install it and add it to PATH.")
    return path


def require_free_port(port):
    with socket.socket() as sock:
        try:
            sock.bind(("127.0.0.1", port))
        except OSError as exc:
            raise RuntimeError(f"Port {port} is already in use.") from exc


def stop_child(process):
    if process.poll() is not None:
        return
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    else:
        os.killpg(process.pid, signal.SIGTERM)
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        if os.name == "nt":
            process.kill()
        else:
            os.killpg(process.pid, signal.SIGKILL)
        process.wait()


def start_child(command):
    return subprocess.Popen(command, cwd=ROOT, start_new_session=os.name != "nt")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ssh-host", default=os.environ.get("MIMITA_SSH_HOST", "root@107.191.48.226"),
                        help="SSH destination or configured host alias")
    parser.add_argument("--port", type=int, default=5173)
    parser.add_argument("--no-tunnel", action="store_true", help="Use an API already available on port 3002")
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    children = []
    try:
        if not 1 <= args.port <= 65535 or args.port == 3002:
            raise RuntimeError("Choose a valid frontend port other than 3002.")
        require_tool("node")
        npm = require_tool("npm")
        ssh = None if args.no_tunnel else require_tool("ssh")
        require_free_port(args.port)
        if ssh:
            require_free_port(3002)
        if not (ROOT / "node_modules" / ".bin" / ("vite.cmd" if os.name == "nt" else "vite")).exists():
            print("Installing website dependencies...", flush=True)
            subprocess.run([npm, "ci"], cwd=ROOT, check=True)
        if ssh:
            print(f"Opening API tunnel to {args.ssh_host}...", flush=True)
            children.append(start_child([ssh, "-N", "-o", "ExitOnForwardFailure=yes",
                                         "-L", "127.0.0.1:3002:localhost:3002", args.ssh_host]))
        children.append(start_child([npm, "run", "dev", "--", "--host", "127.0.0.1",
                                     "--port", str(args.port), "--strictPort"]))
        url = f"http://127.0.0.1:{args.port}"
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            if any(child.poll() is not None for child in children):
                raise RuntimeError("A development process exited during startup. Check its output.")
            try:
                with urllib.request.urlopen(url, timeout=1):
                    break
            except (OSError, urllib.error.URLError):
                time.sleep(0.25)
        else:
            raise RuntimeError("Vite did not respond within 30 seconds.")
        print(f"Website ready at {url}. Press Ctrl+C to stop.", flush=True)
        if not args.no_browser:
            webbrowser.open(url)
        while all(child.poll() is None for child in children):
            time.sleep(0.5)
        raise RuntimeError("A development process exited. Check its output.")
    except KeyboardInterrupt:
        return 0
    except (RuntimeError, OSError, subprocess.CalledProcessError) as exc:
        print(f"Development startup failed: {exc}", file=sys.stderr)
        return 1
    finally:
        for child in reversed(children):
            stop_child(child)


if __name__ == "__main__":
    sys.exit(main())
