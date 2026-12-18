function done(summary, latency, requests)
    local duration = summary.duration / 1000000

    print("\n=== Benchmark results ===")

    print(string.format("RPS: %.2f",
        summary.requests / duration))

    print(string.format("p50: %.3f ms",
        latency:percentile(50) / 1000))

    print(string.format("p99: %.3f ms",
        latency:percentile(99) / 1000))

    print(string.format("p99.9: %.3f ms",
        latency:percentile(99.9) / 1000))

    print("HTTP errors: " .. summary.errors.status)
    print("Connection errors: " .. summary.errors.connect)
    print("Read errors: " .. summary.errors.read)
    print("Write errors: " .. summary.errors.write)
    print("Timeouts: " .. summary.errors.timeout)

    if summary.requests > 0 then
        print(string.format("HTTP error rate: %.4f%%",
            100 * summary.errors.status / summary.requests))
    end
end