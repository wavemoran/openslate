#!/usr/bin/env python3
"""Render the finished device for the website's home page.

device.html is a small path tracer that runs in headless Chrome. The shapes and
sizes follow case/openslate_case.scad (flex button); the screen is a picture
from tools/screenshots.sh. The result has a transparent background and shadow,
so one file works on light and dark pages. Needs Chrome and Pillow.

  tools/render/render.py [--screen PNG] [--out WEBP] [--width 1600] [--samples 400]
"""
import argparse
import http.server
import io
import os
import pathlib
import queue
import subprocess
import tempfile
import threading

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--screen", type=pathlib.Path, default=ROOT / "site/img/screens/counter-4p.png")
    ap.add_argument("--out", type=pathlib.Path, default=ROOT / "site/img/openslate-render.webp")
    ap.add_argument("--width", type=int, default=1600)
    ap.add_argument("--samples", type=int, default=400)
    args = ap.parse_args()
    height = args.width * 3 // 4

    screen = Image.open(args.screen).convert("RGB")
    buf = io.BytesIO()
    screen.resize((screen.width * 4, screen.height * 4), Image.Resampling.LANCZOS).save(buf, "PNG")
    files = {"/": ("text/html", (HERE / "device.html").read_bytes()), "/screen.png": ("image/png", buf.getvalue())}
    result = queue.Queue()

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            kind, body = files.get(self.path.split("?")[0], (None, b""))
            self.send_response(200 if kind else 404)
            self.send_header("Content-Type", kind or "text/plain")
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            body = self.rfile.read(int(self.headers["Content-Length"]))
            self.send_response(204)
            self.end_headers()
            result.put((self.path, body))

        def log_message(self, *_):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        url = f"http://127.0.0.1:{server.server_port}/?w={args.width}&h={height}&n={args.samples}"
        chrome = subprocess.Popen([CHROME, "--headless=new", f"--user-data-dir={profile}", "--no-first-run", "--use-angle=metal",
                                   "--remote-debugging-port=0", url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            path, body = result.get(timeout=300)
        except queue.Empty:
            raise SystemExit("no picture after 5 minutes")
        finally:
            chrome.terminate()
            chrome.wait(10)
    if path != "/done":
        raise SystemExit(body.decode())
    img = Image.open(io.BytesIO(body)).convert("RGBA")
    img = img.crop(img.getchannel("A").point(lambda a: 255 if a > 4 else 0).getbbox())
    img.save(args.out, quality=88, alpha_quality=90, method=6)
    print(f"{args.out}: {img.width} x {img.height}, {args.out.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
