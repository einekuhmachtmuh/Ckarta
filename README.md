# Ckarta

Ckarta is a C data-plane / Java Servlet project targeting **Windows x64 with MSYS2 UCRT64 only**. The target application API is Jakarta Servlet 6.1; the current repository is not a Servlet 6.1 TCK-certified container or a production-ready web server.

## Work entry

For a new session, follow this order:

1. Read [`WORKING_RULES`](WORKING_RULES).
2. Read [`docs/WORK_PROMPT.txt`](docs/WORK_PROMPT.txt).
3. Read [`docs/DOCUMENT_MAP.md`](docs/DOCUMENT_MAP.md) and [`docs/WORK_STATE.md`](docs/WORK_STATE.md).
4. Read only the canonical specialist documents selected by the map.

The Git branch, source tree, tests and latest CI are authoritative. The work state is a summary, not a change log.

## Build

The build implementation is [`scripts/build.sh`](scripts/build.sh):

```bash
bash scripts/build.sh debug
bash scripts/build.sh release
bash scripts/build.sh clean
```

The root Makefile provides compatibility aliases: `make debug`, `make test`, `make release`, and `make clean`. Toolchain, test inventory, PE audit and deployment-probe boundaries are documented in [`docs/BUILD_SYSTEM.md`](docs/BUILD_SYSTEM.md).

## Current implementation boundary

The executable `c/core/main.c` currently exercises configuration loading, pre-JVM OpenSSL server-context preparation, JVM bootstrap, JNI request dispatch and the software-completion queue. Separate Windows components have their own tests: Winsock listener/connection ownership, AcceptEx dispatch, IOCP workers and shared router, HTTP ingress/egress adapters, TLS session/IOCP transport, and retryable network-stack shutdown.

Those network components are **not started by the executable's `main()`**. The main path only prepares a TLS `SSL_CTX`; it does not open a listener, accept TLS connections or establish authenticated peer identity. Before using the default `conf/ckarta.conf`, provision a PEM certificate chain at `conf/tls/server-chain.pem` and its matching unencrypted PEM private key at `conf/tls/server-key.pem` (or edit the paths). Do not use `tests/tls/fixtures/` credentials. `-t`/`-T` load and validate the pair before exit; `-T` redacts the private-key path. Production listener activation, the HTTP-to-Servlet request/response path, peer-certificate authentication and coordinated process/JVM shutdown remain pending. A successful component test must not be read as end-to-end server integration.

Use [`docs/WORK_STATE.md`](docs/WORK_STATE.md) for the current boundary and open gates; use the specialist owners in the document map for contracts and implementation details.

## Fixed reference baselines

The pinned Nginx, Tomcat, OpenJDK, normative specification and official API sources are listed in [`docs/REFERENCE_SOURCES.md`](docs/REFERENCE_SOURCES.md). Reference implementations are research evidence, not substitutes for normative specifications.
