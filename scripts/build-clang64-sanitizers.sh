#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
cd -- "$ROOT"

fail() {
  printf 'CKARTA_SANITIZER_ERROR=%s\n' "$*" >&2
  exit 1
}

[[ $# -eq 0 ]] || fail "this script takes no arguments"
[[ "${MSYSTEM:-}" == "CLANG64" ]] ||
  fail "run from the MSYS2 CLANG64 shell (MSYSTEM=CLANG64)"
[[ "${MINGW_PREFIX:-}" == "/clang64" ]] ||
  fail "MINGW_PREFIX must be /clang64"

CLANG="$(command -v clang || true)"
[[ -n "$CLANG" ]] || fail "CLANG64 clang is missing"
CLANG_UNIX="$(cygpath -au "$CLANG")"
case "$CLANG_UNIX" in
  /clang64/bin/clang|/clang64/bin/clang.exe) ;;
  *) fail "clang must come from /clang64/bin, found $CLANG_UNIX" ;;
esac

CLANG_TARGET="$("$CLANG" -dumpmachine)"
[[ "$CLANG_TARGET" == "x86_64-w64-windows-gnu" ]] ||
  fail "expected the CLANG64 Windows x64 GNU target, found $CLANG_TARGET"

RESOURCE_DIR="$("$CLANG" --print-resource-dir)"
[[ -f "$MINGW_PREFIX/bin/libclang_rt.asan_dynamic-x86_64.dll" ]] ||
  fail "CLANG64 AddressSanitizer dynamic runtime DLL is missing"
[[ -f "$RESOURCE_DIR/lib/windows/libclang_rt.asan_dynamic-x86_64.dll.a" ]] ||
  fail "CLANG64 AddressSanitizer import library is missing"
[[ -f "$RESOURCE_DIR/lib/windows/libclang_rt.asan_dynamic_runtime_thunk-x86_64.a" ]] ||
  fail "CLANG64 AddressSanitizer runtime thunk is missing"
[[ -f "$RESOURCE_DIR/lib/windows/libclang_rt.ubsan_standalone-x86_64.a" ]] ||
  fail "CLANG64 UndefinedBehaviorSanitizer runtime is missing"

[[ -f "$MINGW_PREFIX/bin/libssl-4-x64.dll" ]] ||
  fail "CLANG64 OpenSSL libssl runtime DLL is missing"
[[ -f "$MINGW_PREFIX/bin/libcrypto-4-x64.dll" ]] ||
  fail "CLANG64 OpenSSL libcrypto runtime DLL is missing"

JAVA_HOME_INPUT="${JAVA_HOME:-}"
[[ -n "$JAVA_HOME_INPUT" ]] || fail "JAVA_HOME must identify a Windows x64 JDK 21"
JAVA_HOME_UNIX="$(cygpath -au "$JAVA_HOME_INPUT")"
[[ -f "$JAVA_HOME_UNIX/include/jni.h" ]] ||
  fail "missing Windows JDK JNI header: $JAVA_HOME_UNIX/include/jni.h"
[[ -f "$JAVA_HOME_UNIX/include/win32/jni_md.h" ]] ||
  fail "missing Windows JDK JNI platform header: $JAVA_HOME_UNIX/include/win32/jni_md.h"
JAVAC="$JAVA_HOME_UNIX/bin/javac.exe"
[[ -f "$JAVAC" ]] || fail "missing Windows JDK 21 javac.exe: $JAVAC"
[[ -f "$JAVA_HOME_UNIX/bin/server/jvm.dll" ]] ||
  fail "missing Windows JDK 21 JVM library: $JAVA_HOME_UNIX/bin/server/jvm.dll"
JAVAC_VERSION="$("$JAVAC" -version 2>&1)"
[[ "$JAVAC_VERSION" == "javac 21"* ]] ||
  fail "expected Windows JDK 21, found: $JAVAC_VERSION"

BUILD_ROOT="$ROOT/build/clang64-sanitizer"
TEST_DIR="$BUILD_ROOT/tests"
JAVA_TEST_DIR="$BUILD_ROOT/java-test-classes"
JAVA_TEST_DIR_WIN="$(cygpath -am "$JAVA_TEST_DIR")"
[[ ! -L "$ROOT/build" ]] || fail "repository build/ must not be a symlink"
[[ ! -L "$BUILD_ROOT" ]] || fail "sanitizer build directory must not be a symlink"
rm -rf -- "$BUILD_ROOT"
mkdir -p "$TEST_DIR" "$JAVA_TEST_DIR"

export PATH="$MINGW_PREFIX/bin:$PATH"
export ASAN_OPTIONS="detect_leaks=0:halt_on_error=1"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"

printf 'CKARTA_SANITIZER_TOOLCHAIN=%s\n' "$("$CLANG" --version | head -n 1)"
printf 'CKARTA_SANITIZER_TARGET=%s\n' "$CLANG_TARGET"
printf 'CKARTA_SANITIZER_RESOURCE_DIR=%s\n' "$RESOURCE_DIR"
printf 'CKARTA_SANITIZER_JDK=%s\n' "$JAVAC_VERSION"
pacman -Q mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-compiler-rt \
  mingw-w64-clang-x86_64-lld mingw-w64-clang-x86_64-openssl

COMMON_FLAGS=(
  -std=c11
  -Wall -Wextra -Wpedantic -Werror
  -fstack-protector-strong
  -D_WIN32_WINNT=0x0A00
  -DNTDDI_VERSION=0x0A000003
  -DWIN32_LEAN_AND_MEAN
  -DUNICODE -D_UNICODE
  -O1 -g3
  -fno-omit-frame-pointer
  -fno-optimize-sibling-calls
  -fno-inline-functions
  -fsanitize=address,undefined
  -fno-sanitize-recover=undefined
  -I"$JAVA_HOME_UNIX/include"
  -I"$JAVA_HOME_UNIX/include/win32"
)

BASE_LINK_FLAGS=(
  -fuse-ld=lld
  -fsanitize=address,undefined
  -fno-sanitize-recover=undefined
  -lmswsock
  -lws2_32
)

compile_test() {
  local name="$1"
  local source
  local test_has_tls=0
  local -a test_link_flags
  shift

  for source in "$@"; do
    [[ -f "$source" ]] || fail "missing source for $name: $source"
    case "$source" in
      c/tls/*.c) test_has_tls=1 ;;
    esac
  done

  test_link_flags=("${BASE_LINK_FLAGS[@]}")
  if [[ "$test_has_tls" == "1" ]]; then
    test_link_flags+=(-Wl,-Bdynamic -lssl -lcrypto)
  fi

  "$CLANG" "${COMMON_FLAGS[@]}" -DCKARTA_TEST_BUILD "$@" \
    "${test_link_flags[@]}" -o "$TEST_DIR/$name.exe"
  printf 'CKARTA_SANITIZER_BUILD_OK test=%s\n' "$name"
}

"$CLANG" "${COMMON_FLAGS[@]}" tests/sanitizers/sanitizer_runtime_probe.c \
  "${BASE_LINK_FLAGS[@]}" -o "$TEST_DIR/sanitizer-runtime-probe.exe"

run_expected_failure() {
  local sanitizer="$1"
  local expected_text="$2"
  local output="$BUILD_ROOT/$sanitizer-runtime-probe.log"
  local status=0

  if "$TEST_DIR/sanitizer-runtime-probe.exe" "$sanitizer" >"$output" 2>&1; then
    fail "$sanitizer runtime probe unexpectedly exited successfully"
  else
    status=$?
  fi

  if ! grep -Fq "$expected_text" "$output"; then
    cat "$output" >&2
    fail "$sanitizer runtime probe failed without the expected diagnostic: $sanitizer"
  fi

  printf 'CKARTA_SANITIZER_RUNTIME_PROBE_OK sanitizer=%s exit=%s\n' \
    "$sanitizer" "$status"
}

run_expected_failure address "AddressSanitizer: heap-buffer-overflow"
run_expected_failure undefined "signed integer overflow"

JAVA_TEST_SOURCES_WIN=()
for source in \
  "$ROOT/java/org/ckarta/connector/NativeRequest.java" \
  "$ROOT/java/org/ckarta/bootstrap/CkartaRuntime.java" \
  "$ROOT/tests/java/CkartaRuntimeTestSupport.java"; do
  [[ -f "$source" ]] || fail "missing JNI integration Java source: $source"
  JAVA_TEST_SOURCES_WIN+=("$(cygpath -aw "$source")")
done
MSYS2_ARG_CONV_EXCL='*' "$JAVAC" --release 21 -d "$JAVA_TEST_DIR_WIN" \
  "${JAVA_TEST_SOURCES_WIN[@]}"
printf 'CKARTA_SANITIZER_JAVA_BRIDGE_CLASSES_OK release=21 classes=3\n'

compile_test config-load tests/config_load_test.c c/config/ck_config.c
compile_test error tests/error/ck_error_test.c c/error/ck_error.c
compile_test jni-completion-status tests/jni/ck_runtime_completion_test.c \
  c/jni/ck_jni_runtime.c c/jni/ck_request.c c/completion/ck_completion_queue.c \
  c/error/ck_error.c c/http/ck_http_parser.c
compile_test jni-rejection-integration tests/jni/ck_runtime_rejection_integration_test.c \
  c/jni/ck_jni_runtime.c c/jni/ck_request.c c/completion/ck_completion_queue.c \
  c/error/ck_error.c c/http/ck_http_parser.c
compile_test request-lifecycle tests/request_lifecycle_test.c \
  c/jni/ck_request.c c/error/ck_error.c c/http/ck_http_parser.c
compile_test request-error-race tests/error/request_error_race_test.c \
  c/jni/ck_request.c c/error/ck_error.c
compile_test request-failing-state tests/error/request_failing_state_test.c \
  c/jni/ck_request.c c/error/ck_error.c c/http/ck_http_parser.c
compile_test request-terminal-race tests/error/request_terminal_race_test.c \
  c/jni/ck_request.c c/error/ck_error.c
compile_test completion-queue tests/completion/ck_completion_queue_test.c \
  c/completion/ck_completion_queue.c
compile_test iocp-connection-registry tests/net/ck_iocp_connection_registry_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection_registry.c
compile_test iocp-connection-handler tests/net/ck_iocp_connection_handler_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c
compile_test iocp-worker tests/net/ck_iocp_worker_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_worker.c
compile_test iocp-accept-dispatch tests/net/ck_iocp_accept_dispatch_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_connection_registry.c c/net/ck_iocp_worker.c \
  c/net/ck_iocp_accept_dispatch.c
compile_test iocp-connection-consumer tests/net/ck_iocp_connection_consumer_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_connection_registry.c c/net/ck_iocp_worker.c \
  c/net/ck_iocp_accept_dispatch.c c/net/ck_iocp_connection_consumer.c \
  c/net/ck_iocp_http_input.c c/http/ck_http_input.c \
  c/http/ck_http_parser.c c/http/ck_http_chunked.c
compile_test iocp-completion-router tests/net/ck_iocp_completion_router_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_connection_registry.c c/net/ck_iocp_worker.c \
  c/net/ck_iocp_accept_dispatch.c c/net/ck_iocp_connection_consumer.c \
  c/net/ck_iocp_completion_router.c c/net/ck_iocp_http_input.c \
  c/http/ck_http_input.c c/http/ck_http_parser.c c/http/ck_http_chunked.c
compile_test iocp-network-shutdown tests/net/ck_iocp_network_shutdown_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_connection_registry.c c/net/ck_iocp_worker.c \
  c/net/ck_iocp_accept_dispatch.c c/net/ck_iocp_connection_consumer.c \
  c/net/ck_iocp_completion_router.c c/net/ck_iocp_network_shutdown.c \
  c/net/ck_iocp_http_input.c c/http/ck_http_input.c \
  c/http/ck_http_parser.c c/http/ck_http_chunked.c \
  c/net/ck_iocp_tls_transport.c c/net/ck_iocp_tls_http_ingress.c \
  c/http/ck_http_tls_authority.c c/tls/ck_tls_engine.c \
  c/jni/ck_request.c c/error/ck_error.c \
  c/tls/ck_tls_context_set.c c/config/ck_config.c
compile_test iocp-tls-transport tests/net/ck_iocp_tls_transport_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_connection_registry.c c/net/ck_iocp_worker.c \
  c/net/ck_iocp_accept_dispatch.c c/net/ck_iocp_connection_consumer.c \
  c/net/ck_iocp_completion_router.c c/net/ck_iocp_http_input.c \
  c/http/ck_http_input.c c/http/ck_http_parser.c \
  c/http/ck_http_tls_authority.c c/http/ck_http_chunked.c \
  c/net/ck_iocp_tls_transport.c \
  c/net/ck_iocp_tls_http_ingress.c c/net/ck_iocp_tls_http_response_owner.c \
  c/output/ck_http_response.c c/tls/ck_tls_engine.c \
  c/jni/ck_request.c c/error/ck_error.c \
  c/tls/ck_tls_context_set.c c/config/ck_config.c
compile_test iocp-listener tests/net/ck_iocp_listener_test.c \
  c/net/ck_iocp_listener.c c/net/ck_iocp_connection.c \
  c/net/ck_iocp_http_input.c c/net/ck_iocp_http_output.c \
  c/jni/ck_request.c c/error/ck_error.c \
  c/http/ck_http_input.c c/output/ck_http_response.c \
  c/http/ck_http_parser.c c/http/ck_http_chunked.c
compile_test http-parser tests/http/ck_http_parser_test.c c/http/ck_http_parser.c
compile_test http-chunked tests/http/ck_http_chunked_test.c c/http/ck_http_chunked.c
compile_test http-input tests/http/ck_http_input_test.c c/http/ck_http_input.c \
  c/http/ck_http_parser.c c/http/ck_http_chunked.c
compile_test http-request-body tests/http/ck_http_request_body_test.c \
  c/http/ck_http_request_body.c
compile_test http-response tests/output/ck_http_response_test.c \
  c/output/ck_http_response.c
compile_test tls-engine tests/tls/ck_tls_engine_test.c c/tls/ck_tls_engine.c \
  c/tls/ck_tls_context_set.c c/config/ck_config.c
compile_test tls-context-set tests/tls/ck_tls_context_set_test.c \
  c/tls/ck_tls_context_set.c c/tls/ck_tls_engine.c c/config/ck_config.c

run_test() {
  local name="$1"
  shift
  printf 'CKARTA_SANITIZER_TEST_START test=%s\n' "$name"
  "$TEST_DIR/$name.exe" "$@"
  printf 'CKARTA_SANITIZER_TEST_OK test=%s\n' "$name"
}

run_test config-load
run_test error
run_test jni-completion-status
run_test request-lifecycle
run_test request-error-race
run_test request-failing-state
run_test request-terminal-race
run_test completion-queue
run_test iocp-connection-registry
run_test iocp-connection-handler
run_test iocp-listener
run_test iocp-worker
run_test iocp-accept-dispatch
run_test iocp-connection-consumer
run_test iocp-completion-router
run_test iocp-network-shutdown
run_test iocp-tls-transport
run_test http-parser
run_test http-chunked
run_test http-input
run_test http-request-body
run_test http-response
run_test tls-engine
run_test tls-context-set
run_test jni-rejection-integration "$JAVA_TEST_DIR_WIN"

printf 'CKARTA_CLANG64_ASAN_UBSAN_OK target=%s tests=25\n' "$CLANG_TARGET"
printf '%s\n' \
  'CKARTA_SANITIZER_SCOPE=24 instrumented standalone native C tests plus one instrumented native JNI integration executable using Windows JDK 21; Java bytecode and HotSpot/JVM, OpenSSL and Windows system DLLs are not instrumented; no product build or full Java unit suite; leak detection disabled; TSan not run'
