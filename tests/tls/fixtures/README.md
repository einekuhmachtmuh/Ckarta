# TLS test fixtures

All keys and certificates in this directory are generated solely for the
`ck_tls_engine` regression executable. The private keys are test
secrets only, are not associated with any production identity, and MUST NOT
be deployed, reused, or treated as an example of production key management.

`server-cert.pem` is a self-signed ECDSA P-256 certificate for
`localhost` with a test SAN. `server-key.pem` is its
unencrypted test private key. `mismatch-key.pem` is a different
private key used to verify certificate/key mismatch rejection.
`encrypted-key.pem` is an encrypted key used to verify that the
non-interactive server initializer rejects encrypted private keys.
`expired-cert.pem` and `not-yet-valid-cert.pem` use the same test key and
verify that the initializer rejects a leaf certificate outside its validity
period.
