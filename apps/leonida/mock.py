"""A stand-in for the menu's HTTP API, for tests without a console."""
import json
from http.server import BaseHTTPRequestHandler, HTTPServer
rows = [{"id": "god_mode", "kind": "toggle", "label": "God mode", "value": False},
        {"id": "speed", "kind": "number", "label": "Speed", "value": 3, "step": 1}]

class H(BaseHTTPRequestHandler):
    def send(self, data):
        self.send_response(200); self.end_headers(); self.wfile.write(json.dumps(data).encode())
    def do_GET(self):
        root = [{"id": "self_menu", "kind": "page", "label": "Self Menu", "path": "self_menu"}]
        self.send({"rows": rows if "self_menu" in self.path else root})
    def do_POST(self):
        q = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        row = next(r for r in rows if r["id"] == q["row"])
        row["value"] = q.get("value", row["value"])
        self.send({"ok": True, "message": "", "row": row})
    def log_message(self, *a): pass

HTTPServer(("127.0.0.1", 8114), H).serve_forever()
