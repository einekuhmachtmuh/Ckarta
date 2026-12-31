# Last Work Report

## Slice

Required TLS server credential configuration and pre-JVM OpenSSL server-context preparation.

## Baseline and commits

- Branch: \`UCRT64-dev\`
- Parent before slice: \`ef28d19a25f75f25156eed98e54c4c57c9016723\`
- Code/test commit: \`7855f9251894e0a1812cfe3dc86b902671030e28\`
- C indentation correction: \`0e615a58abc38468f21ad66fb1c0a78e5ca79ed5\`
- The exact code/test HEAD above passed Windows UCRT64 workflow [#1348 / ID 52927468608](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52927468608).

## Implementation

- Added the required \`tls_certificate_chain\` / \`tls_private_key\` directive pair.
- Extended the transactional configuration snapshot clone/destroy/rollback for both owned path strings and their configured flags.
- Reject missing or partial TLS credential pairs before committing the configuration.
- Prepare OpenSSL \`SSL_CTX\` in \`main()\` before JVM bootstrap; \`-t\` and \`-T\` validate actual PEM/key material and local leaf certificate validity. Fail closed on missing, malformed or mismatched material. \`-T\` redacts the private-key path.
- Added unit rollback tests and a main-level mismatched-key check that verifies failure before JVM startup.
- Test-only PEM credentials are used only by the build-generated smoke configuration. The tracked default config points to operator-provisioned files under \`conf/tls/\`.

## Verification

Exact-head UCRT64/JDK 21 workflow #1348 completed successfully:

- Environment verification: passed.
- Debug build and native/Java test suite: passed.
- \`CKARTA_CONFIG_LOAD_TRANSACTION_OK\`, \`CKARTA_TLS_CONFIG_FAIL_CLOSED_OK\`, and \`CKARTA_TLS_CONFIGURATION_OK\`: each appeared exactly once.
- Debug and Release \`CKARTA_BUILD_OK\` markers: each appeared exactly once.
- Release build, clean-generated-build and post-job cleanup: passed.

The initial code commit's first workflow attempt failed because one C indentation character sequence was emitted literally as backslash-plus-\`t\`; the correction is isolated in commit \`0e615a58abc38468f21ad66fb1c0a78e5ca79ed5\`, which is the exact HEAD verified by #1348.

## Security and upstream review

- Nginx separates server certificate loading from client trust, mTLS, CRL and OCSP configuration; Tomcat similarly separates server certificate/key material from client trust configuration. Ckarta keeps these responsibilities separate.
- Nginx security-advisory history was reviewed for TLS 1.3 keepalive, early-data and SNI/client-certificate policy. These are regression prompts, not claims that Ckarta is vulnerable.
- No HTTP parser/framing code changed (RFC 9112 implementation review not applicable to this slice). No Java/JNI/JVM semantics changed (OpenJDK source trace not applicable).

## Explicit limits

- This prepares a TLS server context only; it does not start a socket/listener or complete a handshake.
- Peer trust, mTLS, SAN/reference-identity policy, revocation, SNI/HTTP authority binding, key ACL/renewal and production network ownership remain pending.
- No local MSYS2 UCRT64 execution was performed from this environment; the remote Windows UCRT64 CI is the actual test evidence.
- The remote repository cannot reveal the user's uncommitted local working tree.
