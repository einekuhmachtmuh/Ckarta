#ifndef CKARTA_NET_IOCP_CONNECTION_REGISTRY_H
#define CKARTA_NET_IOCP_CONNECTION_REGISTRY_H

#include "ck_iocp_connection.h"

#include <stdint.h>

typedef struct ck_net_connection_registry
{
	ck_net_runtime_t *runtime;
	void *entries;
	CRITICAL_SECTION lock;
	DWORD capacity;
#if defined(CKARTA_TEST_BUILD)
	/* Gate reached after consumer admission, immediately before registry try-lock. */
	HANDLE test_try_acquire_entered_event;
	HANDLE test_try_acquire_resume_event;
#endif
	int initialized;
} ck_net_connection_registry_t;

/* Handles are opaque lookup identities, not authorization credentials. */
typedef struct ck_net_connection_handle
{
	uint64_t generation;
	DWORD slot_index;
} ck_net_connection_handle_t;

/*
 * A lease pins the connection object, not its pending socket operations.
 * Registry, handle and lease storage must remain valid; lease storage must be
 * zero-initialized and each successful acquisition released exactly once.
 */
typedef struct ck_net_connection_lease
{
	ck_net_connection_registry_t *registry;
	ck_net_connection_t *connection;
	uint64_t generation;
	DWORD slot_index;
	int active;
} ck_net_connection_lease_t;

/*
 * Registry and runtime must be zero-initialized before init. Capacity is fixed
 * for the registry lifetime. Runtime must outlive the registry.
 */
int ck_net_connection_registry_init(ck_net_connection_registry_t *registry,
		ck_net_runtime_t *runtime, DWORD capacity);

/*
 * Publish an initialized connection owned by the same runtime. Publication
 * participates in runtime admission and is rejected after shutdown begins.
 * The registry owns the published pointer until retire returns it.
 */
int ck_net_connection_registry_publish(
		ck_net_connection_registry_t *registry,
		ck_net_connection_t *connection,
		ck_net_connection_handle_t *handle);

/*
 * Acquire enters runtime admission before taking a lease. Once an entry starts
 * retiring, new leases are rejected. Existing leases remain valid until
 * release, including while runtime shutdown is draining.
 */
int ck_net_connection_registry_acquire(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease);
/* Nonblocking lookup; caller must hold runtime admission for this registry. */
int ck_net_connection_registry_try_acquire_admitted(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease);
int ck_net_connection_registry_release(ck_net_connection_lease_t *lease);

/*
 * Retire prevents new acquisitions. If leases remain, returns -ERROR_BUSY and
 * the caller retries after they release. On success, transfers the connection
 * pointer exactly once; socket I/O/results must still be drained through the
 * connection owner's independent lifetime contract before destroy.
 */
int ck_net_connection_registry_retire(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_t **connection);

/* Destroy requires every entry retired and external API-call quiescence. */
int ck_net_connection_registry_destroy(
		ck_net_connection_registry_t *registry);

#endif
