"""Private, mutually authenticated LAN endpoint for the 2.5 GiB bench migration."""
import argparse
import hashlib
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
import json
import os
from pathlib import Path
import re
import ssl
import subprocess
import tempfile

SECTORS = (0, 81920, 2181120, 3231744, 3250176, 3264512, 3270656)
CHUNK = 64 * 1024**2
CHUNKS = 32
OLD_TABLE = "e60fd89c9b45887cde9b0f8077bd6875b1157a6e597b450a7b8b96c72bfe9457"
PARTS = {**{f"p10-{n:02d}.bin": CHUNK for n in range(CHUNKS)},
         **{f"partition-lba-{n:08d}.bin": 512 for n in SECTORS}}


def credentials(root, address):
    address = str(ipaddress.IPv4Address(address))
    root.mkdir(mode=0o700)

    def openssl(*args):
        subprocess.run(["openssl", *args], check=True, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE)

    key, cert = root / "ca.key", root / "ca.pem"
    openssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "3",
            "-subj", "/CN=Radio4G bench CA", "-keyout", key, "-out", cert)
    for name in ("server", "client"):
        request = root / f"{name}.csr"
        extensions = root / f"{name}.ext"
        extensions.write_text(f"extendedKeyUsage={name}Auth\n" +
                              (f"subjectAltName=IP:{address}\n" if name == "server" else ""))
        openssl("req", "-new", "-newkey", "rsa:2048", "-nodes",
                "-subj", f"/CN=Radio4G bench {name}", "-keyout", root / f"{name}.key",
                "-out", request)
        openssl("x509", "-req", "-days", "3", "-in", request, "-CA", cert,
                "-CAkey", key, "-CAcreateserial", "-extfile", extensions, "-out", root / f"{name}.pem")
        request.unlink()
        extensions.unlink()


def fsync_dir(path):
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def digest_parts(directory, names):
    whole = hashlib.sha256()
    checks = []
    for name in names:
        with (directory / name).open("rb") as stream:
            part = hashlib.sha256()
            count = 0
            for data in iter(lambda: stream.read(1024**2), b""):
                part.update(data)
                whole.update(data)
                count += len(data)
        if count != PARTS[name]:
            raise ValueError(f"Incorrect backup size for {name}")
        checks.append(f"{part.hexdigest()}  {name}\n")
    return whole.hexdigest(), "".join(checks)


def backup_receipt(directory):
    table, table_chunks = digest_parts(directory, [f"partition-lba-{n:08d}.bin" for n in SECTORS])
    if table != OLD_TABLE:
        raise ValueError("Unexpected original MBR/EBR")
    filesystem, fs_chunks = digest_parts(directory, [f"p10-{n:02d}.bin" for n in range(CHUNKS)])
    return f"{table}  table\n{filesystem}  p10\n" + table_chunks + fs_chunks


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(120)

    def send_body(self, data):
        self.send_response(HTTPStatus.OK)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def send_path(self, path):
        if not path.is_file() or path.is_symlink():
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        with path.open("rb") as stream:
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Length", str(os.fstat(stream.fileno()).st_size))
            self.end_headers()
            for data in iter(lambda: stream.read(1024**2), b""):
                self.wfile.write(data)

    def do_GET(self):
        if self.path == "/health":
            self.send_body(b"radio4g-storage25\n")
        elif self.path == "/receipt":
            try:
                self.send_body(backup_receipt(self.server.backup).encode())
            except (OSError, ValueError):
                self.send_error(HTTPStatus.CONFLICT, "No verified complete backup")
        elif self.path.startswith("/artifacts/"):
            name = self.path.removeprefix("/artifacts/")
            if name in self.server.artifacts:
                self.send_path(self.server.artifacts[name])
            else:
                self.send_error(HTTPStatus.NOT_FOUND)
        elif self.path.startswith("/backup/") and self.path.removeprefix("/backup/") in PARTS:
            self.send_path(self.server.backup / self.path.removeprefix("/backup/"))
        else:
            self.send_error(HTTPStatus.NOT_FOUND)

    def do_PUT(self):
        name = self.path.removeprefix("/backup/")
        if not self.path.startswith("/backup/") or name not in PARTS:
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        digest = self.headers.get("X-Content-SHA256", "")
        if self.headers.get("Content-Length") != str(PARTS[name]) or not re.fullmatch(r"[a-f0-9]{64}", digest):
            self.send_error(HTTPStatus.BAD_REQUEST, "Expected exact length and SHA-256")
            return
        path = self.server.backup / name
        with tempfile.NamedTemporaryFile(dir=self.server.backup, prefix=".receiving-") as temp:
            remaining = PARTS[name]
            received = hashlib.sha256()
            while remaining:
                data = self.rfile.read(min(remaining, 1024**2))
                if not data:
                    self.send_error(HTTPStatus.BAD_REQUEST, "Truncated backup part")
                    return
                received.update(data)
                temp.write(data)
                remaining -= len(data)
            if received.hexdigest() != digest:
                self.send_error(HTTPStatus.BAD_REQUEST, "Backup part digest mismatch")
                return
            temp.flush()
            os.fsync(temp.fileno())
            try:
                os.link(temp.name, path)
                fsync_dir(self.server.backup)
            except FileExistsError:
                with path.open("rb") as stream:
                    if hashlib.file_digest(stream, "sha256").hexdigest() != digest:
                        self.send_error(HTTPStatus.CONFLICT, "Existing backup part differs")
                        return
            self.send_response(HTTPStatus.NO_CONTENT)
            self.end_headers()


def server(bind, port, backup, artifacts, cert, key, ca):
    if bind in ("0.0.0.0", "::", ""):
        raise ValueError("Bind only the bench interface address")
    backup.mkdir(mode=0o700, exist_ok=True)
    if backup.is_symlink() or backup.stat().st_mode & 0o077:
        raise ValueError("Backup directory must be private")
    remaining = sum(size for name, size in PARTS.items() if not (backup / name).exists())
    available = os.statvfs(backup)
    if available.f_bavail * available.f_frsize < remaining + 128 * 1024**2:
        raise ValueError("Backup volume needs room for the original p10 image and 128 MiB of headroom")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert, key)
    context.load_verify_locations(cafile=ca)
    context.verify_mode = ssl.CERT_REQUIRED
    httpd = ThreadingHTTPServer((bind, port), Handler)
    httpd.backup = backup
    httpd.artifacts = artifacts
    httpd.socket = context.wrap_socket(httpd.socket, server_side=True)
    return httpd


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    pki = modes.add_parser("credentials")
    pki.add_argument("directory", type=Path)
    pki.add_argument("address")
    serve = modes.add_parser("serve")
    serve.add_argument("--bind", required=True)
    serve.add_argument("--port", type=int, default=9443)
    serve.add_argument("--backup", required=True, type=Path)
    serve.add_argument("--artifacts", required=True, type=Path,
                        help="JSON map from exact artifact names to local files")
    for option in ("cert", "key", "ca"):
        serve.add_argument("--" + option, required=True, type=Path)
    args = parser.parse_args()
    if args.mode == "credentials":
        credentials(args.directory, args.address)
        return
    artifacts = {name: Path(path).resolve(strict=True)
                 for name, path in json.loads(args.artifacts.read_bytes()).items()}
    if not all(re.fullmatch(r"[A-Za-z0-9._-]+", name) for name in artifacts):
        parser.error("Unsafe artifact name")
    with server(args.bind, args.port, args.backup, artifacts, args.cert, args.key, args.ca) as service:
        print(f"Storage rescue HTTPS at {args.bind}:{service.server_port}", flush=True)
        service.serve_forever()


if __name__ == "__main__":
    main()
