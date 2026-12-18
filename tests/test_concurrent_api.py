
import asyncio
import http.client
import json
import sys

HOST = "127.0.0.1"
PORT = 8080

CLIENTS = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
INCREMENTS = 100


def request(method, path, expected, body=None):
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

        assert response.status == expected

        return json.loads(data) if data else None
    finally:
        connection.close()


async def client(item_id):
    reader = None
    writer = None

    body = b'{"delta":1}'

    message = (
        f"POST /items/{item_id}/increment HTTP/1.1\r\n"
        f"Host: {HOST}:{PORT}\r\n"
        "Content-Type: application/json\r\n"
        f"Content-Length: {len(body)}\r\n"
        "Connection: keep-alive\r\n\r\n"
    ).encode() + body

    try:
        for _ in range(INCREMENTS):

            if writer is None:
                reader, writer = await asyncio.open_connection(
                    HOST, PORT
                )

            writer.write(message)
            await writer.drain()

            headers = await reader.readuntil(b"\r\n\r\n")
            lines = headers.decode().split("\r\n")

            assert lines[0].split()[1] == "200", lines[0]

            fields = {}

            for line in lines[1:]:
                if ":" in line:
                    key, value = line.split(":", 1)
                    fields[key.lower()] = value.strip()

            await reader.readexactly(
                int(fields["content-length"])
            )

            connection_tokens = fields.get(
                "connection", ""
            ).lower().split(",")

            if "close" in [
                token.strip() for token in connection_tokens
            ]:
                writer.close()
                await writer.wait_closed()

                reader = None
                writer = None

    finally:
        if writer is not None:
            writer.close()
            await writer.wait_closed()


async def run_clients(item_id):
    await asyncio.wait_for(
        asyncio.gather(
            *(client(item_id) for _ in range(CLIENTS))
        ),
        timeout=300
    )


item = request("POST", "/items", 201, {
    "name": "Concurrent test",
    "value": 0
})

item_id = item["id"]

print(f"Item ID: {item_id}")
print(f"Clients: {CLIENTS}")
print(f"Increments per client: {INCREMENTS}")

asyncio.run(run_clients(item_id))

result = request("GET", f"/items/{item_id}", 200)

expected = CLIENTS * INCREMENTS

print(f"Expected value: {expected}")
print(f"Actual value:   {result['value']}")
print(f"Version:        {result['version']}")

assert result["value"] == expected
assert result["version"] == expected + 1

print("Concurrent increment test: PASSED")
