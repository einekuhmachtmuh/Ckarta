# Ckarta Windows Completion Delivery Contract

## 1. Decision

UCRT64-dev is Windows-only. Windows I/O and internal completion delivery use one IOCP completion queue per selected worker/shard topology. Linux eventfd/epoll research is historical only and is not a product requirement.

## 2. Native delivery path

```
Java executor completion
→ JNI native publisher
→ bounded C completion queue (release publication)
→ PostQueuedCompletionStatus
→ GetQueuedCompletionStatusEx batch
→ drain bounded completion records
→ validate request/owner generation
→ route terminal transition
```

Socket I/O completions and application-defined packets may share an IOCP. Every packet must have an explicit type and stable identity. Do not encode arbitrary raw pointers into completion keys or OVERLAPPED fields without a documented lifetime guarantee.

## 3. Queue publication and wakeup

The producer must fully initialize a completion record before publishing it to the bounded queue. The queue's C11 atomic protocol provides the required release/acquire ordering; IOCP notification is a wakeup mechanism, not a substitute for the queue's memory-order proof.

Coalescing is permitted only if the implementation proves:
- a non-empty queue cannot remain permanently unwoken;
- a consumer drains until the queue is empty or its budget is exhausted;
- a producer racing with the consumer's empty transition either observes an armed wakeup or posts another packet;
- queue-full behavior is explicit and never silently drops a terminal completion.

## 4. Batching and optimization

Use GetQueuedCompletionStatusEx to consume multiple packets per wait. A bounded dequeue/dispatch budget must balance throughput and control/shutdown responsiveness. Measure batch size, wakeups per completion, JNI crossings, queue contention, allocation rate, CPU, and tail latency.

Do not claim IOCP is inherently faster than another model; performance depends on workload, concurrency, batching, and operation lifetime.

## 5. Shutdown

Shutdown must prevent new publishers, wake blocked workers, drain already-published records, resolve outstanding I/O completions, and join workers before destroying queues or runtime state. A shutdown packet is not permission to abandon earlier packets.

## 6. Verification

Test queue saturation, concurrent producers, coalesced wakeups, no lost wakeup, duplicate/late completion, generation mismatch, cancellation, and shutdown under load. Include Windows JNI integration tests. Linux eventfd behavior is not accepted as evidence for this contract.
