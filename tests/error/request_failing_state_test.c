#include "../../c/jni/ck_request.h"

#include <assert.h>
#include <stdio.h>
#include <process.h>
#include <string.h>
#include <windows.h>

static ck_request_t test_request;
static HANDLE failing_entered_event;
static HANDLE failing_release_event;
static _Atomic int failure_result;
static _Atomic int hook_status;

static void hold_failing_publication(ck_request_t *request)
{
	if (request != &test_request)
	{
		atomic_store_explicit(&hook_status, -1, memory_order_release);
		return;
	}
	if (!SetEvent(failing_entered_event))
	{
		atomic_store_explicit(&hook_status, -2, memory_order_release);
		return;
	}
	if (WaitForSingleObject(failing_release_event, 30000) != WAIT_OBJECT_0)
	{
		atomic_store_explicit(&hook_status, -3, memory_order_release);
	}
}

static unsigned __stdcall publish_failure(void *argument)
{
	ck_error_t error;
	(void)argument;

	ck_error_init(&error);
	assert(ck_error_set(&error, CK_ERROR_CATEGORY_RESOURCE,
			CK_ERROR_CODE_RESOURCE_EXHAUSTED, 503,
			CK_ERROR_FLAG_CLIENT_VISIBLE, 4,
			test_request.descriptor.request_id) == 0);
	atomic_store_explicit(&failure_result,
			ck_request_fail(&test_request, &error), memory_order_release);
	return 0U;
}

int main(void)
{
	ck_request_descriptor_t descriptor;
	ck_error_t competing_error;
	const ck_error_t *published_error;
	unsigned char body[] = "failing";
	uintptr_t thread_value;
	HANDLE thread;

	memset(&descriptor, 0, sizeof(descriptor));
	descriptor.abi_version = CK_JNI_ABI_VERSION;
	descriptor.struct_size = sizeof(descriptor);
	descriptor.feature_flags = CK_REQUEST_FEATURE_DIRECT_BUFFER;
	descriptor.ownership_flags = CK_REQUEST_OWNS_NATIVE_STORAGE
			| CK_REQUEST_JAVA_BORROWS_BUFFER;
	descriptor.owner_token = 401U;
	descriptor.lifetime_token = 402U;
	descriptor.request_id = 403U;
	descriptor.body = body;
	descriptor.body_length = sizeof(body) - 1U;

	assert(ck_request_init(&test_request, &descriptor) == 0);
	assert(ck_request_begin(&test_request) == 0);

	failing_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	failing_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(failing_entered_event != NULL);
	assert(failing_release_event != NULL);

	atomic_init(&failure_result, -99);
	atomic_init(&hook_status, 0);
	ck_request_test_set_failing_hook(hold_failing_publication);
	thread_value = _beginthreadex(NULL, 0, publish_failure, NULL, 0, NULL);
	assert(thread_value != 0);
	thread = (HANDLE)thread_value;

	assert(WaitForSingleObject(failing_entered_event, 5000) == WAIT_OBJECT_0);

	/*
	 * The winning writer has claimed FAILING but has not copied the error.
	 * Observers may inspect the atomic state, but must not read the record.
	 */
	assert(ck_request_state(&test_request) == CK_REQUEST_FAILING);
	assert(ck_request_error(&test_request) == NULL);

	/* Competing terminal paths must not steal or publish the request. */
	assert(ck_request_cancel(&test_request) == 1);
	assert(ck_request_finish(&test_request) == 1);

	ck_error_init(&competing_error);
	assert(ck_error_set(&competing_error, CK_ERROR_CATEGORY_JNI,
			CK_ERROR_CODE_JNI_FAILURE, 500,
			CK_ERROR_FLAG_CLIENT_VISIBLE, 5,
			descriptor.request_id) == 0);
	assert(ck_request_fail(&test_request, &competing_error) == 1);
	assert(ck_request_state(&test_request) == CK_REQUEST_FAILING);
	assert(ck_request_error(&test_request) == NULL);

	/* Keep the request and all writer-referenced storage alive until return. */
	assert(SetEvent(failing_release_event));
	assert(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(thread));
	ck_request_test_set_failing_hook(NULL);

	assert(atomic_load_explicit(&hook_status, memory_order_acquire) == 0);
	assert(atomic_load_explicit(&failure_result, memory_order_acquire) == 0);
	assert(ck_request_state(&test_request) == CK_REQUEST_FAILED);
	published_error = ck_request_error(&test_request);
	assert(published_error != NULL);
	assert(published_error->category == CK_ERROR_CATEGORY_RESOURCE);
	assert(published_error->code == CK_ERROR_CODE_RESOURCE_EXHAUSTED);
	assert(published_error->http_status == 503);
	assert(published_error->phase == 4U);
	assert(published_error->request_id == descriptor.request_id);
	assert(published_error->flags == CK_ERROR_FLAG_CLIENT_VISIBLE);

	assert(CloseHandle(failing_entered_event));
	assert(CloseHandle(failing_release_event));
	printf("CKARTA_REQUEST_FAILING_PUBLICATION_OK\n");
	return 0;
}
