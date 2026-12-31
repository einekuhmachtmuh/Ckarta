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

The `client-crl-*` fixtures use a separate test-only CA. The valid client
certificate is absent from `client-crl.pem`; the revoked client certificate
is listed in it. `expired-client-crl.pem` has an expired validity interval,
while `foreign-client-crl.pem` is a valid CRL issued by an unrelated CA.
`invalid-client-crl.pem` is deliberately malformed. The CRL issuer key is not
stored in the repository. `client-cert.pem` is restricted to TLS Web Client Authentication and is intentionally used to verify that a client-only credential cannot be loaded as the local TLS server certificate. All included client keys and certificates are test
fixtures only and MUST NOT be deployed or reused as production identities.

The `client-depth-*` fixtures form a separate test-only hierarchy: `client-depth-ca.pem`
is the root trust anchor; `client-depth-chain.pem` contains a client leaf followed by
one intermediate CA; and `client-depth-key.pem` is the leaf key. The TLS engine
handshake regression requires depth 0 to reject this chain with
`X509_V_ERR_CERT_CHAIN_TOO_LONG` and depth 1 to accept it. These credentials are
test-only and MUST NOT be deployed or reused as production identities.
