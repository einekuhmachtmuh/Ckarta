#include "ck_iocp_connection_registry.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef enum ck_net_connection_registry_entry_state
{
	CK_NET_REGISTRY_ENTRY_EMPTY = 0,
	CK_NET_REGISTRY_ENTRY_ACTIVE = 1,
	CK_NET_REGISTRY_ENTRY_RETIRING = 2
} ck_net_connection_registry_entry_state_t;

typedef struct ck_net_connection_registry_entry
{
	ck_net_connection_t *connection;
	uint64_t generation;
	LONG lease_count;
	ck_net_connection_registry_entry_state_t state;
} ck_net_connection_registry_entry_t;

static volatile LONG64 ck_net_connection_registry_next_generation;

static ck_net_connection_registry_entry_t *ck_net_connection_registry_entries(
		ck_net_connection_registry_t *registry)
{
	return (ck_net_connection_registry_entry_t *)registry->entries;
}

static int ck_net_connection_registry_next_handle_generation(
		uint64_t *generation)
{
	LONG64 current;

	if (generation == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	current = InterlockedCompareExchange64(
			&ck_net_connection_registry_next_generation, 0, 0);
	for (;;)
	{
		LONG64 next;
		LONG64 observed;

		/* Stop before signed wrap; generation zero is reserved as invalid. */
		if (current < 0 || current == INT64_MAX)
		{
			return -ERROR_ARITHMETIC_OVERFLOW;
		}
		next = current + 1;
		observed = InterlockedCompareExchange64(
				&ck_net_connection_registry_next_generation, next, current);
		if (observed == current)
		{
			*generation = (uint64_t)next;
			return 0;
		}
		current = observed;
	}
}

static int ck_net_connection_registry_resolve_handle(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_registry_entry_t **entry)
{
	ck_net_connection_registry_entry_t *entries;

	if (registry == NULL || !registry->initialized || handle == NULL
			|| entry == NULL || handle->generation == 0
			|| handle->slot_index >= registry->capacity)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	entries = ck_net_connection_registry_entries(registry);
	*entry = &entries[handle->slot_index];
	if ((*entry)->generation != handle->generation
			|| (*entry)->connection == NULL)
	{
		*entry = NULL;
		return -ERROR_NOT_FOUND;
	}
	return 0;
}

int ck_net_connection_registry_init(ck_net_connection_registry_t *registry,
		ck_net_runtime_t *runtime, DWORD capacity)
{
	ck_net_connection_registry_entry_t *entries;
	int result;

	if (registry == NULL || runtime == NULL || !runtime->initialized
			|| capacity == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_runtime_submission_enter(runtime);
	if (result != 0)
	{
		return result;
	}
	entries = (ck_net_connection_registry_entry_t *)calloc(capacity,
			sizeof(*entries));
	if (entries == NULL)
	{
		ck_net_runtime_submission_leave(runtime);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}

	memset(registry, 0, sizeof(*registry));
	InitializeCriticalSection(&registry->lock);
	registry->runtime = runtime;
	registry->entries = entries;
	registry->capacity = capacity;
	registry->initialized = 1;
	ck_net_runtime_submission_leave(runtime);
	return 0;
}

int ck_net_connection_registry_publish(
		ck_net_connection_registry_t *registry,
		ck_net_connection_t *connection,
		ck_net_connection_handle_t *handle)
{
	ck_net_connection_registry_entry_t *entries;
	DWORD slot_index;
	DWORD free_slot = MAXDWORD;
	uint64_t generation = 0;
	int result;

	if (handle != NULL)
	{
		memset(handle, 0, sizeof(*handle));
	}
	if (registry == NULL || !registry->initialized || connection == NULL
			|| !connection->initialized || connection->runtime == NULL
			|| connection->runtime != registry->runtime || handle == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_runtime_submission_enter(registry->runtime);
	if (result != 0)
	{
		return result;
	}

	EnterCriticalSection(&registry->lock);
	entries = ck_net_connection_registry_entries(registry);
	result = 0;
	for (slot_index = 0; slot_index < registry->capacity; slot_index++)
	{
		if (entries[slot_index].connection == connection)
		{
			result = -ERROR_ALREADY_EXISTS;
			break;
		}
		if (free_slot == MAXDWORD
				&& entries[slot_index].state == CK_NET_REGISTRY_ENTRY_EMPTY
				&& entries[slot_index].connection == NULL
				&& entries[slot_index].lease_count == 0)
		{
			free_slot = slot_index;
		}
	}
	if (result == 0)
	{
		if (free_slot == MAXDWORD)
		{
			result = -ERROR_NOT_ENOUGH_MEMORY;
		}
		else
		{
			result = ck_net_connection_registry_next_handle_generation(
					&generation);
			if (result == 0)
			{
				entries[free_slot].connection = connection;
				entries[free_slot].generation = generation;
				entries[free_slot].lease_count = 0;
				entries[free_slot].state = CK_NET_REGISTRY_ENTRY_ACTIVE;
				handle->generation = generation;
				handle->slot_index = free_slot;
			}
		}
	}
	LeaveCriticalSection(&registry->lock);
	ck_net_runtime_submission_leave(registry->runtime);
	return result;
}

int ck_net_connection_registry_acquire(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease)
{
	ck_net_connection_registry_entry_t *entry = NULL;
	int result;

	if (registry == NULL || !registry->initialized || handle == NULL
			|| lease == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (lease->active)
	{
		return -ERROR_BUSY;
	}
	memset(lease, 0, sizeof(*lease));
	result = ck_net_runtime_submission_enter(registry->runtime);
	if (result != 0)
	{
		return result;
	}

	EnterCriticalSection(&registry->lock);
	result = ck_net_connection_registry_resolve_handle(registry, handle,
			&entry);
	if (result == 0)
	{
		if (entry->state == CK_NET_REGISTRY_ENTRY_RETIRING)
		{
			result = -ERROR_OPERATION_ABORTED;
		}
		else if (entry->state != CK_NET_REGISTRY_ENTRY_ACTIVE)
		{
			result = -ERROR_INVALID_DATA;
		}
		else if (entry->lease_count == LONG_MAX)
		{
			result = -ERROR_ARITHMETIC_OVERFLOW;
		}
		else
		{
			entry->lease_count++;
			lease->registry = registry;
			lease->connection = entry->connection;
			lease->generation = entry->generation;
			lease->slot_index = handle->slot_index;
			lease->active = 1;
		}
	}
	LeaveCriticalSection(&registry->lock);
	ck_net_runtime_submission_leave(registry->runtime);
	return result;
}

int ck_net_connection_registry_try_acquire_admitted(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease)
{
	ck_net_connection_registry_entry_t *entry = NULL;
	int result;

	if (registry == NULL || !registry->initialized || handle == NULL
			|| lease == NULL || registry->runtime == NULL
			|| !registry->runtime->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (lease->active)
	{
		return -ERROR_BUSY;
	}
	memset(lease, 0, sizeof(*lease));

	/*
	 * The caller's existing submission reservation keeps runtime storage alive
	 * and prevents begin_shutdown from completing. Do not enter admission again:
	 * shutdown may already have closed new admission while waiting for caller.
	 */
#if defined(CKARTA_TEST_BUILD)
	/*
	 * Deterministically expose the interval after registry publication and
	 * before this nonblocking lookup's try-lock. Product builds omit the gate.
	 */
	if (registry->test_try_acquire_entered_event != NULL
			&& registry->test_try_acquire_resume_event != NULL)
	{
		if (!SetEvent(registry->test_try_acquire_entered_event)
				|| WaitForSingleObject(
						registry->test_try_acquire_resume_event, INFINITE)
						!= WAIT_OBJECT_0)
		{
			return -ERROR_GEN_FAILURE;
		}
	}
#endif
	if (!TryEnterCriticalSection(&registry->lock))
	{
		return -ERROR_BUSY;
	}
	result = ck_net_connection_registry_resolve_handle(registry, handle,
			&entry);
	if (result == 0)
	{
		if (entry->state == CK_NET_REGISTRY_ENTRY_RETIRING)
		{
			result = -ERROR_OPERATION_ABORTED;
		}
		else if (entry->state != CK_NET_REGISTRY_ENTRY_ACTIVE)
		{
			result = -ERROR_INVALID_DATA;
		}
		else if (entry->lease_count == LONG_MAX)
		{
			result = -ERROR_ARITHMETIC_OVERFLOW;
		}
		else
		{
			entry->lease_count++;
			lease->registry = registry;
			lease->connection = entry->connection;
			lease->generation = entry->generation;
			lease->slot_index = handle->slot_index;
			lease->active = 1;
		}
	}
	LeaveCriticalSection(&registry->lock);
	return result;
}

int ck_net_connection_registry_release(ck_net_connection_lease_t *lease)
{
	ck_net_connection_registry_t *registry;
	ck_net_connection_registry_entry_t *entries;
	ck_net_connection_registry_entry_t *entry;
	int result = 0;

	if (lease == NULL || !lease->active || lease->registry == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	registry = lease->registry;
	if (!registry->initialized || lease->slot_index >= registry->capacity)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&registry->lock);
	entries = ck_net_connection_registry_entries(registry);
	entry = &entries[lease->slot_index];
	if (entry->generation != lease->generation
			|| entry->connection != lease->connection
			|| entry->lease_count <= 0
			|| (entry->state != CK_NET_REGISTRY_ENTRY_ACTIVE
					&& entry->state != CK_NET_REGISTRY_ENTRY_RETIRING))
	{
		result = -ERROR_INVALID_DATA;
	}
	else
	{
		entry->lease_count--;
	}
	LeaveCriticalSection(&registry->lock);

	if (result == 0)
	{
		memset(lease, 0, sizeof(*lease));
	}
	return result;
}

int ck_net_connection_registry_retire(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle,
		ck_net_connection_t **connection)
{
	ck_net_connection_registry_entry_t *entry = NULL;
	int result;

	if (connection == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	*connection = NULL;
	if (registry == NULL || !registry->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&registry->lock);
	result = ck_net_connection_registry_resolve_handle(registry, handle,
			&entry);
	if (result == 0)
	{
		if (entry->state == CK_NET_REGISTRY_ENTRY_ACTIVE)
		{
			entry->state = CK_NET_REGISTRY_ENTRY_RETIRING;
		}
		else if (entry->state != CK_NET_REGISTRY_ENTRY_RETIRING)
		{
			result = -ERROR_INVALID_DATA;
		}
		if (result == 0 && entry->lease_count != 0)
		{
			result = -ERROR_BUSY;
		}
		else if (result == 0)
		{
			*connection = entry->connection;
			entry->connection = NULL;
			entry->state = CK_NET_REGISTRY_ENTRY_EMPTY;
		}
	}
	LeaveCriticalSection(&registry->lock);
	return result;
}

int ck_net_connection_registry_destroy(
		ck_net_connection_registry_t *registry)
{
	ck_net_connection_registry_entry_t *entries;
	DWORD slot_index;

	if (registry == NULL || !registry->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&registry->lock);
	entries = ck_net_connection_registry_entries(registry);
	for (slot_index = 0; slot_index < registry->capacity; slot_index++)
	{
		if (entries[slot_index].connection != NULL
				|| entries[slot_index].lease_count != 0
				|| entries[slot_index].state != CK_NET_REGISTRY_ENTRY_EMPTY)
		{
			LeaveCriticalSection(&registry->lock);
			return -ERROR_BUSY;
		}
	}
	registry->initialized = 0;
	registry->runtime = NULL;
	registry->entries = NULL;
	registry->capacity = 0;
	LeaveCriticalSection(&registry->lock);

	DeleteCriticalSection(&registry->lock);
	free(entries);
	memset(registry, 0, sizeof(*registry));
	return 0;
}
