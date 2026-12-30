#!/usr/bin/env bash
set -euo pipefail

fail() {
  printf 'CKARTA_PE_AUDIT_ERROR=%s\n' "$*" >&2
  exit 1
}

if [[ $# -ne 1 ]]; then
  printf 'Usage: bash scripts/audit_pe_dependencies.sh <product.exe>\n' >&2
  exit 2
fi

[[ "${MSYSTEM:-}" == "UCRT64" ]] || fail "MSYSTEM must be UCRT64"
[[ "${MINGW_PREFIX:-}" == "/ucrt64" ]] || fail "MINGW_PREFIX must be /ucrt64"

OBJDUMP="$(command -v objdump || true)"
CYGPATH="$(command -v cygpath || true)"
[[ -n "$OBJDUMP" ]] || fail "UCRT64 objdump is required"
[[ -n "$CYGPATH" ]] || fail "MSYS2 cygpath is required"

WINDOWS_ROOT="${WINDIR:-${SystemRoot:-${SYSTEMROOT:-}}}"
[[ -n "$WINDOWS_ROOT" ]] || fail "WINDIR/SystemRoot is not set"
WINDOWS_ROOT_UNIX="$("$CYGPATH" -au "$WINDOWS_ROOT")"
SYSTEM32="$WINDOWS_ROOT_UNIX/System32"
[[ -d "$SYSTEM32" ]] || fail "Windows System32 directory not found: $SYSTEM32"

PRODUCT_EXE="$("$CYGPATH" -au "$1")"
PRODUCT_DIRECTORY="$(dirname "$PRODUCT_EXE")"
PRODUCT_DIRECTORY_LOWER="$(printf '%s' "$PRODUCT_DIRECTORY" | tr '[:upper:]' '[:lower:]')"
[[ -f "$PRODUCT_EXE" ]] || fail "product executable not found: $PRODUCT_EXE"

audit_root() {
  local root="$1"
  shift
  local -a search_dirs=("$@")
  local -a pending=("$root")
  local -A visited=()
  local index=0
  local image image_key image_imports dependencies dependency dependency_lower
  local directory candidate resolved resolved_lower toolchain_candidate

  printf 'CKARTA_PE_AUDIT_ROOT=%s\n' "$root"

  while (( index < ${#pending[@]} )); do
    image="${pending[$index]}"
    index=$((index + 1))
    image_key="$(printf '%s' "$image" | tr '[:upper:]' '[:lower:]')"
    if [[ -n "${visited[$image_key]:-}" ]]; then
      continue
    fi
    visited["$image_key"]=1

    if ! image_imports="$("$OBJDUMP" -p "$image" 2>&1)"; then
      fail "objdump failed for $image: $image_imports"
    fi

    dependencies="$(printf '%s\n' "$image_imports" |
      awk '$1 == "DLL" && $2 == "Name:" { print $3 }' | sort -fu)"
    [[ -n "$dependencies" ]] || continue

    while IFS= read -r dependency; do
      [[ -n "$dependency" ]] || continue
      dependency_lower="$(printf '%s' "$dependency" | tr '[:upper:]' '[:lower:]')"

      case "$dependency_lower" in
        msys-2.0.dll|cygwin1.dll|libwinpthread.dll|libwinpthread-*.dll)
          fail "$image imports forbidden compatibility runtime: $dependency"
          ;;
        api-ms-win-*.dll|ext-ms-win-*.dll)
          printf 'CKARTA_PE_AUDIT_API_SET image=%s dll=%s\n' "$image" "$dependency"
          continue
          ;;
      esac

      resolved=""
      for directory in "${search_dirs[@]}"; do
        candidate="$directory/$dependency"
        if [[ -f "$candidate" ]]; then
          resolved="$candidate"
          break
        fi
      done

      if [[ -z "$resolved" ]]; then
        toolchain_candidate="$MINGW_PREFIX/bin/$dependency"
        if [[ -f "$toolchain_candidate" ]]; then
          fail "$image requires $dependency from the UCRT64 toolchain; package it or remove the dependency"
        fi
        fail "unresolved import $dependency referenced by $image; searched: ${search_dirs[*]}"
      fi

      printf 'CKARTA_PE_AUDIT_IMPORT image=%s dll=%s resolved=%s\n' \
        "$image" "$dependency" "$resolved"

      resolved_lower="$(printf '%s' "$resolved" | tr '[:upper:]' '[:lower:]')"
      case "$dependency_lower" in
        libcrypto-4-x64.dll|libssl-4-x64.dll)
          case "$resolved_lower" in
            "$PRODUCT_DIRECTORY_LOWER/"*)
              printf 'CKARTA_PE_AUDIT_EXTERNAL_LEAF image=%s dll=%s resolved=%s policy=app-local\n' \
                "$image" "$dependency" "$resolved"
              continue
              ;;
            *)
              fail "OpenSSL runtime DLL must resolve from the executable directory: $dependency"
              ;;
          esac
          ;;
      esac

      case "$resolved_lower" in
        "$(printf '%s' "$SYSTEM32" | tr '[:upper:]' '[:lower:]')/"*)
          ;;
        *)
          pending+=("$resolved")
          ;;
      esac
    done <<< "$dependencies"
  done

  printf 'CKARTA_PE_AUDIT_ROOT_OK=%s\n' "$root"
}

# The executable uses the normal application-directory/System32 search scope.
audit_root "$PRODUCT_EXE" "$(dirname "$PRODUCT_EXE")" "$SYSTEM32"

# Verify the Windows PE mitigation bits on the Ckarta executable itself.
PRODUCT_HEADERS="$("$OBJDUMP" -p "$PRODUCT_EXE" 2>&1)" ||
  fail "objdump could not inspect product PE headers"
DLL_CHARACTERISTICS="$(printf '%s\n' "$PRODUCT_HEADERS" |
  awk '$1 == "DllCharacteristics" && !found { print $2; found = 1 }')"
if [[ "$DLL_CHARACTERISTICS" == 0x* || "$DLL_CHARACTERISTICS" == 0X* ]]; then
  DLL_CHARACTERISTICS="${DLL_CHARACTERISTICS:2}"
fi
[[ "$DLL_CHARACTERISTICS" =~ ^[0-9a-fA-F]+$ ]] ||
  fail "product PE DllCharacteristics is missing or unrecognized"
DLL_FLAGS=$((16#$DLL_CHARACTERISTICS))
(( (DLL_FLAGS & 0x0020) != 0 )) ||
  fail "product PE is missing HIGH_ENTROPY_VA"
(( (DLL_FLAGS & 0x0040) != 0 )) ||
  fail "product PE is missing DYNAMIC_BASE"
(( (DLL_FLAGS & 0x0100) != 0 )) ||
  fail "product PE is missing NX_COMPAT"
printf 'CKARTA_PE_MITIGATIONS_OK flags=%s required=HIGH_ENTROPY_VA,DYNAMIC_BASE,NX_COMPAT\n' \
  "$DLL_CHARACTERISTICS"

# JDK modules are loaded dynamically by the smoke runtime and are outside this PE audit.
# OpenSSL DLLs are staged and load-tested separately; their own imports are not traversed.
printf 'CKARTA_PE_IMPORT_CLOSURE_OK roots=1\n'
