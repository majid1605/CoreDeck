# Server testing and sorting

CoreDeck exposes independent server checks, following the separation used by NekoRay/NekoBox and v2rayN:

- **TCP connect** measures the time to establish a TCP connection to the server endpoint. It is intentionally lightweight and does not prove that proxy authentication or the full route works.
- **Real HTTP delay** starts the selected Core configuration and measures an HTTP request through that server's local SOCKS5 inbound. This includes Core startup separately from the reported request RTT; the RTT value itself starts when the HTTP request is sent.
- **Download speed** uses the same proxy route and measures received bytes over elapsed time. The response is consumed incrementally; the full download body is not retained in memory. A failed or non-2xx HTTP response is a failed test, not a speed result.

For instance cards, tunnel reachability and download/upload speed are separate actions. The instance speed test streams the download response and uses a bounded upload payload.

## Resource limits

- TCP probes are capped at 16 concurrent sockets and use a 2.5-second timeout.
- Real-delay and server download tests run one temporary Core at a time. A second Core-validation process is not launched: the actual Core startup validates the generated configuration.
- Temporary Core output is drained continuously and only the last 16 KiB is retained for diagnostics, preventing an unbounded QProcess output buffer.
- Batch HTTP requests have a 15-second timeout and can be cancelled from the progress dialog.
- Concurrent test batches are rejected so TCP, real-delay, and speed runs cannot interfere with each other's temporary ports or results.

## Sorting

The Profile server list supports:

- Manual order
- TCP ping (lowest first)
- Real delay (lowest first)
- Download speed (highest first)
- Last tested (newest first)

Pinned servers remain above unpinned servers and keep their pinned order.

## Reference implementations

- [NekoRay/NekoBox core test modes](https://github.com/MatsuriDayo/nekoray/blob/main/go/cmd/nekobox_core/grpc_box.go): TCP Ping, URL RTT, and Full Test are separate operations.
- [v2rayN SpeedtestService](https://github.com/2dust/v2rayN/blob/master/v2rayN/ServiceLib/Services/SpeedtestService.cs): TCP connect, real ping, UDP test, and download speed are separate modes with cancellation and bounded batch concurrency.
