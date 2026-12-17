
import http.client
import signal
import subprocess
import sys
import time

SERVER = sys.argv[1] if len(sys.argv) > 1 else "./build/server"
HOST = "127.0.0.1"
PORT = 18080


def test_shutdown(sig):
    process = subprocess.Popen([
        SERVER,
        "--port", str(PORT),
        "--threads", "8"
    ])

    connections = []

    try:
        deadline = time.monotonic() + 10

        while True:
            assert process.poll() is None

            connection = http.client.HTTPConnection(
                HOST, PORT, timeout=2
            )

            try:
                connection.request("GET", "/health")
                response = connection.getresponse()
                assert response.status == 200
                response.read()

                connections.append(connection)
                break

            except OSError:
                connection.close()
                assert time.monotonic() < deadline
                time.sleep(0.1)

        for _ in range(3):
            connection = http.client.HTTPConnection(
                HOST, PORT, timeout=2
            )

            connections.append(connection)

            connection.request("GET", "/health")
            response = connection.getresponse()

            assert response.status == 200
            response.read()

        for connection in connections:
            assert connection.sock is not None

        start = time.monotonic()

        process.send_signal(sig)
        process.wait(timeout=10)

        elapsed = time.monotonic() - start

        assert process.returncode == 0

        for connection in connections:
            assert connection.sock.recv(1) == b""

        print(f"{sig.name}: PASSED ({elapsed:.3f} sec)")

    finally:
        for connection in connections:
            connection.close()

        if process.poll() is None:
            process.kill()
            process.wait()


test_shutdown(signal.SIGINT)
test_shutdown(signal.SIGTERM)

print("Graceful shutdown test: PASSED")
