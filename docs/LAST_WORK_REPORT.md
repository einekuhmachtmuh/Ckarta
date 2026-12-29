# Last Work Report — repair NativeRequest metadata handoff

Date: 2026-12-29
Branch: UCRT64-dev
Baseline: `1d933dd0ed304cf09e256ab96faaf1b8c41455c7`
Initial fix commit: `3ffce03515f88789a2f7a1b9b6769d72d9066747`

## User-reported failure

`make test` reached the JNI/JVM smoke after the three Java async API tests, then printed a successful request identity match with `status=-1`. The native completion router returned `-2`, and the smoke exited with failure.

## Root cause

C encodes metadata as three big-endian 32-bit lengths, method/target/protocol bytes, and one connection-close flag. The length fields occupy 12 bytes; the payload starts at offset 12, and the trailing flag is at offset `12 + method_length + target_length + protocol_length`.

Java `NativeRequest` had two independent layout errors:

1. It consumed the three lengths before comparing the expected total size against `header.remaining()`. That remaining value had already decreased by 12 bytes, while the expected-size formula still included the 12-byte header. Valid metadata was rejected with `IllegalArgumentException`, which became `status=-1`; native routing correctly matched request identity and converted the failed request to `-2`.
2. All three payload slices started at offset 13 instead of 12. The first defect prevented the smoke from reaching these accessors; the regression test exposed this second error after length validation was repaired.

The original `-2` was therefore the expected native failure mapping, not IOCP notification loss or request identity mismatch.

## Changes

- Snapshot the original metadata remaining length before consuming the length fields and use that snapshot for total-size validation.
- Define fixed header/metadata byte constants; start method/target/protocol slices at offset 12 and preserve the close flag at offset `12 + method_length + target_length + protocol_length`.
- Add `tests/java/NativeRequestTest.java` for valid metadata, all three payload contents, close flag, caller buffer position, read-only/direct views, and negative-length rejection; register it in the debug build.
- Log request-correlated Java exception class/message/stack on the async worker failure path and identify executor rejection separately. Diagnostics remain on server stderr; Throwable is not passed through JNI.
- Extend WORK_PROMPT with durable requirements to preserve complete failure output, diagnose the earliest failing stage, and retain exception/OS/JNI context. Update WORK_STATE, BUILD_SYSTEM, JNI_ABI and WORK_LOG.

## Verification

The standalone Java regression check passed on Linux OpenJDK 21: `javac --release 21 -Xlint:all -Werror` followed by `java -ea` printed `CKARTA_NATIVE_REQUEST_OK`. It covers the real byte offsets and valid/invalid metadata cases.

This environment has no MSYS2 UCRT64 shell: `MSYSTEM` and `MINGW_PREFIX` are unset and GCC is `/usr/bin/gcc`. No UCRT64 `make test`, Windows JVM smoke, release build, or PE audit is claimed as passed.

Next gate: run `make clean && make test && make release && make clean` in MSYS2 UCRT64 with Windows JDK 21, then inspect the complete output and exact-head Windows Actions result.
