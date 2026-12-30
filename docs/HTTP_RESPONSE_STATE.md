# Ckarta HTTP Response State Contract — UCRT64

## Purpose and current implementation

`c/output/ck_http_response.[ch]` defines a transport-independent response transaction: status, Content-Length, connection-close intent, bounded body staging, lifecycle state and final header serialization.

It does not own SOCKET, OVERLAPPED, TLS, a network writer or a Java Servlet Writer/ServletOutputStream. The previous synchronous POSIX output writer has been removed; it is not wrapped as a Win32 API.

## State and invariants

```
NEW → COMMITTED → FINISHED
             ↘ FAILED
```

- Status and framing metadata are mutable only before commit.
- First body write may implicitly commit.
- If Content-Length is set, finish validates the staged body length.
- Buffer overflow or framing mismatch transitions to FAILED.
- FINISHED means the response transaction is internally complete; it does not mean network bytes have been sent.

## Standalone output transport adapter

`c/net/ck_iocp_http_output.[ch]` is the standalone response-to-IOCP bridge. It accepts only a FINISHED response, serializes headers plus staged body into bounded adapter storage, and calls `ck_net_connection_post_send()`. The connection owner copies bytes into its operation-owned send buffer and performs completion-driven partial-send continuation. The adapter consumes/releases the final SEND result once, preserves raw completion error and partial-completion count, and transitions through Interlocked/CAS states. It records `Connection: close` intent but leaves actual closesocket to its caller after successful SENT.

## Current limits

The output adapter is a standalone/tested slice, not called by a production listener or IOCP worker. It does not implement response header collection/validation, transfer coding, interim 1xx responses, TLS output or the Servlet response facade. The loopback egress test verifies a small serialized response and final SEND result retirement; it does not force partial-send completion or backpressure. Production status mapping, close policy, error handling and global drain remain pending.
