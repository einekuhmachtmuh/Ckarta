# Ckarta ServletInputStream / ReadListener Bridge Model — UCRT64

This document defines the Servlet 6.1 observable contract and the boundary for a future Windows-native request-body source. It does not claim production native integration or TCK compatibility.

## 1. Authority

Jakarta Servlet 6.1 specification/API is normative for Servlet behavior. Tomcat 11.0.25 and Nginx 1.30.4 are implementation references only.

Ckarta's only product platform is Windows x64/UCRT64. A future network source will be driven by Winsock overlapped receive completions and IOCP. IOCP completion is not itself a Servlet ReadListener callback; Java/container state owns callback sequencing.

## 2. Intended bridge

```
future WSARecv operation
→ socket-attached IOCP completion
→ connection-owned request-body source
→ ServletInputStream bridge
→ Servlet application / ReadListener
```

C IOCP workers must not execute Servlet application code. SOCKET, OVERLAPPED, completion keys and connection ownership must not be exposed to Servlet applications.

## 3. Body source contract

A production body source must distinguish:
- DATA: a bounded span can be consumed;
- WOULD_BLOCK: no data is currently available;
- EOF: request body is complete;
- ERROR: terminal read failure;
- CANCELLED/CLOSED: owner lifecycle has terminated or resource is no longer usable.

Source memory must remain valid for the complete duration of every Java read/callback that borrows it. A backpressured span must not be partially acknowledged and replayed.

## 4. Servlet semantics

In blocking mode, read methods may wait for data, EOF or error. In non-blocking mode, reads are permitted only when the ServletInputStream readiness contract allows them. A listener must be registered only in a legal async/upgrade context, callbacks must be serialized for a single listener, and onAllDataRead/onError must be once-only terminal notifications.

The native completion source provides byte spans and terminal results; it does not decide Servlet callback order or observable Servlet state.

## 5. Backpressure

A bounded native body FIFO can provide transport-to-application backpressure. If it cannot accept the next complete parser span, retain the pending span and retry after consumer progress. Do not re-feed bytes already accepted by the parser.

Servlet isReady()==false must represent application-visible source readiness, not merely Java executor queue saturation. These are different resource states.

## 6. Current implementation boundary

The current tree retains HTTP parser, chunked decoder, input state and bounded request-body FIFO. The old POSIX socket reader and epoll readiness continuation have been removed. There is no WSARecv/IOCP network source or production ServletInputStream-to-native-body binding yet.

Required future tests: fragmented WSARecv input, body FIFO saturation, partial consumption, EOF/error/cancellation, listener serialization, callback ordering, owner lifetime and shutdown races.

## 7. References

Jakarta Servlet 6.1:
https://jakarta.ee/specifications/servlet/6.1/
https://jakarta.ee/specifications/servlet/6.1/apidocs/jakarta.servlet/jakarta/servlet/servletinputstream

Nginx 1.30.4 and Tomcat 11.0.25 implementation references are pinned in docs/REFERENCE_SOURCES.md.
