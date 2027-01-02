# JSON, TCP and HTTP REST

These small synchronous libraries are built into both the interpreter and
the parser-free native C runtime, without third-party dependencies. Include
only the modules needed and in this order:

```leda
include "std.led";
include "json.led";
include "tcp.led";
include "http.led";
```

All strings are Leda's existing NUL-terminated byte strings. JSON validates
UTF-8; TCP and HTTP transport text (including UTF-8), not arbitrary binary
data. Errors return NIL or false rather than silently truncating data.
Networking, like database I/O, is not reversible under CLP backtracking.

## JSON

A `JsonValue` retains a validated serialized value in a Leda string. This is
a deliberately small immutable-by-convention representation: it avoids a
parallel object hierarchy or C-side managed handles. Objects and arrays are
scanned when accessed, so this is aimed at small messages, not huge documents.
Use the factories rather than assigning the public `text` field or directly
constructing a JsonValue.

| Function / method | Result |
| --- | --- |
| `JsonReader().read(text)`, `jsonRead(text)` | JsonValue, or NIL for invalid input |
| `jsonString(text)` | Escaped string value (NIL for invalid UTF-8) |
| `jsonNumber(text)`, `jsonInteger(n)` | Exact JSON number spelling or NIL if invalid |
| `jsonBoolean(b)`, `jsonNull()` | Boolean / null value |
| `value.kind()` | object, array, string, number, boolean, null |
| `value.write()` | Serialized JSON text |
| `value.asText()` | Decoded JSON string, or NIL |
| `value.asInteger()` | Exact integer token within native signed word range, or NIL |
| `value.asBoolean()` | True for JSON true, false otherwise (use kind to distinguish) |
| `value.get(key)` | Object member, or NIL if absent |
| `value.at(index)` | Zero-based array item, or NIL |
| `value.size()` | Object member or array item count, NIL for scalars |
| `value.keyAt(index)` | Zero-based object key in input order, or NIL |
| `jsonObject()`, `jsonArray()` | JsonWriter |
| `writer.put(key,value)`, `writer.add(value)` | Append named member or array item; true on success |
| `writer.finish()` | Validated JsonValue snapshot |

JSON null is a defined JsonValue; it is not NIL. Large numbers and decimals
retain their original spelling rather than being rounded. The parser accepts
standard JSON escapes, including Unicode surrogate pairs, checks number
grammar and trailing input, and limits nesting to 128. Escaped U+0000 is valid
in serialized JSON, but decoding it to a Leda string (including a key) returns
NIL. Duplicate keys are preserved; get returns the first matching member.
Writer operations append; they do not replace keys.

```leda
var out:JsonWriter; value:JsonValue; ok:boolean;
begin
    out:=jsonObject();
    ok:=out.put("name",jsonString("Alice"));
    ok:=ok & out.put("count",jsonInteger(3));
    value:=out.finish();
    if ok & defined(value) then print(value.write());
end;
```

## TCP/IP

`tcpConnect(host,port)->TcpSocket` resolves a hostname or numeric IPv4/IPv6
address. `tcpBind(host,port)->TcpListener` binds to an explicitly chosen local
address. `tcpListen(port)` is shorthand for IPv4 loopback, and port zero lets
the OS choose an available port. `listener.port()` returns the actual local
port, `listener.accept()` returns a new TcpSocket or NIL.

- `socket.send(text)->boolean` sends all bytes or returns false; after an
  error some bytes may already have been delivered.
- `socket.receive(limit)->string` reads up to limit bytes, possibly fewer
  (1 through 8 MiB requested; internal buffer 8 KiB). Empty string means
  orderly EOF; NIL means error, including NUL in the received segment.
- `socket.close()`, `listener.close()` release their handle explicitly.
  Aliases become invalid immediately; stale handles are never reused.
- `tcpError()` is a process-wide last-error diagnostic, not a per-socket
  exception. Socket read and write operations have a five-second OS inactivity
  timeout where supported; DNS and connect use normal system timeouts.

There are no threads, callbacks, automatic reconnects or finalizers. Close on
all success and error paths. A socket is not a binary file or TLS connection.

## REST client

`httpClient(host,port)->HttpClient` creates a stateless client configuration
with an Accept: application/json header. The client opens one connection per
request and closes it before returning.

```leda
var client:HttpClient; reply:HttpMessage; body:JsonValue;
begin
    client:=httpClient("127.0.0.1",8080);
    body:=jsonRead("{\"name\":\"Alice\"}");
    reply:=client.post("/echo",body);
    if defined(reply) then begin
        print(reply.status());
        print(reply.body());
    end else print(tcpError());
end;
```

- `get(path)`, `head(path)`, `delete(path)`, `post(path,value)`,
  `put(path,value)`, `patch(path,value)` return HttpMessage or NIL.
  JSON methods set Content-Type: application/json.
- `request(verb,path,body)` sends a raw text body; `sendJson(verb,path,value)`
  sends JSON with an arbitrary verb. Supply a percent-encoded origin-form
  path, including any query string. There is no URL parsing or escaping.
- Use `HttpClient(host,port,headers)` for custom headers (e.g. custom application headers).
  Headers must be complete CRLF-terminated lines, without a final empty
  line; do not include Host, Connection, Content-Length or Transfer-Encoding.
  The implementation generates Host, Connection and framing.
- `message.status()` returns the HTTP status code (0 for a request);
  `startLine()`, `header(name)` (case-insensitive, first matching field),
  `body()`, and `json()` expose the response. HTTP 4xx/5xx are normal
  responses, not transport failures. JSON decoding is separate and may fail.

HTTP/1.0 and 1.1 responses with Content-Length, chunked framing, or
connection-close framing are supported; chunked bodies are decoded and
trailers discarded. Headers remain as received. HEAD, 204 and 304 responses
have no body. HTTP informational responses, compression, redirects,
persistent connections, proxying, TLS/HTTPS, binary payloads and streaming
bodies are not supported. Use only trusted local/plain-HTTP endpoints; do
not send credentials or sensitive data over unencrypted HTTP. Header and
body limits are 64 KiB and 8 MiB respectively. Invalid, duplicate or
conflicting framing is rejected.

## Test server

The server is intentionally in Test/, not a production server library.
Run from the root (choose a free port, e.g. 8080):

```sh
printf '8080\n' | platforms/linux/opt/lc -ILib --clp Test/http-test-server.led
```

From another terminal:

```sh
curl http://127.0.0.1:8080/health
curl -H 'Content-Type: application/json' -d '{"message":"hello"}' http://127.0.0.1:8080/echo
curl http://127.0.0.1:8080/missing
```

It listens only on 127.0.0.1, serves at most three connections sequentially,
and exits. GET /health returns a JSON Boolean field; POST /echo parses and
returns JSON; other routes return 404. Bad requests return 400 when possible.
It uses the same TcpSocket, JsonReader and HTTP framing code as the client.
The small `httpReceive(socket,false)` and
`httpRespond(socket,statusLine,headers,body)` helpers are for testing, not a
general-purpose server framework. Request bodies require Content-Length
(no chunked requests); there is no concurrency, authentication, routing
framework or hard overall request deadline.

Run `make test-net` and `make test-net-native`. Python 3 supplies independent
loopback HTTP peers for integration tests; it is not needed at runtime.
MSYS builds targeting MinGW link generated C with `-lws2_32`; the MSYS POSIX
toolchain uses its ordinary socket API.
