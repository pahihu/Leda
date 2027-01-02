"""Independent HTTP peers for both Leda backends; no external network."""
import http.client
import http.server
import pathlib
import socket
import subprocess
import sys
import threading
import time

command = sys.argv[1:] + ["--clp", "-s", "4000", "-m", "10000"]

def run_client():
    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        def log_message(self, *_):
            pass
        def do_GET(self):
            if self.path == "/chunked":
                self.wfile.write(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n"
                                 b"Connection: close\r\n\r\n"
                                 b'5\r\n{"ok"\r\n6\r\n:true}\r\n0\r\nX-Test: yes\r\n\r\n')
            else:
                self.wfile.write(b"HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nshort")
            self.close_connection = True
        def echo(self, status):
            assert self.headers["Content-Type"] == "application/json"
            body = self.rfile.read(int(self.headers["Content-Length"]))
            self.send_response(status)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            self.close_connection = True
        def do_POST(self): self.echo(201)
        def do_PUT(self): self.echo(200)
        def do_PATCH(self): self.echo(200)
        def do_HEAD(self):
            self.wfile.write(b"HTTP/1.1 200 OK\r\nContent-Length: 42\r\n\r\n")
            self.close_connection = True
        def do_DELETE(self):
            self.wfile.write(b"HTTP/1.0 404 Not Found\r\n\r\nnull")
            self.close_connection = True

    with http.server.HTTPServer(("127.0.0.1", 0), Handler) as server:
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            actual = subprocess.check_output(command + ["http-client.led"],
                input=f"{server.server_port}\n", text=True, timeout=90)
            assert actual == pathlib.Path("http-client.ref").read_text(), actual
        finally:
            server.shutdown()
            worker.join()
    print("PASS independent HTTP client")

def run_server():
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    with subprocess.Popen(command + ["http-test-server.led"],
                          stdin=subprocess.PIPE, text=True) as process:
        try:
            process.stdin.write(f"{port}\n")
            process.stdin.close()
            # Retry only failed connection attempts; no extra accepted probes.
            deadline = time.monotonic() + 60
            def request(method, path, body=None):
                while True:
                    con = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        con.connect()
                        break
                    except ConnectionRefusedError:
                        con.close()
                        if time.monotonic() > deadline or process.poll() is not None:
                            raise
                        time.sleep(.05)
                try:
                    con.request(method, path, body)
                    r = con.getresponse()
                    return r.status, r.read()
                finally:
                    con.close()
            assert request("GET", "/health") == (200, b'{"ok":true}')
            assert request("POST", "/echo", b'{"a":[1,null]}') == (200, b'{"a":[1,null]}')
            assert request("GET", "/missing") == (404, b"null")
            assert process.wait(timeout=10) == 0
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
    print("PASS independent HTTP server")

run_client()
run_server()
