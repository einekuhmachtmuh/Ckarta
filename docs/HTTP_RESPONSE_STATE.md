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

## Future output transport

A future Winsock/IOCP owner will serialize headers, maintain an output cursor and submit WSASend operations. Partial sends advance the cursor only by the reported transferred byte count. The operation/buffer remains alive until final completion is consumed. Cancellation and shutdown drain are separate from response FINISHED.

## Current limits

Response status/header serialization is a native component, not full HTTP response semantics. Header collection/validation, response transfer coding, interim 1xx responses, TLS output and Servlet response facade remain pending.
