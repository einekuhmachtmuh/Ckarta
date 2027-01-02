#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
cd -- "$ROOT"
BUILD_ROOT="$ROOT/build"
MODE="${1:-}"

fail() {
  printf 'CKARTA_BUILD_ERROR=%s\n' "$*" >&2
  exit 1
}

usage() {
  printf 'Usage: bash scripts/build.sh {debug|release|clean}\n' >&2
  exit 2
}

[[ $# -eq 1 ]] || usage
case "$MODE" in
  debug|release) ;;
  clean)
    [[ ! -L "$BUILD_ROOT" ]] || fail "refusing to clean a symlinked build directory"
    if [[ -e "$BUILD_ROOT" ]]; then
      [[ "$(cd -- "$ROOT" && pwd -P)/build" == "$BUILD_ROOT" ]] ||
        fail "build directory did not resolve to repository build/"
      rm -rf -- "$BUILD_ROOT"
    fi
    exit 0
    ;;
  *) usage ;;
esac

[[ ! -L "$BUILD_ROOT" ]] || fail "build directory must not be a symlink"
[[ "${MSYSTEM:-}" == "UCRT64" ]] ||
  fail "run from the MSYS2 UCRT64 shell (MSYSTEM=UCRT64); this is not a POSIX/Linux build"
[[ "${MINGW_PREFIX:-}" == "/ucrt64" ]] ||
  fail "MINGW_PREFIX must be /ucrt64"

GCC="$(command -v gcc || true)"
[[ -n "$GCC" ]] || fail "UCRT64 GCC is missing; install mingw-w64-ucrt-x86_64-gcc"
GCC_UNIX="$(cygpath -au "$GCC")"
case "$GCC_UNIX" in
  /ucrt64/bin/gcc|/ucrt64/bin/gcc.exe) ;;
  *) fail "gcc must come from /ucrt64/bin, found $GCC_UNIX" ;;
esac
[[ "$("$GCC" -dumpmachine)" == "x86_64-w64-mingw32" ]] ||
  fail "GCC target must be x86_64-w64-mingw32"

OBJDUMP="$(command -v objdump || true)"
CURL="$(command -v curl || true)"
SHA256SUM="$(command -v sha256sum || true)"
[[ -n "$OBJDUMP" ]] || fail "UCRT64 objdump is required"
[[ -n "$CURL" && -n "$SHA256SUM" ]] || fail "curl and sha256sum are required"

JAVA_HOME_INPUT="${JAVA_HOME:-}"
[[ -n "$JAVA_HOME_INPUT" ]] || fail "JAVA_HOME must identify a Windows x64 JDK 21"
JAVA_HOME_UNIX="$(cygpath -au "$JAVA_HOME_INPUT")"
JAVAC="$JAVA_HOME_UNIX/bin/javac.exe"
JAVA="$JAVA_HOME_UNIX/bin/java.exe"
[[ -f "$JAVA_HOME_UNIX/include/jni.h" ]] ||
  fail "missing $JAVA_HOME_UNIX/include/jni.h"
[[ -f "$JAVA_HOME_UNIX/include/win32/jni_md.h" ]] ||
  fail "missing $JAVA_HOME_UNIX/include/win32/jni_md.h; JAVA_HOME must point to a Windows JDK, not a Linux JDK"
[[ -f "$JAVA_HOME_UNIX/bin/server/jvm.dll" ]] ||
  fail "missing $JAVA_HOME_UNIX/bin/server/jvm.dll"
[[ -f "$JAVA_HOME_UNIX/bin/javac.exe" && -f "$JAVA_HOME_UNIX/bin/java.exe" ]] ||
  fail "JAVA_HOME does not contain Windows javac.exe and java.exe"
JAVAC_VERSION="$("$JAVAC" -version 2>&1)"
[[ "$JAVAC_VERSION" == "javac 21"* ]] ||
  fail "expected Windows JDK 21, found: $JAVAC_VERSION"
export JAVA_HOME="$(cygpath -aw "$JAVA_HOME_UNIX")"

SERVLET_API_VERSION="6.1.0"
SERVLET_API_SHA256="8a31f465f3593bf2351531a5c952014eb839da96a605b5825b93dd54714c48c4"
DEPS_DIR="$BUILD_ROOT/deps"
SERVLET_API_JAR="$DEPS_DIR/jakarta.servlet-api-$SERVLET_API_VERSION.jar"
mkdir -p "$DEPS_DIR"
if [[ ! -f "$SERVLET_API_JAR" ]]; then
  TMP_JAR="$SERVLET_API_JAR.tmp"
  trap 'rm -f -- "$TMP_JAR"' EXIT
  "$CURL" --fail --location --silent --show-error \
    "https://repo1.maven.org/maven2/jakarta/servlet/jakarta.servlet-api/$SERVLET_API_VERSION/jakarta.servlet-api-$SERVLET_API_VERSION.jar" \
    -o "$TMP_JAR"
  printf '%s  %s\n' "$SERVLET_API_SHA256" "$TMP_JAR" |
    "$SHA256SUM" --check --status - || fail "Jakarta Servlet API checksum mismatch"
  mv -- "$TMP_JAR" "$SERVLET_API_JAR"
  trap - EXIT
fi
printf '%s  %s\n' "$SERVLET_API_SHA256" "$SERVLET_API_JAR" |
  "$SHA256SUM" --check --status - || fail "cached Jakarta Servlet API checksum mismatch"

MODE_DIR="$BUILD_ROOT/$MODE"
BIN_DIR="$MODE_DIR/bin"
CLASS_DIR="$MODE_DIR/classes"
mkdir -p "$BIN_DIR" "$CLASS_DIR"
CLASS_DIR_WIN="$(cygpath -am "$CLASS_DIR")"
SERVLET_API_WIN="$(cygpath -am "$SERVLET_API_JAR")"

if [[ "$MODE" == "debug" ]]; then
  OPT_FLAGS=(-O0 -g3 -DCKARTA_DEBUG)
else
  OPT_FLAGS=(-O2 -DNDEBUG)
fi

COMMON_FLAGS=(
  -std=c11
  -Wall -Wextra -Wpedantic -Werror
  -fstack-protector-strong
  -D_WIN32_WINNT=0x0A00
  -DNTDDI_VERSION=0x0A000003
  -DWIN32_LEAN_AND_MEAN
  -DUNICODE -D_UNICODE
  -I"$JAVA_HOME_UNIX/include"
  -I"$JAVA_HOME_UNIX/include/win32"
  "${OPT_FLAGS[@]}"
)
LINK_FLAGS=(-static-libgcc -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat -lmswsock -lws2_32)

# OpenSSL is a shared-DLL runtime dependency. Keep its import closure app-local
# rather than allowing the executable to depend on the developer's UCRT64 PATH.
stage_openssl_runtime() {
  local image="$1"
  local require_tls="${2:-0}"
  local imports
  local has_crypto=0
  local has_ssl=0
  local dll source destination

  imports="$("$OBJDUMP" -p "$image" 2>&1)" ||
    fail "objdump failed while checking OpenSSL imports in $image"
  grep -Eiq 'DLL Name:[[:space:]]*libcrypto-4-x64\.dll' <<<"$imports" && has_crypto=1
  grep -Eiq 'DLL Name:[[:space:]]*libssl-4-x64\.dll' <<<"$imports" && has_ssl=1

  if [[ "$require_tls" == "1" && "$has_ssl" != "1" ]]; then
    fail "TLS sources were selected but the OpenSSL libssl shared-DLL import was not found in $image"
  fi
  # Stage libcrypto even when it is only a transitive import of libssl.
  if [[ "$has_crypto" != "1" && "$has_ssl" != "1" && "$require_tls" != "1" ]]; then
    return 0
  fi

  for dll in libcrypto-4-x64.dll libssl-4-x64.dll; do
    source="$MINGW_PREFIX/bin/$dll"
    destination="$(dirname "$image")/$dll"
    [[ -f "$source" ]] || fail "required OpenSSL runtime DLL is missing: $source"
    cp -f -- "$source" "$destination" ||
      fail "could not stage OpenSSL runtime DLL: $destination"
    cmp -s -- "$source" "$destination" ||
      fail "staged OpenSSL runtime DLL differs from UCRT64 package: $dll"
    printf 'CKARTA_OPENSSL_DLL_STAGED image=%s dll=%s source=%s\n' \
      "$image" "$dll" "$source"
  done
}

PRODUCT_SOURCES=(
  c/core/main.c
  c/config/ck_config.c
  c/error/ck_error.c
  c/jni/ck_request.c
  c/jni/ck_jni_runtime.c
  c/completion/ck_completion_queue.c
  c/net/ck_iocp_listener.c
  c/net/ck_iocp_connection.c
  c/net/ck_iocp_connection_registry.c
  c/net/ck_iocp_worker.c
  c/net/ck_iocp_accept_dispatch.c
  c/net/ck_iocp_connection_consumer.c
  c/net/ck_iocp_tls_transport.c
  c/net/ck_iocp_tls_http_ingress.c
  c/net/ck_iocp_tls_http_response_owner.c
  c/net/ck_iocp_completion_router.c
  c/net/ck_iocp_network_shutdown.c
  c/net/ck_iocp_http_input.c
  c/net/ck_iocp_http_output.c
  c/http/ck_http_parser.c
  c/http/ck_http_tls_authority.c
  c/http/ck_http_chunked.c
  c/http/ck_http_input.c
  c/output/ck_http_response.c
  c/tls/ck_tls_engine.c
  c/tls/ck_tls_context_set.c
)
PRODUCT_HAS_TLS=0
for source in "${PRODUCT_SOURCES[@]}"; do
  case "$source" in
    c/tls/*.c) PRODUCT_HAS_TLS=1 ;;
  esac
done
PRODUCT_LINK_FLAGS=("${LINK_FLAGS[@]}")
if [[ "$PRODUCT_HAS_TLS" == "1" ]]; then
  PRODUCT_LINK_FLAGS+=(-Wl,-Bdynamic -lssl -lcrypto)
fi

PRODUCT_EXE="$BIN_DIR/ckarta.exe"
"$GCC" "${COMMON_FLAGS[@]}" "${PRODUCT_SOURCES[@]}" \
  "${PRODUCT_LINK_FLAGS[@]}" -o "$PRODUCT_EXE"
stage_openssl_runtime "$PRODUCT_EXE" "$PRODUCT_HAS_TLS"

JAVA_SOURCES_WIN=()
while IFS= read -r -d '' source; do
  JAVA_SOURCES_WIN+=("$(cygpath -aw "$source")")
done < <(find "$ROOT/java" -type f -name '*.java' -print0)
(("${#JAVA_SOURCES_WIN[@]}" > 0)) || fail "no Java product sources found"
MSYS2_ARG_CONV_EXCL='*' "$JAVAC" --release 21 -cp "$SERVLET_API_WIN" \
  -d "$CLASS_DIR_WIN" "${JAVA_SOURCES_WIN[@]}"

CONFIG_FILE="$MODE_DIR/ckarta.conf"
CONFIG_FILE_WIN="$(cygpath -am "$CONFIG_FILE")"
TLS_CERTIFICATE_WIN="$(cygpath -am "$ROOT/tests/tls/fixtures/ip-server-cert.pem")"
TLS_PRIVATE_KEY_WIN="$(cygpath -am "$ROOT/tests/tls/fixtures/server-key.pem")"
{
  printf 'class_path "%s;%s";\n' "$CLASS_DIR_WIN" "$SERVLET_API_WIN"
  printf 'tls_certificate_chain "%s";\n' "$TLS_CERTIFICATE_WIN"
  printf 'tls_private_key "%s";\n' "$TLS_PRIVATE_KEY_WIN"
  printf 'tls_server_dns_name "localhost";\n'
  printf 'tls_server_ip_address "127.0.0.1";\n'
  printf 'tls_client_auth "none";\n'
} > "$CONFIG_FILE"

bash "$ROOT/scripts/audit_pe_dependencies.sh" "$PRODUCT_EXE"

if [[ "$MODE" == "debug" ]]; then
  TEST_DIR="$MODE_DIR/tests"
  JAVA_TEST_DIR="$MODE_DIR/java-test-classes"
  mkdir -p "$TEST_DIR" "$JAVA_TEST_DIR"
  JAVA_TEST_DIR_WIN="$(cygpath -am "$JAVA_TEST_DIR")"

  compile_test() {
    local name="$1"
    local source
    local test_has_tls=0
    local -a test_link_flags
    shift
    for source in "$@"; do
      case "$source" in
        c/tls/*.c) test_has_tls=1 ;;
      esac
    done
    test_link_flags=("${LINK_FLAGS[@]}")
    if [[ "$test_has_tls" == "1" ]]; then
      test_link_flags+=(-Wl,-Bdynamic -lssl -lcrypto)
    fi
    "$GCC" "${COMMON_FLAGS[@]}" -DCKARTA_TEST_BUILD "$@" \
      "${test_link_flags[@]}" -o "$TEST_DIR/$name.exe"
    stage_openssl_runtime "$TEST_DIR/$name.exe" "$test_has_tls"
  }

  # Keep the app-local DLL deployment probe independent from TLS engine tests.
  # The probe's direct libssl import pulls libcrypto transitively; staging must
  # still place both DLLs beside the probe before the recursive PE audit.
  OPENSSL_PROBE="$TEST_DIR/openssl-import-probe.exe"
  "$GCC" "${COMMON_FLAGS[@]}" "$ROOT/tests/build/openssl_import_probe.c" \
    "${LINK_FLAGS[@]}" -Wl,-Bdynamic -lssl -lcrypto -o "$OPENSSL_PROBE"
  stage_openssl_runtime "$OPENSSL_PROBE" "0"
  bash "$ROOT/scripts/audit_pe_dependencies.sh" "$OPENSSL_PROBE"
  WINDOWS_ROOT="${WINDIR:-${SystemRoot:-${SYSTEMROOT:-}}}"
  [[ -n "$WINDOWS_ROOT" ]] || fail "WINDIR/SystemRoot is required for the OpenSSL load probe"
  SYSTEM32_UNIX="$(cygpath -au "$WINDOWS_ROOT")/System32"
  PATH="$SYSTEM32_UNIX" "$OPENSSL_PROBE"
  printf 'CKARTA_OPENSSL_APP_LOCAL_LOAD_OK image=%s path_scope=System32\n' "$OPENSSL_PROBE"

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

  JAVA_TEST_SOURCES_WIN=()
  for source in \
    "$ROOT/tests/java/CkartaAsyncContextTest.java" \
    "$ROOT/tests/java/CkartaServletAsyncContextTest.java" \
    "$ROOT/tests/java/CkartaServletRequestAsyncTest.java" \
    "$ROOT/tests/java/NativeRequestTest.java" \
    "$ROOT/tests/java/CkartaRuntimeTest.java" \
    "$ROOT/tests/java/CkartaRuntimeTestSupport.java"; do
    [[ -f "$source" ]] || fail "missing Java test source: $source"
    JAVA_TEST_SOURCES_WIN+=("$(cygpath -aw "$source")")
  done
  JAVA_TEST_CP="$CLASS_DIR_WIN;$SERVLET_API_WIN"
  MSYS2_ARG_CONV_EXCL='*' "$JAVAC" --release 21 -cp "$JAVA_TEST_CP" \
    -d "$JAVA_TEST_DIR_WIN" "${JAVA_TEST_SOURCES_WIN[@]}"

  "$OPENSSL_PROBE"
  "$TEST_DIR/config-load.exe"
  TLS_FAILURE_CONFIG_WIN="$(cygpath -am "$ROOT/tests/config/mismatched-tls.conf")"
  TLS_FAILURE_OUTPUT="$MODE_DIR/tls-config-failure.log"
  if MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$TLS_FAILURE_CONFIG_WIN" -t \
      >"$TLS_FAILURE_OUTPUT" 2>&1; then
    fail "mismatched TLS certificate/key unexpectedly passed configuration validation"
  fi
  grep -Fq 'CKARTA_TLS_CONFIG_ERROR=' "$TLS_FAILURE_OUTPUT" || {
    cat "$TLS_FAILURE_OUTPUT" >&2
    fail "TLS configuration failure did not preserve its diagnostic"
  }
  if grep -Fq 'CKARTA_JAVA_READY' "$TLS_FAILURE_OUTPUT"; then
    fail "JVM started after TLS certificate/key validation failed"
  fi
  printf 'CKARTA_TLS_CONFIG_FAIL_CLOSED_OK\n'

  LISTENER_CONFIG_WIN="$(cygpath -am "$ROOT/tests/config/listener-valid.conf")"
  LISTENER_CONFIG_OUTPUT="$MODE_DIR/listener-config-test.log"
  if ! MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$LISTENER_CONFIG_WIN" -t \
      >"$LISTENER_CONFIG_OUTPUT" 2>&1; then
    cat "$LISTENER_CONFIG_OUTPUT" >&2
    fail "valid listener/vhost configuration failed TLS context preparation"
  fi
  grep -Fq 'CKARTA_TLS_CONTEXT_SET_OK hosts=3' "$LISTENER_CONFIG_OUTPUT" ||
    fail "listener/vhost test did not prepare all TLS contexts"
  grep -Fq 'CKARTA_CONFIG_OK' "$LISTENER_CONFIG_OUTPUT" ||
    fail "listener/vhost test did not complete cleanup"

  LISTENER_DUMP_OUTPUT="$MODE_DIR/listener-config-dump.log"
  if ! MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$LISTENER_CONFIG_WIN" -T \
      >"$LISTENER_DUMP_OUTPUT" 2>&1; then
    cat "$LISTENER_DUMP_OUTPUT" >&2
    fail "valid listener/vhost configuration failed TLS context dump"
  fi
  grep -Fq 'virtual_host_tls_private_key "default4" "[redacted]";' "$LISTENER_DUMP_OUTPUT" ||
    fail "listener/vhost -T did not redact private-key paths"

  LISTENER_PRODUCTION_OUTPUT="$MODE_DIR/listener-production-blocked.log"
  if MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$LISTENER_CONFIG_WIN" \
      >"$LISTENER_PRODUCTION_OUTPUT" 2>&1; then
    fail "listener/vhost production mode unexpectedly started"
  fi
  grep -Fq 'CKARTA_STARTUP_BLOCKED=' "$LISTENER_PRODUCTION_OUTPUT" ||
    fail "listener/vhost production mode did not fail closed"
  if grep -Fq 'CKARTA_JAVA_READY' "$LISTENER_PRODUCTION_OUTPUT"; then
    fail "JVM started before the production listener owner exists"
  fi
  printf 'CKARTA_TLS_CONTEXT_SET_PRODUCTION_BLOCKED_OK\n'

  for invalid_listener_config in listener-invalid-ip-san.conf listener-invalid-dns-san.conf; do
    INVALID_LISTENER_WIN="$(cygpath -am "$ROOT/tests/config/$invalid_listener_config")"
    INVALID_LISTENER_OUTPUT="$MODE_DIR/$invalid_listener_config.log"
    if MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$INVALID_LISTENER_WIN" -t \
        >"$INVALID_LISTENER_OUTPUT" 2>&1; then
      fail "$invalid_listener_config unexpectedly passed TLS context preparation"
    fi
    grep -Fq 'CKARTA_TLS_CONTEXT_SET_ERROR=' "$INVALID_LISTENER_OUTPUT" || {
      cat "$INVALID_LISTENER_OUTPUT" >&2
      fail "$invalid_listener_config did not preserve TLS preparation diagnostics"
    }
    if grep -Fq 'CKARTA_JAVA_READY' "$INVALID_LISTENER_OUTPUT"; then
      fail "JVM started after $invalid_listener_config failed"
    fi
  done
  printf 'CKARTA_TLS_CONTEXT_SET_CONFIG_TESTS_OK\n'

  TLS_CRL_CONFIG_WIN="$(cygpath -am "$ROOT/tests/config/valid.conf")"
  TLS_CRL_OUTPUT="$MODE_DIR/tls-client-crl-config.log"
  if ! MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$TLS_CRL_CONFIG_WIN" -T \
      >"$TLS_CRL_OUTPUT" 2>&1; then
    cat "$TLS_CRL_OUTPUT" >&2
    fail "valid client CRL configuration failed in main -T"
  fi
  grep -Fq 'tls_client_crl "tests/tls/fixtures/client-crl.pem";' "$TLS_CRL_OUTPUT" ||
    fail "main -T did not report the configured client CRL path"
  grep -Fq 'tls_server_dns_name "localhost";' "$TLS_CRL_OUTPUT" ||
    fail "main -T did not report the configured TLS server DNS name"
  printf 'CKARTA_TLS_SERVER_DNS_NAME_CONFIG_OK\n'
  grep -Fq 'tls_server_ip_address "127.0.0.1";' "$TLS_CRL_OUTPUT" ||
    fail "main -T did not report the configured TLS server IP address"
  printf 'CKARTA_TLS_SERVER_IP_ADDRESS_CONFIG_OK\n'
  grep -Fq 'tls_client_verify_depth "1";' "$TLS_CRL_OUTPUT" ||
    fail "main -T did not report the configured client verification depth"
  grep -Fq 'tls_private_key "[redacted]";' "$TLS_CRL_OUTPUT" ||
    fail "main -T did not redact the server private-key path"
  printf 'CKARTA_TLS_CLIENT_CRL_CONFIG_OK\n'
  printf 'CKARTA_TLS_CLIENT_VERIFY_DEPTH_CONFIG_OK\n'
  "$TEST_DIR/error.exe"
  "$TEST_DIR/request-lifecycle.exe"
  "$TEST_DIR/jni-completion-status.exe"
  "$TEST_DIR/request-error-race.exe"
  "$TEST_DIR/request-failing-state.exe"
  "$TEST_DIR/request-terminal-race.exe"
  "$TEST_DIR/completion-queue.exe"
  "$TEST_DIR/iocp-connection-registry.exe"
  "$TEST_DIR/iocp-connection-handler.exe"
  "$TEST_DIR/iocp-listener.exe"
  "$TEST_DIR/iocp-worker.exe"
  "$TEST_DIR/iocp-accept-dispatch.exe"
  "$TEST_DIR/iocp-connection-consumer.exe"
  "$TEST_DIR/iocp-completion-router.exe"
  "$TEST_DIR/iocp-network-shutdown.exe"
  "$TEST_DIR/iocp-tls-transport.exe"
  "$TEST_DIR/http-parser.exe"
  "$TEST_DIR/http-chunked.exe"
  "$TEST_DIR/http-input.exe"
  "$TEST_DIR/http-request-body.exe"
  "$TEST_DIR/http-response.exe"
  "$TEST_DIR/tls-engine.exe"
  "$TEST_DIR/tls-context-set.exe"

  JAVA_TEST_CP_WIN="$JAVA_TEST_DIR_WIN;$CLASS_DIR_WIN;$SERVLET_API_WIN"
  MSYS2_ARG_CONV_EXCL='*' "$TEST_DIR/jni-rejection-integration.exe" "$JAVA_TEST_CP_WIN"
  MSYS2_ARG_CONV_EXCL='*' "$JAVA" -ea -cp "$JAVA_TEST_CP_WIN" \
    org.ckarta.servlet.CkartaAsyncContextTest
  MSYS2_ARG_CONV_EXCL='*' "$JAVA" -ea -cp "$JAVA_TEST_CP_WIN" \
    org.ckarta.servlet.CkartaServletAsyncContextTest
  MSYS2_ARG_CONV_EXCL='*' "$JAVA" -ea -cp "$JAVA_TEST_CP_WIN" \
    org.ckarta.servlet.CkartaServletRequestAsyncTest
  MSYS2_ARG_CONV_EXCL='*' "$JAVA" -ea -cp "$JAVA_TEST_CP_WIN" \
    org.ckarta.connector.NativeRequestTest
  MSYS2_ARG_CONV_EXCL='*' "$JAVA" -ea -cp "$JAVA_TEST_CP_WIN" \
    org.ckarta.bootstrap.CkartaRuntimeTest

  MSYS2_ARG_CONV_EXCL='*' "$PRODUCT_EXE" -c "$CONFIG_FILE_WIN"
fi

printf 'CKARTA_BUILD_OK mode=%s target=x86_64-w64-mingw32 jdk=21\n' "$MODE"
printf 'CKARTA_BUILD_SCOPE=UCRT64 JNI/software-completion smoke, standalone IPv4 IOCP loopback and TLS-ingress tests, OpenSSL TLS session engine; production main/HTTP/Servlet integration pending\n'
