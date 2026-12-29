# Last Work Report — repair NativeRequest metadata validation

Date: 2026-12-29
Branch: UCRT64-dev
Baseline: `1d933dd0ed304cf09e256ab96faaf1b8c41455c7`

## User-reported failure

`make test` reached the JNI/JVM smoke after the three Java async API tests, then printed a successful request identity match with `status=-1`. The native completion router returned `-2`, and the smoke exited with failure.

## Root cause

C encodes metadata as three big-endian 32-bit lengths, the method/target/protocol bytes, and one connection-close flag. Java `NativeRequest` read the three lengths before comparing the total expected size against `header.remaining()`. That remaining value had already decreased by 12 bytes, while the expected-size formula still included the 12-byte length header. Valid native metadata was rejected with `IllegalArgumentException`.

The Java worker converted that exception to `status=-1` without diagnostics. The native router successfully matched request/owner/lifetime/cycle identity, classified the status as a request failure, and returned `-2`. This was not an IOCP notification or routing-identity failure.

## Changes

- Snapshot the original metadata remaining length before consuming the three length fields and use that snapshot for total-size validation.
- Add `tests/java/NativeRequestTest.java` for valid metadata, slices, close flag, caller buffer position and negative-length rejection; register it in the debug build.
- Log request-correlated Java exception class/message/stack on the async worker failure path and identify executor rejection separately. Diagnostics remain on server stderr; Throwable is not passed through JNI.
- Extend WORK_PROMPT with durable requirements to preserve complete failure output, diagnose the earliest failing stage, and retain exception/OS/JNI context. Update WORK_STATE, BUILD_SYSTEM, JNI_ABI and WORK_LOG.

## Verification

Static source-path tracing established the cause and mapping. The environment available for this edit is Linux: `MSYSTEM` and `MINGW_PREFIX` are unset and GCC is `/usr/bin/gcc`; it is not the required MSYS2 UCRT64 environment. No UCRT64 `make test`, Windows JVM smoke, release build, or PE audit is claimed as passed.

Next gate: run `make clean && make test && make release && make clean` in MSYS2 UCRT64 with Windows JDK 21, then inspect the complete output and exact-head Windows Actions result.
