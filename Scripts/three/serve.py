"""Local server for the style sample: serves this folder, saves captured stills to shots/ and exported props to data/props/."""
import http.server
import os
import re

ROOT = os.path.dirname(os.path.abspath(__file__))
HEAD = (b'<!doctype html><html><head><meta charset="utf-8">'
        b'<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"></head><body style="margin:0">')


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def do_GET(self):
        # Published pages get this skeleton from the Artifact host; add it here so both look the same.
        if self.path.split("?")[0] in ("/", "/style_sample.html"):
            with open(os.path.join(ROOT, "style_sample.html"), "rb") as fh:
                body = HEAD + fh.read()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()

    def do_POST(self):
        # Stills go to shots/; props exported with ?export go to data/props/ for Scripts/ue/art_props.py.
        match = re.fullmatch(r"/(shots)/([\w.-]+\.png)", self.path) or re.fullmatch(r"/(props)/([\w.-]+\.json)", self.path)
        if not match:
            self.send_error(404)
            return
        folder = os.path.join(ROOT, "shots") if match.group(1) == "shots" else os.path.join(ROOT, "data", "props")
        os.makedirs(folder, exist_ok=True)
        data = self.rfile.read(int(self.headers["Content-Length"]))
        with open(os.path.join(folder, match.group(2)), "wb") as fh:
            fh.write(data)
        self.send_response(200)
        self.end_headers()


http.server.ThreadingHTTPServer(("127.0.0.1", 8765), Handler).serve_forever()
