#!/usr/bin/env python3
"""Castle Crashers XBLA Recompiled - pre-hosted rendezvous server.

Session discovery/matchmaking ONLY (no gameplay traffic, no accounts):
players' recomp clients create/search/join sessions here, exchange
endpoints, then play peer-to-peer directly. Sessions are in-memory and
expire on heartbeat timeout (default 30s). Stdlib only.

API (JSON):
  POST   /v1/sessions                 {title_id, name, host, max_players, properties}
                                      -> 201 {session}
  GET    /v1/sessions?title_id=584108B7[&search=<substr>]
                                      -> {sessions: [...]}
  GET    /v1/sessions/{id}            -> {session}
  POST   /v1/sessions/{id}/join       {player, endpoint} -> {session}
  POST   /v1/sessions/{id}/heartbeat  {player, endpoint} -> {session}
  POST   /v1/sessions/{id}/leave      {player} -> {session}
  DELETE /v1/sessions/{id}            -> {ok: true}

A session: {id, title_id, name, host, players: [{player, endpoint, last_seen}],
            max_players, properties, created_at, updated_at}

Run:  python3 server/rendezvous.py [--port 8787] [--host 0.0.0.0]
Put it behind HTTPS (any reverse proxy / platform TLS terminator) for
public use; the recomp accepts http:// and https:// rendezvous URLs.
"""
import argparse
import json
import secrets
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

SESSION_TTL = 30.0
MAX_SESSIONS = 512

_lock = threading.Lock()
_sessions = {}


def now() -> float:
    return time.time()


def public(session):
    return {
        "id": session["id"],
        "title_id": session["title_id"],
        "name": session["name"],
        "host": session["host"],
        "players": [dict(p) for p in session["players"]],
        "max_players": session["max_players"],
        "properties": session["properties"],
        "created_at": session["created_at"],
        "updated_at": session["updated_at"],
    }


def prune():
    cutoff = now() - SESSION_TTL
    dead = [sid for sid, s in _sessions.items()
            if all(p["last_seen"] < cutoff for p in s["players"])]
    for sid in dead:
        del _sessions[sid]


def touch_player(session, player, endpoint):
    for p in session["players"]:
        if p["player"] == player:
            p["endpoint"] = endpoint
            p["last_seen"] = now()
            return
    session["players"].append(
        {"player": player, "endpoint": endpoint, "last_seen": now()})


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def _json(self, code, obj):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _body(self):
        length = int(self.headers.get("Content-Length") or 0)
        if length <= 0:
            return {}
        try:
            return json.loads(self.rfile.read(length) or b"{}")
        except Exception:
            return {}

    def do_GET(self):
        url = urlparse(self.path)
        parts = [p for p in url.path.split("/") if p]
        qs = parse_qs(url.query)
        with _lock:
            prune()
            if parts == ["healthz"]:
                return self._json(200, {"ok": True, "sessions": len(_sessions)})
            if parts == ["v1", "sessions"]:
                title_id = qs.get("title_id", [None])[0]
                search = (qs.get("search", [""])[0] or "").lower()
                out = [public(s) for s in _sessions.values()
                       if (not title_id or s["title_id"] == title_id)
                       and search in s["name"].lower()]
                out.sort(key=lambda s: -s["updated_at"])
                return self._json(200, {"sessions": out})
            if len(parts) == 3 and parts[:2] == ["v1", "sessions"]:
                session = _sessions.get(parts[2])
                if not session:
                    return self._json(404, {"error": "no such session"})
                return self._json(200, {"session": public(session)})
        return self._json(404, {"error": "not found"})

    def do_POST(self):
        url = urlparse(self.path)
        parts = [p for p in url.path.split("/") if p]
        data = self._body()
        with _lock:
            prune()
            if parts == ["v1", "sessions"]:
                if len(_sessions) >= MAX_SESSIONS:
                    return self._json(429, {"error": "too many sessions"})
                sid = secrets.token_urlsafe(9)
                session = {
                    "id": sid,
                    "title_id": str(data.get("title_id", "")),
                    "name": str(data.get("name", "session"))[:64],
                    "host": str(data.get("host", "")),
                    "players": [],
                    "max_players": int(data.get("max_players") or 4),
                    "properties": data.get("properties") or {},
                    "created_at": now(),
                    "updated_at": now(),
                }
                if data.get("player"):
                    touch_player(session, str(data["player"]),
                                 str(data.get("endpoint", "")))
                _sessions[sid] = session
                return self._json(201, {"session": public(session)})
            if len(parts) == 4 and parts[:2] == ["v1", "sessions"]:
                sid, action = parts[2], parts[3]
                session = _sessions.get(sid)
                if not session:
                    return self._json(404, {"error": "no such session"})
                player = str(data.get("player", ""))
                if action in ("join", "heartbeat") and player:
                    if action == "join" and len(session["players"]) >= session["max_players"] \
                            and all(p["player"] != player for p in session["players"]):
                        return self._json(409, {"error": "session full"})
                    touch_player(session, player, str(data.get("endpoint", "")))
                elif action == "leave":
                    session["players"] = [p for p in session["players"]
                                          if p["player"] != player]
                    if not session["players"]:
                        del _sessions[sid]
                        return self._json(200, {"ok": True})
                elif action == "properties":
                    session["properties"] = data.get("properties") or {}
                else:
                    return self._json(404, {"error": "unknown action"})
                session["updated_at"] = now()
                return self._json(200, {"session": public(session)})
        return self._json(404, {"error": "not found"})

    def do_DELETE(self):
        parts = [p for p in urlparse(self.path).path.split("/") if p]
        with _lock:
            if len(parts) == 3 and parts[:2] == ["v1", "sessions"]:
                _sessions.pop(parts[2], None)
                return self._json(200, {"ok": True})
        return self._json(404, {"error": "not found"})


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=8787)
    args = ap.parse_args()
    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"rendezvous listening on {args.host}:{args.port}", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
