#include "../../c/jni/ck_jni_runtime.h"

#include <assert.h>
#include <string.h>

static jint mock_destroy_result = JNI_ERR;

static jint JNICALL mock_destroy_java_vm(JavaVM *vm)
{
	(void)vm;
	return mock_destroy_result;
}

static struct JNIInvokeInterface_ mock_jni_invoke;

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
	ck_runtime_t teardown_runtime;
	ck_runtime_t join_runtime;
	ck_completion_queue_t other_queue;
	JavaVM mock_vm = &mock_jni_invoke;
	ck_request_t requests[3];
	ck_completion_record_t completion;
	int shutdown_result;

	memset(&mock_jni_invoke, 0, sizeof(mock_jni_invoke));
	mock_jni_invoke.DestroyJavaVM = mock_destroy_java_vm;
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

	/*
	 * Exercise both sides of DestroyJavaVM using a fake Invocation API
	 * vtable. Failed destruction must retain the queue binding and VM;
	 * successful destruction releases the binding and clears the VM.
	 */
	memset(&teardown_runtime, 0, sizeof(teardown_runtime));
	InitializeCriticalSection(&teardown_runtime.lock);
	InitializeConditionVariable(&teardown_runtime.condition);
	teardown_runtime.sync_initialized = 1;
	teardown_runtime.vm = &mock_vm;
	assert(ck_completion_queue_init(&teardown_runtime.completion_queue) == 0);
	teardown_runtime.completion_queue_initialized = 1;
	memset(&other_queue, 0, sizeof(other_queue));
	assert(ck_completion_queue_init(&other_queue) == 0);
	assert(ck_runtime_test_bind_completion_queue(
			&teardown_runtime.completion_queue) == 0);
	mock_destroy_result = JNI_ERR;
	assert(ck_runtime_test_destroy_jvm(&teardown_runtime) == JNI_ERR);
	assert(teardown_runtime.vm == &mock_vm);
	assert(teardown_runtime.shutdown_status == JNI_ERR);
	assert(teardown_runtime.completion_queue.initialized == 1);
	assert(ck_runtime_test_bind_completion_queue(&other_queue) != 0);
	mock_destroy_result = JNI_OK;
	assert(ck_runtime_test_destroy_jvm(&teardown_runtime) == JNI_OK);
	assert(teardown_runtime.vm == NULL);
	assert(teardown_runtime.completion_queue.initialized == 1);
	assert(ck_runtime_test_bind_completion_queue(&other_queue) == 0);
	ck_runtime_test_unbind_completion_queue(&other_queue);
	teardown_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&teardown_runtime);
	ck_completion_queue_destroy(&other_queue);
	assert(teardown_runtime.sync_initialized == 0);

	/*
	 * A real invalid Win32 thread handle forces the shutdown join-failure
	 * branch. The runtime/queue/handle remain pinned and the error persists.
	 */
	memset(&join_runtime, 0, sizeof(join_runtime));
	InitializeCriticalSection(&join_runtime.lock);
	InitializeConditionVariable(&join_runtime.condition);
	join_runtime.sync_initialized = 1;
	assert(ck_completion_queue_init(&join_runtime.completion_queue) == 0);
	join_runtime.completion_queue_initialized = 1;
	join_runtime.bootstrap_thread = (HANDLE)(uintptr_t)1U;
	join_runtime.bootstrap_thread_started = 1;
	shutdown_result = ck_runtime_shutdown(&join_runtime);
	assert(shutdown_result == -ERROR_INVALID_HANDLE);
	assert(join_runtime.shutdown_requested == 1);
	assert(join_runtime.shutdown_status == -ERROR_INVALID_HANDLE);
	assert(join_runtime.bootstrap_thread_started == 1);
	assert(join_runtime.bootstrap_thread == (HANDLE)(uintptr_t)1U);
	assert(join_runtime.shutdown_complete == 0);
	assert(join_runtime.completion_queue.initialized == 1);
	join_runtime.bootstrap_thread = NULL;
	join_runtime.bootstrap_thread_started = 0;
	join_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&join_runtime);
	assert(join_runtime.sync_initialized == 0);
	return 0;
}
