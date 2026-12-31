# Ckarta Thread/JNI Benchmark Plan — UCRT64

This document defines experiments; it does not select a winning topology in advance.

## 0. Current repository disposition

The former `bench/jni/` harness was a Linux/POSIX-only primitive JNI microbenchmark. It depended on `pthread`, `include/linux`, Linux shared-library paths and `-ljvm`; it was not a UCRT64 implementation, was not part of `scripts/build.sh`, and did not model Ckarta request, IOCP, TLS or Servlet work. It and the empty placeholder benchmark directories have been retired rather than presented as supported project tooling.

This file remains the canonical UCRT64 benchmark plan. The repository currently contains no executable benchmark harness and no benchmark result. Add a new harness only when it targets the product platform and measures a defined Ckarta workload; do not treat the removed Linux microbenchmark as performance evidence.

## 1. Candidate models

1. CRT-compatible C worker attaches to the JVM and performs JNI control/submission only; Java executor runs Servlet/application work.
2. C producer publishes to a bounded native queue; a dedicated bridge thread performs JNI invocation.
3. A small JNI bridge-thread pool.

No IOCP worker may run Servlet application code.

## 2. Measurements

Record operation latency, queue wait, JNI invocation time, throughput, p50/p95/p99 latency, CPU utilization, thread count, failed/cancelled operations and allocation/GC data where available.

## 3. Controlled environment

Use Windows x64/MSYS2 UCRT64 and record exact Windows version/build, CPU model/core count, GCC version/target, JDK/Javac version, Ckarta commit, build flags, queue limits, worker count/affinity, workload, request/response sizes, keep-alive behavior and warm-up/measurement intervals.

Do not compare measurements from different Windows builds or materially different runtime configurations as if they were the same experiment.

## 4. Staged workload

First measure low-level JNI invocation and thread attach/detach with fixed primitive arguments. Then use the canonical request descriptor, DirectByteBuffer view, Java executor, completion publication, request lifetime and cancellation paths. Only later add Winsock/IOCP network workload and Servlet semantics.

The current JNI/software-completion smoke target is not a production server benchmark and cannot answer which final worker topology is fastest.

## 5. Upstream and academic context

Tomcat 11.0.25 NioEndpoint and Nginx 1.30.4 worker sources can inform role/ownership questions, but their platform implementations are not copied as Ckarta requirements.

SEDA provides relevant background for bounded stages/queues and overload control: Matt Welsh, David Culler, Eric Brewer, “SEDA: an architecture for well-conditioned, scalable internet services,” ACM SIGOPS Operating Systems Review 35(5), 230–243 (2001), DOI: https://doi.org/10.1145/502059.502057.

The benchmark must still decide empirically; no performance claim follows from choosing IOCP or a particular thread primitive.
