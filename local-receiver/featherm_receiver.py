#!/usr/bin/env python3
"""Local HTTP receiver for stock Featherm firmware.

Featherm devices (Adafruit HUZZAH ESP8266 sensor units by Robert Manchek) upload
their readings with an HTTP PUT of a JSON body to the path in their configured
"Server URL" (default path /therm-api/upload). This server accepts those uploads
(PUT or POST, on any path), logs the raw request and the decoded JSON under the
log directory, and always answers "200 OK". The firmware clears its buffer of
unsent reports only after a 200 response, so the reply must be 200.

Optionally, each decoded upload is forwarded as one JSON POST to a webhook URL
(for example a Home Assistant webhook, which needs no auth token). Forwarding is
disabled unless a webhook URL is configured.

Only the Python 3 standard library is used.

Configuration (command-line flags override environment variables):

  --host         FEATHERM_HOST         listen address        (default 0.0.0.0)
  --port         FEATHERM_PORT         listen port           (default 8099)
  --log-dir      FEATHERM_LOG_DIR      log directory         (default ./logs)
  --webhook-url  FEATHERM_WEBHOOK_URL  forward target URL    (default: disabled)
"""
import argparse
import json
import os
import re
import threading
import urllib.error
import urllib.request
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MAX_BODY = 256 * 1024
SERVER_NAME = "featherm-receiver"

_log_lock = threading.Lock()


def env_default(name, default):
    value = os.environ.get(name)
    return default if value is None else value


def parse_args(argv=None):
    p = argparse.ArgumentParser(
        description="Local HTTP receiver for stock Featherm firmware uploads.")
    p.add_argument("--host", default=env_default("FEATHERM_HOST", "0.0.0.0"),
                   help="address to listen on (env FEATHERM_HOST, default 0.0.0.0)")
    p.add_argument("--port", type=int, default=int(env_default("FEATHERM_PORT", "8099")),
                   help="port to listen on (env FEATHERM_PORT, default 8099)")
    p.add_argument("--log-dir", default=env_default("FEATHERM_LOG_DIR", "./logs"),
                   help="directory for log files (env FEATHERM_LOG_DIR, default ./logs)")
    p.add_argument("--webhook-url", default=env_default("FEATHERM_WEBHOOK_URL", "").strip(),
                   help="optional URL to POST each decoded upload to "
                        "(env FEATHERM_WEBHOOK_URL, default: disabled)")
    return p.parse_args(argv)


def now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def slug(s):
    return re.sub(r"[^a-z0-9_]+", "_", str(s).lower()).strip("_")


def probe_name(pid, kind):
    """Generic short name for a probe, derived from its id and kind.

    "<id>_tc" -> "temp_<id>", "<id>_rh" -> "humidity_<id>", otherwise the id
    itself (e.g. "range", "switch"). Raw probe ids are kept in "reports".
    """
    pid = str(pid)
    if pid.endswith("_tc"):
        return "temp_" + slug(pid[:-3])
    if pid.endswith("_rh"):
        return "humidity_" + slug(pid[:-3])
    return slug(pid)


class Receiver:
    def __init__(self, log_dir, webhook_url):
        self.log_dir = log_dir
        self.webhook_url = (webhook_url or "").strip()

    def log_line(self, name, text):
        os.makedirs(self.log_dir, exist_ok=True)
        with _log_lock:
            with open(os.path.join(self.log_dir, name), "a") as f:
                f.write(text.rstrip("\n") + "\n")

    def forward(self, payload):
        """POST one decoded upload to the webhook URL. Returns the HTTP status."""
        body = json.dumps(payload).encode()
        req = urllib.request.Request(
            self.webhook_url, data=body, method="POST",
            headers={"Content-Type": "application/json", "User-Agent": SERVER_NAME})
        try:
            with urllib.request.urlopen(req, timeout=10) as r:
                return r.status
        except urllib.error.HTTPError as e:
            return "HTTP %s" % e.code
        except Exception as e:  # network error, bad URL, ...
            return "ERR %s" % e.__class__.__name__

    def decode(self, data, received):
        """Turn a parsed upload into a decoded record, or None if unrecognised."""
        if not isinstance(data, dict):
            return None
        dev = str(data.get("id", "")).lower()
        if "reports" in data:
            reports = data.get("reports") or []
            latest = {}
            for rep in reports:
                if not isinstance(rep, dict):
                    continue
                for p in rep.get("probes") or []:
                    if isinstance(p, dict):
                        latest[p.get("id")] = (p.get("kind", ""), p.get("value"), rep.get("time"))
            values, times = {}, {}
            for pid, (kind, value, t) in latest.items():
                if isinstance(value, dict):  # e.g. switch stats {"value":..,"on":..}
                    value = value.get("value")
                name = probe_name(pid, kind)
                values[name] = value
                times[name] = t
            return {"device": dev, "type": "readings", "received": received,
                    "uptime": data.get("uptime"), "values": values,
                    "sample_times": times, "reports": reports}
        if "sysstats" in data:
            return {"device": dev, "type": "stats", "received": received,
                    "uptime": data.get("uptime"), "devname": data.get("devname"),
                    "stats": data.get("sysstats")}
        return None


def make_handler(rx):
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        server_version = SERVER_NAME
        sys_version = ""

        def log_message(self, fmt, *args):
            pass

        def _reply(self, code=200, body=b"OK\n"):
            self.send_response(code)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(body)
            self.close_connection = True

        def _read_body(self):
            if "chunked" in (self.headers.get("Transfer-Encoding") or "").lower():
                chunks = []
                total = 0
                while True:
                    line = self.rfile.readline(64).strip()
                    try:
                        size = int(line.split(b";")[0] or b"0", 16)
                    except ValueError:
                        break
                    if size == 0:
                        while True:  # trailers
                            t = self.rfile.readline(1024)
                            if t in (b"\r\n", b"\n", b""):
                                break
                        break
                    chunks.append(self.rfile.read(size))
                    self.rfile.read(2)
                    total += size
                    if total > MAX_BODY:
                        break
                return b"".join(chunks)
            try:
                n = int(self.headers.get("Content-Length") or 0)
            except ValueError:
                n = 0
            return self.rfile.read(min(n, MAX_BODY)) if n > 0 else b""

        def _handle_upload(self):
            body = self._read_body()
            ts = now_iso()
            peer = "%s:%s" % self.client_address[:2]
            raw = ["===== %s from %s" % (ts, peer),
                   "%s %s %s" % (self.command, self.path, self.request_version)]
            raw += ["%s: %s" % (k, v) for k, v in self.headers.items()]
            raw += ["", body.decode("utf-8", "replace"), ""]
            rx.log_line("raw-requests.log", "\n".join(raw))

            parsed = None
            decoded = None
            kind = "unparsed"
            fwd = None
            try:
                parsed = json.loads(body.decode("utf-8"))
                decoded = rx.decode(parsed, ts)
                kind = decoded["type"] if decoded else "unknown"
            except Exception as e:
                kind = "error:%s" % e.__class__.__name__
            if decoded is not None and rx.webhook_url:
                fwd = rx.forward(decoded)
            entry = {"received": ts, "peer": peer, "method": self.command, "path": self.path,
                     "type": kind, "decoded": decoded, "json": parsed}
            if rx.webhook_url:
                entry["webhook"] = fwd
            if parsed is None:
                entry["raw_body"] = body.decode("utf-8", "replace")
            rx.log_line("reports.jsonl", json.dumps(entry))
            print("%s %s %s %s type=%s%s" % (
                ts, peer, self.command, self.path, kind,
                "" if not rx.webhook_url else " webhook=%s" % fwd), flush=True)
            # Always 200: the firmware only clears its unsent-report buffer on 200.
            self._reply(200, b"OK\n")

        def do_PUT(self):
            self._handle_upload()

        def do_POST(self):
            self._handle_upload()

        def do_GET(self):
            if self.path.split("?")[0] == "/health":
                self._reply(200, (SERVER_NAME + " ok\n").encode())
                return
            # Log unexpected GETs too (useful to see what a device asks for), still answer 200.
            rx.log_line("raw-requests.log", "===== %s from %s:%s\nGET %s %s\n%s\n" % (
                now_iso(), self.client_address[0], self.client_address[1], self.path,
                self.request_version,
                "".join("%s: %s\n" % (k, v) for k, v in self.headers.items())))
            self._reply(200, b"OK\n")

        def do_HEAD(self):
            self._reply(200, b"")

    return Handler


def main(argv=None):
    args = parse_args(argv)
    rx = Receiver(args.log_dir, args.webhook_url)
    os.makedirs(rx.log_dir, exist_ok=True)
    srv = ThreadingHTTPServer((args.host, args.port), make_handler(rx))
    srv.daemon_threads = True
    print("%s %s listening on %s:%d, logs in %s, webhook %s" % (
        now_iso(), SERVER_NAME, args.host, args.port, os.path.abspath(rx.log_dir),
        "enabled" if rx.webhook_url else "disabled"), flush=True)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        srv.server_close()


if __name__ == "__main__":
    main()
