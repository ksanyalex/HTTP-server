import http.client
import json
from concurrent.futures import ThreadPoolExecutor

HOST = "127.0.0.1"
PORT = 8080
CLIENTS = 16
REQUESTS = 500


def exchange(conn, sock):
    assert conn.sock is sock, "Connection was replaced"

    conn.request("GET", "/health", headers={
        "Connection": "keep-alive"
    })

    response = conn.getresponse()
    body = json.loads(response.read())

    assert response.status == 200
    assert body == {"status": "ok"}
    assert not response.will_close
    assert conn.sock is sock, "Connection was closed"


def client(conn):
    sock = conn.sock

    for _ in range(REQUESTS):
        exchange(conn, sock)


connections = []

try:
    for _ in range(CLIENTS):
        conn = http.client.HTTPConnection(
            HOST, PORT, timeout=5
        )
        connections.append(conn)
        conn.connect()
        exchange(conn, conn.sock)

    with ThreadPoolExecutor(max_workers=CLIENTS) as pool:
        list(pool.map(client, connections))

    print(f"Persistent connections: {CLIENTS}")
    print(f"Requests per connection: {REQUESTS}")
    print(f"Total requests including setup: {CLIENTS * (REQUESTS + 1)}")
    print("Keep-alive test: PASSED")

finally:
    for conn in connections:
        conn.close()