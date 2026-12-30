#include "../../c/jni/ck_jni_runtime.h"

#include <assert.h>
#include <string.h>

static void init_running_request(ck_request_t *request, uint64_t request_id)
{
	ck_request_descriptor_t descriptor;

	memset(&descriptor, 0, sizeof(descriptor));
	descriptor.abi_version = CK_JNI_ABI_VERSION;
	descriptor.struct_size = sizeof(descriptor);
	descriptor.owner_token = request_id + 1U;
	descriptor.lifetime_token = request_id + 2U;
	descriptor.request_id = request_id;
	assert(ck_request_init(request, &descriptor) == 0);
	assert(ck_request_begin(request) == 0);
}

int main(void)
{
	ck_runtime_t runtime;
	ck_request_t requests[3];
	ck_completion_record_t completion;

	memset(&runtime, 0, sizeof(runtime));
	InitializeCriticalSection(&runtime.lock);
	InitializeConditionVariable(&runtime.condition);
	runtime.sync_initialized = 1;
	assert(ck_completion_queue_init(&runtime.completion_queue) == 0);
	runtime.completion_queue_initialized = 1;

	init_running_request(&requests[0], 101);
	init_running_request(&requests[1], 102);
	init_running_request(&requests[2], 103);

	memset(&completion, 0, sizeof(completion));
	completion.request_id = 101;
	completion.owner_token = requests[0].descriptor.owner_token;
	completion.lifetime_token = requests[0].descriptor.lifetime_token;
	completion.cycle_id = 1;
	completion.status = -1;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -2);
	assert(ck_request_state(&requests[0]) == CK_REQUEST_FAILED);
	assert(ck_request_error(&requests[0])->category
			== CK_ERROR_CATEGORY_APPLICATION);

	completion.request_id = 102;
	completion.owner_token = requests[1].descriptor.owner_token;
	completion.lifetime_token = requests[1].descriptor.lifetime_token;
	completion.status = -2;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -2);
	assert(ck_request_state(&requests[1]) == CK_REQUEST_FAILED);
	assert(ck_request_error(&requests[1])->category
			== CK_ERROR_CATEGORY_RESOURCE);

	completion.request_id = 103;
	completion.owner_token = requests[2].descriptor.owner_token;
	completion.lifetime_token = requests[2].descriptor.lifetime_token;
	completion.status = 7;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3)
			== CK_RUNTIME_COMPLETION_FATAL);
	assert(ck_request_state(&requests[2]) == CK_REQUEST_RUNNING);
	assert(ck_request_error(&requests[2]) == NULL);
	assert(runtime.shutdown_requested == 1);
	assert(runtime.shutdown_status == -ERROR_INVALID_DATA);

	runtime.vm = (JavaVM *)(uintptr_t)1U;
	runtime.shutdown_complete = 1;
	assert(ck_runtime_init(&runtime, "must-not-reinitialize")
			== -ERROR_INVALID_PARAMETER);
	ck_runtime_destroy(&runtime);
	assert(runtime.sync_initialized == 1);
	assert(runtime.completion_queue_initialized == 1);
	assert(runtime.completion_queue.initialized == 1);

	/* A still-live JVM pins the runtime and queue; success permits cleanup. */
	runtime.vm = NULL;
	ck_runtime_destroy(&runtime);
	assert(runtime.sync_initialized == 0);
	assert(runtime.completion_queue_initialized == 0);
	return 0;
}
