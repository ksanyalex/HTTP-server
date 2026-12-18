
import http.client
import json

HOST = "127.0.0.1"
PORT = 8080


def request(method, path, expected, body=None):
    connection = http.client.HTTPConnection(
        HOST, PORT, timeout=5
    )

    headers = {"Connection": "close"}

    if body is not None:
        headers["Content-Type"] = "application/json"
        body = json.dumps(body)

    try:
        connection.request(method, path, body, headers)
        response = connection.getresponse()
        data = response.read()

        assert response.status == expected, (
            f"{method} {path}: "
            f"expected {expected}, got {response.status}"
        )

        print(f"PASS: {method} {path} -> {expected}")

        return json.loads(data) if data else None

    finally:
        connection.close()


assert request("GET", "/health", 200) == {"status": "ok"}

assert request("GET", "/items", 200) == []

first = request("POST", "/items", 201, {
    "name": "MacBook",
    "value": 100
})

second = request("POST", "/items", 201, {
    "name": "Computer",
    "value": 200
})

assert first["version"] == 1
assert second["id"] > first["id"]

path = f"/items/{first['id']}"

assert request("GET", path, 200) == first

assert request(
    "GET", "/items?offset=0&limit=1", 200
) == [first]

assert request(
    "GET", "/items?offset=1&limit=1", 200
) == [second]

item = request("PUT", path, 200, {
    "name": "MacBook Pro",
    "value": 250,
    "version": 1
})

assert item["version"] == 2
assert item["value"] == 250
assert item["name"] == "MacBook Pro"

item = request("PATCH", path, 200, {
    "value": 300
})

assert item["name"] == "MacBook Pro"
assert item["value"] == 300
assert item["version"] == 3

item = request("POST", path + "/increment", 200, {
    "delta": 50
})

assert item["value"] == 350
assert item["version"] == 4

request("PATCH", path, 409, {
    "value": 999,
    "version": 1
})

assert request("GET", path, 200) == item

request("POST", "/items", 400, {"name": "Invalid"})
request("DELETE", "/health", 405)

assert request("DELETE", path, 204) is None

request("GET", path, 404)

request("DELETE", f"/items/{second['id']}", 204)

assert request("GET", "/items", 200) == []

print("\nAll API integration tests passed")
