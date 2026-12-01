"""Serve the BF1BOT configurator on IPv4 loopback."""

import argparse
import errno
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import mimetypes
from pathlib import Path
import re
import sys
from urllib.parse import unquote
import webbrowser

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from gui import engine

HOST = "127.0.0.1"
DEFAULT_PORT = 18765
STATE_PATH = engine.GUI / ".gui_state.json"
STATIC_ROOT = engine.GUI / "static"
MAX_JSON = 256 * 1024


class HTTPError(ValueError):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


class LocalServer(ThreadingHTTPServer):
    daemon_threads = True
    # On Windows SO_REUSEADDR can bind another socket to an occupied port.
    allow_reuse_address = False

    def __init__(self, port, *, static_root, state_path, game_dir):
        self.static_root = Path(static_root).resolve()
        self.state_path = Path(state_path)
        self.game_dir = game_dir
        super().__init__((HOST, port), Handler)

    @property
    def authority(self):
        return f"{HOST}:{self.server_address[1]}"

    def remember(self, game_dir):
        with engine.WRITE_LOCK:
            if self.game_dir != game_dir or not self.state_path.is_file():
                engine._atomic_write(self.state_path, engine.json_text({"game_dir": game_dir}).encode("utf-8"))
                self.game_dir = game_dir

    def state(self):
        with engine.WRITE_LOCK:
            try:
                config = engine.parse_config_from_files(engine.PATCHES / engine.PATCH_FILE, engine.PATCHES / engine.SPOT_FILE)
            except (ValueError, OSError) as exc:
                return dict(game_dir=self.game_dir, config=engine.default_config(), config_source="baseline", load_error=str(exc))
            return dict(game_dir=self.game_dir, config=config, config_source="repo", load_error=None)


def _stored_game_dir(state_path):
    try:
        data = engine.read_json(Path(state_path))
    except (ValueError, OSError):
        return None
    return data.get("game_dir") if isinstance(data, dict) and isinstance(data.get("game_dir"), str) else None


def create_server(port=DEFAULT_PORT, *, static_root=STATIC_ROOT, state_path=STATE_PATH, game_dir=None):
    opts = dict(static_root=static_root, state_path=state_path, game_dir=_stored_game_dir(state_path))
    try:
        server = LocalServer(port, **opts)
    except OSError as exc:
        if not port or (exc.errno not in (errno.EADDRINUSE, 10048) and getattr(exc, "winerror", None) != 10048):
            raise
        server = LocalServer(0, **opts)
    if game_dir:
        try:
            server.remember(str(Path(game_dir).expanduser().resolve()))
        except (ValueError, OSError):
            server.server_close()
            raise
    return server


class Handler(BaseHTTPRequestHandler):
    server_version = "BF1BOT-GUI/3.3"

    def do_GET(self):
        self._dispatch("GET")

    def do_HEAD(self):
        self._dispatch("GET")

    def do_POST(self):
        self._dispatch("POST")

    def do_DELETE(self):
        self._dispatch("DELETE")

    def _send(self, status, content, content_type):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(content)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(content)

    def _json(self, status, body):
        # ASCII escaping also preserves unusual Windows filenames and log encodings.
        payload = json.dumps(body, allow_nan=False).encode("utf-8")
        self._send(status, payload, "application/json; charset=utf-8")

    def _guard(self):
        hosts = self.headers.get_all("Host") or []
        if hosts != [self.server.authority]:
            raise HTTPError(403, "Host must match the loopback server URL")
        origins = self.headers.get_all("Origin") or []
        if origins and origins != [f"http://{self.server.authority}"]:
            raise HTTPError(403, "cross-origin request rejected")
        if self.headers.get("Sec-Fetch-Site") == "cross-site":
            raise HTTPError(403, "cross-site request rejected")

    def _path(self):
        # self.path may be normalized by BaseHTTPRequestHandler, so use the
        # original request target to detect doubled leading slashes.
        target = self.requestline.split()[1].partition("?")[0]
        if re.search(r"%(?![0-9a-fA-F]{2})", target):
            raise HTTPError(400, "invalid path encoding")
        try:
            path = unquote(target, errors="strict")
        except UnicodeError as exc:
            raise HTTPError(400, "invalid path encoding") from exc
        if (not path.startswith("/") or "//" in path or
                any(part in {".", ".."} or part.endswith((".", " ")) for part in path.split("/")) or
                re.search(r"[\\:\x00-\x1f\x7f]", path)):
            raise HTTPError(403, "unsafe request path")
        return path

    def _body(self):
        if self.headers.get_content_type() != "application/json":
            raise HTTPError(415, "expected application/json")
        length = self.headers.get("Content-Length", "")
        if not re.fullmatch(r"[0-9]{1,9}", length) or self.headers.get("Transfer-Encoding"):
            raise HTTPError(400, "invalid Content-Length")
        size = int(length)
        if size > MAX_JSON:
            raise HTTPError(413, "JSON payload too large")
        try:
            payload = json.loads(self.rfile.read(size).decode("utf-8"), parse_constant=_reject_constant)
        except (ValueError, RecursionError) as exc:
            raise HTTPError(400, "invalid JSON request body") from exc
        if not isinstance(payload, dict):
            raise HTTPError(400, "JSON body must be an object")
        return payload

    def _static(self, path):
        root = self.server.static_root
        requested = (root / (path[1:] or "index.html")).resolve()
        if not requested.is_relative_to(root):
            raise HTTPError(403, "static path escapes the static root")
        if not requested.is_file():
            raise HTTPError(404, "static file not found")
        mime = mimetypes.guess_file_type(requested)[0] or "application/octet-stream"
        if mime.startswith("text/") or mime in ("application/javascript", "application/json"):
            mime += "; charset=utf-8"
        self._send(200, requested.read_bytes(), mime)

    def _dispatch(self, method):
        try:
            self._guard()
            path = self._path()
            if path.startswith("/api/"):
                status, value = self._api(method, path)
                self._json(status, value)
            elif method == "GET":
                self._static(path)
            else:
                raise HTTPError(404, "route not found")
        except HTTPError as exc:
            self._json(exc.status, dict(error=str(exc), errors=[str(exc)]))
        except engine.ConfigError as exc:
            self._json(400, dict(error=str(exc), errors=exc.errors))
        except FileNotFoundError as exc:
            self._json(404, dict(error=str(exc), errors=[str(exc)]))
        except (ValueError, OSError) as exc:
            self._json(400, dict(error=str(exc), errors=[str(exc)]))

    def _api(self, method, path):
        if method == "GET":
            if path == "/api/schema":
                return 200, engine.get_schema()
            if path == "/api/state":
                return 200, self.server.state()
            if path == "/api/presets":
                return 200, {"presets": engine.list_presets()}
        if method == "DELETE" and path.startswith("/api/presets/"):
            ident = path.removeprefix("/api/presets/")
            engine.delete_preset(ident)
            return 200, {"deleted": ident}
        if method == "POST":
            if path == "/api/proxy/status" and self.headers.get("Content-Length") in (None, "0"):
                return 200, engine.proxy_status()
            return self._post(path, self._body())
        raise HTTPError(404, "API route not found")

    def _post(self, path, body):
        if path == "/api/preview":
            return 200, engine.preview_config(_required(body, "config"))
        if path in ("/api/save-repo", "/api/save"):
            return 200, engine.save_repo(_required(body, "config"))
        if path == "/api/presets":
            return 201, engine.save_preset(_required(body, "name"), body.get("description", ""), _required(body, "config"))
        if path == "/api/proxy/status":
            return 200, engine.proxy_status()
        if path == "/api/logs/verify":
            path_or_dir = body.get("log_path") or _required(body, "game_dir")
            if not isinstance(path_or_dir, str) or not path_or_dir.strip():
                raise HTTPError(400, "log_path or game_dir must be a nonempty string")
            return 200, engine.analyze_runtime_log(path_or_dir, game_dir=body.get("game_dir") or None)
        if path.startswith("/api/game-dir/"):
            return 200, self._game_action(path, body)
        raise HTTPError(404, "API route not found")

    def _game_action(self, path, body):
        # Order related reads, writes and last-used state consistently across requests.
        with engine.WRITE_LOCK:
            game_dir = engine._game_path(_required(body, "game_dir"))
            if path == "/api/game-dir/inspect":
                result = engine.inspect_game_dir(game_dir)
            elif path == "/api/game-dir/deploy":
                options = {key: body[key] for key in ("write_mod_config", "copy_proxy_dll") if key in body}
                result = engine.deploy_to_game_dir(_required(body, "config"), game_dir, options)
            elif path == "/api/game-dir/load":
                result = dict(game_dir=str(game_dir), config=engine.parse_config_from_files(
                    game_dir / engine.PATCH_FILE, game_dir / engine.SPOT_FILE, game_dir / engine.MOD_FILE))
            elif path == "/api/game-dir/rollback":
                result = engine.rollback_backup(game_dir, _required(body, "backup_id"))
            else:
                raise HTTPError(404, "API route not found")
            self.server.remember(str(game_dir))
            return result


def _reject_constant(value):
    raise ValueError(f"invalid JSON constant: {value}")


def _required(body, key):
    if key not in body:
        raise HTTPError(400, f"missing {key}")
    return body[key]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--no-browser", action="store_true")
    parser.add_argument("--game-dir")
    args = parser.parse_args(argv)
    if not 0 <= args.port <= 65535:
        parser.error("--port must be in 0..65535")
    with create_server(args.port, game_dir=args.game_dir) as server:
        url = f"http://{server.authority}/"
        print(f"BF1BOT GUI: {url}", flush=True)
        if not args.no_browser:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
