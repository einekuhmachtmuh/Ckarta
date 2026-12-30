#include "../../c/net/ck_iocp_connection_registry.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void initialize_test_connection(ck_net_connection_t *connection,
		ck_net_runtime_t *runtime)
{
	memset(connection, 0, sizeof(*connection));
	connection->runtime = runtime;
	connection->initialized = 1;
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_connection_t connections[3];
	ck_net_connection_handle_t first_handle;
	ck_net_connection_handle_t second_handle;
	ck_net_connection_handle_t reused_handle;
	ck_net_connection_handle_t rejected_handle;
	ck_net_connection_lease_t first_lease;
	ck_net_connection_lease_t second_lease;
	ck_net_connection_t *retired_connection = NULL;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(connections, 0, sizeof(connections));
	memset(&first_lease, 0, sizeof(first_lease));
	memset(&second_lease, 0, sizeof(second_lease));

	assert(ck_net_runtime_init(&runtime) == 0);
	initialize_test_connection(&connections[0], &runtime);
	initialize_test_connection(&connections[1], &runtime);
	initialize_test_connection(&connections[2], &runtime);
	assert(ck_net_connection_registry_init(&registry, &runtime, 2) == 0);

	assert(ck_net_connection_registry_publish(&registry, &connections[0],
			&first_handle) == 0);
	assert(first_handle.generation != 0);
	assert(ck_net_connection_registry_publish(&registry, &connections[0],
			&rejected_handle) == -ERROR_ALREADY_EXISTS);
	assert(rejected_handle.generation == 0);
	assert(ck_net_connection_registry_publish(&registry, &connections[1],
			&second_handle) == 0);
	assert(ck_net_connection_registry_publish(&registry, &connections[2],
			&rejected_handle) == -ERROR_NOT_ENOUGH_MEMORY);
	assert(rejected_handle.generation == 0);

	assert(ck_net_connection_registry_acquire(&registry, &first_handle,
			&first_lease) == 0);
	assert(first_lease.active);
	assert(first_lease.connection == &connections[0]);
	assert(ck_net_connection_registry_retire(&registry, &first_handle,
			&retired_connection) == -ERROR_BUSY);
	assert(retired_connection == NULL);
	assert(ck_net_connection_registry_acquire(&registry, &first_handle,
			&second_lease) == -ERROR_OPERATION_ABORTED);
	assert(!second_lease.active);
	assert(ck_net_connection_registry_destroy(&registry) == -ERROR_BUSY);

	assert(ck_net_connection_registry_release(&first_lease) == 0);
	assert(ck_net_connection_registry_release(&first_lease)
			== -ERROR_INVALID_PARAMETER);
	assert(ck_net_connection_registry_retire(&registry, &first_handle,
			&retired_connection) == 0);
	assert(retired_connection == &connections[0]);
	assert(ck_net_connection_registry_retire(&registry, &first_handle,
			&retired_connection) == -ERROR_NOT_FOUND);
	assert(retired_connection == NULL);

	assert(ck_net_connection_registry_publish(&registry, &connections[0],
			&reused_handle) == 0);
	assert(reused_handle.slot_index == first_handle.slot_index);
	assert(reused_handle.generation != first_handle.generation);
	assert(ck_net_connection_registry_acquire(&registry, &first_handle,
			&second_lease) == -ERROR_NOT_FOUND);

	assert(ck_net_connection_registry_acquire(&registry, &second_handle,
			&first_lease) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_connection_registry_acquire(&registry, &reused_handle,
			&second_lease) == -WSAESHUTDOWN);
	assert(ck_net_connection_registry_publish(&registry, &connections[2],
			&rejected_handle) == -WSAESHUTDOWN);
	assert(rejected_handle.generation == 0);
	assert(ck_net_connection_registry_release(&first_lease) == 0);

	assert(ck_net_connection_registry_retire(&registry, &second_handle,
			&retired_connection) == 0);
	assert(retired_connection == &connections[1]);
	assert(ck_net_connection_registry_retire(&registry, &reused_handle,
			&retired_connection) == 0);
	assert(retired_connection == &connections[0]);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);

	puts("CKARTA_IOCP_CONNECTION_REGISTRY_OK");
	return 0;
}
