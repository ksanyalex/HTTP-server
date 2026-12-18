import http.client
import json
import sys

count = int(sys.argv[1]) if len(sys.argv) > 1 else 100

conn = http.client.HTTPConnection(
    "127.0.0.1", 18081, timeout=5
)

for i in range(1, count + 1):
    conn.request(
        "POST",
        "/items",
        json.dumps({"name": f"Item {i}", "value": 0}),
        {"Content-Type": "application/json"}
    )

    response = conn.getresponse()
    item = json.loads(response.read())

    assert response.status == 201
    assert item["id"] == i

conn.close()

print(f"{count} items created successfully")