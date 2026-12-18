
import http.client
import json
import threading
from concurrent.futures import ThreadPoolExecutor

HOST = "127.0.0.1"
PORT = 8080

READERS = 6
ROUNDS = 20
READS = 20


def request(method, path, body=None):
    connection = http.client.HTTPConnection(
        HOST, PORT, timeout=10
    )

    headers = {"Connection": "close"}

    if body is not None:
        headers["Content-Type"] = "application/json"
        body = json.dumps(body)

    try:
        connection.request(method, path, body, headers)
        response = connection.getresponse()

        data = response.read()

        return response.status, json.loads(data) if data else None

    finally:
        connection.close()


def run_round():
    status, item = request("POST", "/items", {
        "name": "Delete race test",
        "value": 100
    })

    assert status == 201

    path = f"/items/{item['id']}"

    barrier = threading.Barrier(READERS + 1)

    def reader():
        barrier.wait(timeout=10)

        for _ in range(READS):
            status, data = request("GET", path)

            assert status in (200, 404), status

            if status == 200:
                assert data == item

    def deleter():
        barrier.wait(timeout=10)

        status, data = request("DELETE", path)

        assert status == 204
        assert data is None

    with ThreadPoolExecutor(max_workers=READERS + 1) as pool:
        futures = [
            pool.submit(reader)
            for _ in range(READERS)
        ]

        futures.append(pool.submit(deleter))

        for future in futures:
            future.result()

    status, _ = request("GET", path)

    assert status == 404


for i in range(ROUNDS):
    run_round()
    print(f"Round {i + 1}/{ROUNDS}: PASSED")

status, data = request("GET", "/health")

assert status == 200
assert data == {"status": "ok"}

print("Concurrent GET/DELETE test: PASSED")
