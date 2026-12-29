# Last Work Report — repair typed JNI Invocation pointer

Date: 2026-12-29
Branch: UCRT64-dev

## User-reported failure

The UCRT64 compiler reported that `ck_runtime_t` had no member `create_java_vm` at the function-pointer size assertion, pointer copy, unload, and JVM creation call sites.

## Diagnosis

`ck_jni_runtime.c` consistently treats `create_java_vm` as per-runtime state: it receives the address from `GetProcAddress`, calls it to create the JVM, and clears it during unload. The corresponding `struct ck_runtime` declaration in `ck_jni_runtime.h` omitted the member. Removing those uses or introducing a process-global pointer would break the existing runtime ownership model.

OpenJDK 21.0.8-ga declares `JNI_CreateJavaVM(JavaVM **pvm, void **penv, void *args)` with `JNICALL`; its Windows `jni_md.h` defines `JNICALL` as `__stdcall`. The Ckarta function-pointer typedef now matches that signature and calling convention.

A further static inspection found a separate build-script defect: `scripts/build.sh` defined `JAVAC`/`JAVA` but referenced undefined `JAVAC_WIN`/`JAVA_WIN` later. With `set -u`, those references would abort the build after the native compile stage.

## Changes

- Added `ck_jni_create_java_vm_fn_t` and the `create_java_vm` member to `ck_runtime_t`.
- Invalidated the function pointer before releasing the JVM module.
- Corrected all Java compiler/launcher references to use the variables actually defined by the build script.
- Updated BUILD_SYSTEM, THREAD_MODEL and WORK_STATE to describe the function-pointer type, ownership and lifetime; appended WORK_LOG and replaced this report.

## Verification

Static source and document inspection only. This environment has no MSYS2 UCRT64 compiler or Windows runtime. No compile, native/Java tests, JVM bootstrap, release build, or PE dependency audit is claimed as successful.

The Windows Actions workflow must run against this exact commit. The next local verification is `make clean && make test` in an MSYS2 UCRT64 shell with Windows JDK 21. If `make test` reports another failure, preserve the full output beginning with the first failing command.
