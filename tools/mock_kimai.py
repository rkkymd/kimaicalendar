#!/usr/bin/env python3
"""Dev-only mock of the Kimai REST API (127.0.0.1 only). Not for production use.
Auth: X-AUTH-USER=u / X-AUTH-TOKEN=s, or Bearer s. PATCH is accepted and kept in memory."""
import http.server, json, datetime as dt, urllib.parse, re, os

TZ = dt.timezone(dt.timedelta(hours=9))
today = dt.datetime.now(TZ).replace(hour=0, minute=0, second=0, microsecond=0)
monday = today - dt.timedelta(days=today.weekday())
PROJ = [(1, "Website", "Acme", "#3b82f6"), (2, "Mobile App", "Globex", "#10b981"),
        (3, "Internal", "Own Co.", None)]
ACT = [(1, "Development"), (2, "Meeting"), (3, "Review"), (4, "Support")]

def mk(i, day, h, m, dur_min, p, a, desc="", running=False):
    b = monday + dt.timedelta(days=day, hours=h, minutes=m)
    e = None if running else b + dt.timedelta(minutes=dur_min)
    pr = PROJ[p]
    return {"id": i, "begin": b.strftime("%Y-%m-%dT%H:%M:%S%z"),
            "end": e.strftime("%Y-%m-%dT%H:%M:%S%z") if e else None,
            "description": desc, "activity": {"id": ACT[a][0], "name": ACT[a][1]},
            "project": {"id": pr[0], "name": pr[1], "color": pr[3], "customer": {"id": pr[0], "name": pr[2]}}}

DATA = [mk(1, 0, 9, 0, 120, 0, 0, "API work"), mk(2, 0, 10, 0, 60, 1, 1, "Overlaps #1"),
        mk(3, 0, 10, 30, 90, 2, 3), mk(4, 1, 13, 0, 180, 1, 0), mk(5, 2, 9, 30, 30, 0, 1, "Standup"),
        mk(6, 2, 14, 0, 240, 2, 2), mk(7, 3, 22, 0, 360, 0, 0, "Crosses midnight"),
        mk(8, 4, 9, 0, 480, 1, 0), mk(9, 4, 17, 0, 0, 0, 0, "Running timer", running=True),
        mk(10, 8, 10, 0, 60, 0, 1)]

def pdt(s): return dt.datetime.strptime(s, "%Y-%m-%dT%H:%M:%S").replace(tzinfo=TZ)

class H(http.server.BaseHTTPRequestHandler):
    def auth(self):
        return (self.headers.get("X-AUTH-USER") == "u" and self.headers.get("X-AUTH-TOKEN") == "s") \
            or self.headers.get("Authorization") == "Bearer s"
    def send(self, code, body, extra=None):
        self.send_response(code)
        for k, v in (extra or {}).items(): self.send_header(k, v)
        self.send_header("Content-Type", "application/json"); self.end_headers()
        self.wfile.write(json.dumps(body).encode())
    def do_GET(self):
        u = urllib.parse.urlparse(self.path); q = urllib.parse.parse_qs(u.query)
        if u.path == "/api/version": return self.send(200, {"version": "2.71.0-mock"})
        if not self.auth(): return self.send(403, {"message": "forbidden"})
        if u.path == "/api/users/me": return self.send(200, {"username": "mock"})
        if u.path == "/api/timesheets":
            res = DATA
            if "begin" in q: res = [t for t in res if (dt.datetime.strptime(t["end"], "%Y-%m-%dT%H:%M:%S%z") if t["end"] else dt.datetime.now(TZ)) >= pdt(q["begin"][0])]
            if "end" in q: res = [t for t in res if dt.datetime.strptime(t["begin"], "%Y-%m-%dT%H:%M:%S%z") <= pdt(q["end"][0])]
            size = int(q.get("size", ["50"])[0]); page = int(q.get("page", ["1"])[0])
            pages = max(1, -(-len(res) // size))
            return self.send(200, res[(page-1)*size:page*size], {"X-Total-Count": str(len(res)), "X-Total-Pages": str(pages), "X-Page": str(page)})
        self.send(404, {})
    def do_PATCH(self):
        if not self.auth(): return self.send(403, {})
        if os.environ.get('MOCK_FAIL_PATCH') == '1': return self.send(422, {'message': 'rejected (mock)'})
        m = re.fullmatch(r"/api/timesheets/(\d+)", self.path)
        body = json.loads(self.rfile.read(int(self.headers.get("Content-Length", 0))) or "{}")
        for t in DATA:
            if m and t["id"] == int(m.group(1)):
                for k in ("begin", "end"):
                    if k in body: t[k] = dt.datetime.fromisoformat(body[k]).replace(tzinfo=TZ).strftime("%Y-%m-%dT%H:%M:%S%z")
                return self.send(200, t)
        self.send(404, {})
    def log_message(self, f, *a): print(self.command, self.path)

if __name__ == "__main__":
    http.server.HTTPServer(("127.0.0.1", 18080), H).serve_forever()
