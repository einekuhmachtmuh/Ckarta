# Ckarta Architecture — Windows x64 / UCRT64

## 1. Product and platform

Ckarta is an independent Windows x64/UCRT product. MSYS2 UCRT64 supplies the build toolchain; product code uses documented Win32, Winsock, IOCP and Windows JDK/JNI interfaces. Linux/POSIX implementations are not maintained as product backends or compatibility requirements.

## 2. Target architecture

```
Winsock SOCKET
→ AcceptEx / WSARecv / WSASend
→ socket-attached IOCP workers
→ connection/operation owner
→ TLS record/channel state machine (OpenSSL shared-DLL boundary)
→ HTTP parser / framing / bounded body buffers
→ bounded JNI handoff
→ Java Servlet executor/container
```

IOCP is completion-oriented. It must not be presented as epoll readiness with different function names. C IOCP workers do not execute Servlet application code.

## 3. Responsibility boundary

C owns future network operations, socket and OVERLAPPED lifetime, IOCP routing, TLS channel state and OpenSSL integration, bounded native buffering, HTTP framing and the JNI handoff. Java owns Servlet semantics, application execution, AsyncContext behavior, deployment and web application lifecycle. The default product configuration enables TLS; a plaintext listener must be an explicit, separate endpoint.

A DirectByteBuffer crossing is a borrow-only data view, not a transfer of native allocation ownership: C retains the storage until every Java observation and asynchronous borrower has retired. Direct-buffer address capability is established by the JNI ABI results, not by `isDirect()` or a wrapper-level `hasMemoryAddress` flag. If wrapper capability reporting disagrees with `GetDirectBufferAddress`/`GetDirectBufferCapacity` or the expected view bounds, the handoff must fail closed or use a bounded copy path. The detailed buffer and string contracts are owned by `docs/JNI_ABI.md` §§6、12; C lifetime and cross-thread safety rules are owned by `docs/rules/RUNTIME_ENGINEERING.md` §§8、11.

## 4. Current implementation

The current executable remains a UCRT64 JNI/software-completion smoke target:
- Windows JDK 21 `jvm.dll` dynamic loading.
- `_beginthreadex` and Win32 synchronization.
- Bounded software completion ring backed by a dedicated IOCP notification port.
- C11 request lifecycle and transport-independent HTTP parser/framing/input/body/response components.
- The standalone OpenSSL TLS server-session engine in `c/tls/ck_tls_engine.[ch]`, compiled into the product target and exercised by a dedicated Debug test. It uses a bounded BIO pair and does not own a Winsock socket.

The software completion IOCP is not associated with a Winsock SOCKET. Standalone Winsock/IOCP components and the TLS engine are not assembled into a production connection path: no production listener/TLS configuration, socket-to-TLS adapter, HTTP/Servlet dispatch or production network pipeline is started by `main()`.

## 5. Removed legacy

POSIX socket wrapper/listener, epoll/eventfd/io_uring implementation, synchronous connection reader/output writer, Linux connection registry binding and their Linux-only tests were removed from the product tree. HTTP parsing/framing/body/response algorithms were retained where they are independent of transport.

## 6. Explicitly pending

Production listener/TLS configuration, the IOCP-to-TLS ciphertext adapter, socket cancellation/close integration with TLS session lifetime, production network owner and `main()` startup/rollback, static/proxy service, full HTTP/1.1 pipeline, Servlet container routing and Servlet 6.1 TCK. The standalone TLS handshake engine exists, but it is not yet a production TLS transport.

## 7. Verification policy

Source presence is not execution evidence. Build/test status comes only from the Windows/UCRT64 workflow for the exact branch HEAD. Performance or compatibility claims require reproducible Windows measurements and tests.
