# Last Work Report — UCRT64 build-path repair

Date: 2026-12-29
Branch: UCRT64-dev

## User-reported failure and diagnosis

The reported compiler errors contain two independent causes:

1. JNI platform header: the current Makefile included `$JAVA_HOME/include` and `$JAVA_HOME/include/linux`. A Windows JDK uses `$JAVA_HOME/include/win32/jni_md.h`; the missing file is therefore caused by an incorrect platform include directory, not by the mere presence of `jni.h`.
2. Linux-only implementation: the same Makefile directly compiled epoll/eventfd/POSIX socket sources. `sys/epoll.h`, `sys/eventfd.h` and `netinet/in.h` are not Windows UCRT64 headers. Adding the JNI include directory cannot fix those errors.

## Changes

- Replaced the completion queue with a Win32 bounded ring, critical section, condition variable and dedicated software IOCP notification port.
- Replaced pthread JNI runtime synchronization/thread creation with Win32 synchronization and `_beginthreadex`.
- Changed JVM loading to Windows `jvm.dll` via `LoadLibraryExW` / `GetProcAddress`; fixed the JNI `dispatchAsync` descriptor to match Java's two ByteBuffer arguments.
- Changed C main smoke orchestration to wait for IOCP software-completion notifications, not epoll/eventfd.
- Ported completion queue and request-race tests to Win32 threads.
- Added UCRT64-only `scripts/build.sh`, thin Makefile aliases, and Windows Actions workflow.
- Removed POSIX socket/event/readiness transport and its Linux-only tests from the product tree; retained transport-independent HTTP parser/framing/body/response components.

## Important scope limit

This repairs the UCRT64 JNI/software-completion smoke build path. It does not implement Winsock listener/AcceptEx/WSARecv/WSASend, a socket-attached network IOCP backend, TLS, a production HTTP server or complete Servlet 6.1 compatibility.

## Verification

The editing environment did not provide an MSYS2 UCRT64 compiler or Windows runtime. No Windows compile, native/Java test, JVM launch, PE import audit or network integration test is claimed as passed. The Windows Actions result for the exact committed HEAD must be checked.
