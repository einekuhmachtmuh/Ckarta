# Ckarta UCRT64 Working Tree

Product target: Windows x64 / MSYS2 UCRT64 only.

## Root

- `WORKING_RULES`、`README.md`、`docs/`：規則、入口、專題合約與工作狀態。
- `scripts/build.sh`：唯一 build implementation。
- `Makefile`：only compatibility aliases to build.sh。
- `.github/workflows/build-smoke.yml`：Windows 2022/UCRT64/JDK 21 CI。
- `conf/`：startup configuration.
- `third_party/nginx`、`third_party/tomcat`：pinned upstream source references.
- `c/`、`java/`、`tests/`：native C、Java semantics、UCRT64-compatible tests.

## Native C

- `core/`：C main、config、JVM smoke orchestration。
- `config/`、`error/`：portable configuration/error modules。
- `jni/`：JNI request descriptor/runtime；runtime 使用 Windows JDK 21 jvm.dll。
- `completion/`：bounded software completion ring + dedicated IOCP notification。
- `http/`：HTTP parser、chunked framing、input/body FIFO。
- `output/`：transport-independent response transaction/header serialization。
- TLS/proxy/static/cache/limit/logging 等為後續 subsystem。

POSIX socket/event/readiness transport、reader/writer、Linux connection registry glue 已移除；Winsock network replacement 尚未實作。

## Java

Java source includes bootstrap/runtime、native request facade、bounded async executor、AsyncContext semantic core、Servlet 6.1 adapters/prototypes。Presence of a prototype does not imply a complete Servlet container or TCK compatibility.

## Tests

Current test set: config/error/request lifecycle; Win32 request races; IOCP software completion queue; HTTP parser/chunked/input/body/response; Java AsyncContext/Servlet async semantics; JNI/JVM smoke executable.

No local UCRT64 compiler/runtime was available in this editing session. Do not claim test success until the Windows workflow actually executes for the current HEAD.
