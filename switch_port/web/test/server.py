"""Local test server for the web builder (127.0.0.1 only).

    python server.py ROM PAYLOAD_ZIP ROM2 [--site=NAME] [--port=N]

The files are served from where they are (nothing is copied), by fixed names:
/rom.gba, /rom2.gba, /payload.zip, plus this folder's page and worker."""
import http.server
import shutil
import sys
from pathlib import Path

argv = [a for a in sys.argv if not a.startswith("--")]
site = next((a[7:] for a in sys.argv if a.startswith("--site=")), "site")
port = int(next((a[7:] for a in sys.argv if a.startswith("--port=")), 8765))
WEB = Path(__file__).resolve().parents[1]
SITE = WEB / site  # --site=site-nologo for the variant without logos
PAYLOAD = Path(argv[2])
JS = "text/javascript; charset=utf-8"
ROUTES = {"/": (SITE / "index.html", "text/html; charset=utf-8"),
          "/style.css": (SITE / "style.css", "text/css; charset=utf-8"),
          "/app.js": (SITE / "app.js", JS),
          "/i18n.js": (SITE / "i18n.js", JS),
          "/worker.js": (SITE / "worker.js", JS),
          "/logo.png": (SITE / "logo.png" if (SITE / "logo.png").is_file() else WEB.parent / "logo-NX2.png", "image/png"),
          "/favicon.png": (SITE / "favicon.png", "image/png"),
          "/favicon.svg": (SITE / "favicon.svg", "image/svg+xml"),
          "/Emerald3DS-WebPayload.zip": (PAYLOAD, "application/zip"),
          "/web-manifest.json": (PAYLOAD.with_name("web-manifest.json"), "application/json"),
          # for the automated test only, never on a real host
          "/rom.gba": (Path(argv[1]), "application/octet-stream"),
          "/rom2.gba": (Path(argv[3]), "application/octet-stream")}


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        route = ROUTES.get(self.path.split("?")[0])
        if route is None or not route[0].is_file():
            self.send_error(404)
            return
        path, kind = route
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(path.stat().st_size))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        with path.open("rb") as f:
            shutil.copyfileobj(f, self.wfile)


http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
