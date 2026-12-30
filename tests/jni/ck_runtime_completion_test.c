#include "../../c/jni/ck_jni_runtime.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static volatile LONG mock_attach_seen;
static HANDLE mock_attach_entered_event;
static HANDLE mock_attach_release_event;
static HANDLE mock_shutdown_entered_event;
static HANDLE mock_shutdown_release_event;

struct mock_shutdown_call
{
	ck_runtime_t *runtime;
	int result;
};

static DWORD WINAPI mock_blocked_bootstrap_thread(LPVOID argument)
{
	(void)argument;
	if (mock_shutdown_entered_event != NULL)
	{
		SetEvent(mock_shutdown_entered_event);
	}
	if (mock_shutdown_release_event != NULL)
	{
		(void)WaitForSingleObject(mock_shutdown_release_event, INFINITE);
	}
	return 0U;
}

static DWORD WINAPI mock_shutdown_caller_thread(LPVOID argument)
{
	struct mock_shutdown_call *call = (struct mock_shutdown_call *)argument;
	call->result = ck_runtime_shutdown(call->runtime);
	return 0U;
}

struct mock_jvm_lifecycle
{
	volatile LONG admission_open;
	volatile LONG executor_shutdown_started;
	volatile LONG native_publisher_active;
	volatile LONG partial_resource_released;
};

static struct mock_jvm_lifecycle mock_partial_jvm_state;
static struct mock_jvm_lifecycle mock_success_jvm_state;

static jint JNICALL mock_destroy_partially(JavaVM *vm)
{
	(void)vm;
	InterlockedExchange(&mock_partial_jvm_state.admission_open, 0);
	InterlockedExchange(&mock_partial_jvm_state.executor_shutdown_started, 1);
	InterlockedExchange(&mock_partial_jvm_state.partial_resource_released, 1);
	/* A native publisher remains live after the partial teardown failure. */
	InterlockedExchange(&mock_partial_jvm_state.native_publisher_active, 1);
	return JNI_ERR;
}

static jint JNICALL mock_destroy_successfully(JavaVM *vm)
{
	(void)vm;
	InterlockedExchange(&mock_success_jvm_state.admission_open, 0);
	InterlockedExchange(&mock_success_jvm_state.executor_shutdown_started, 1);
	InterlockedExchange(&mock_success_jvm_state.native_publisher_active, 0);
	InterlockedExchange(&mock_success_jvm_state.partial_resource_released, 1);
	return JNI_OK;
}

static jint JNICALL mock_attach_current_thread(JavaVM *vm,
		void **penv, void *arguments)
{
	(void)vm;
	(void)penv;
	(void)arguments;
	if (mock_attach_entered_event != NULL)
	{
		SetEvent(mock_attach_entered_event);
	}
	if (mock_attach_release_event != NULL)
	{
		(void)WaitForSingleObject(mock_attach_release_event, INFINITE);
	}
	InterlockedExchange(&mock_attach_seen, 1);
	return JNI_ERR;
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
	ck_runtime_t successful_teardown_runtime;
	ck_runtime_t join_runtime;
	ck_runtime_t bootstrap_join_runtime;
	ck_runtime_t dispatch_join_runtime;
	ck_runtime_t concurrent_shutdown_runtime;
	struct mock_shutdown_call shutdown_call;
	HANDLE concurrent_shutdown_caller;
	DWORD spin;
	int joining_observed;
	ck_completion_queue_t other_queue;
	struct JNIInvokeInterface_ mock_partial_jni_invoke;
	struct JNIInvokeInterface_ mock_success_jni_invoke;
	JavaVM partial_mock_vm = &mock_partial_jni_invoke;
	JavaVM success_mock_vm = &mock_success_jni_invoke;
	JavaVM mock_vm = &mock_jni_invoke;
	ck_request_t requests[4];
	ck_completion_record_t completion;
	int shutdown_result;
	int bootstrap_result;
	DWORD java_home_length;
	wchar_t java_home[32768];
	wchar_t failing_java_home[32768];
	int path_length;
	HANDLE failed_dispatch_thread;

	memset(&mock_jni_invoke, 0, sizeof(mock_jni_invoke));
	mock_jni_invoke.AttachCurrentThread = mock_attach_current_thread;
	memset(&mock_partial_jni_invoke, 0, sizeof(mock_partial_jni_invoke));
	mock_partial_jni_invoke.DestroyJavaVM = mock_destroy_partially;
	memset(&mock_success_jni_invoke, 0, sizeof(mock_success_jni_invoke));
	mock_success_jni_invoke.DestroyJavaVM = mock_destroy_successfully;
	InterlockedExchange(&mock_partial_jvm_state.admission_open, 1);
	InterlockedExchange(&mock_partial_jvm_state.native_publisher_active, 1);
	InterlockedExchange(&mock_success_jvm_state.admission_open, 1);
	InterlockedExchange(&mock_success_jvm_state.native_publisher_active, 1);
	memset(&runtime, 0, sizeof(runtime));
	InitializeCriticalSection(&runtime.lock);
	InitializeConditionVariable(&runtime.condition);
	runtime.sync_initialized = 1;
	assert(ck_completion_queue_init(&runtime.completion_queue) == 0);
	runtime.completion_queue_initialized = 1;

	init_running_request(&requests[0], 101);
	init_running_request(&requests[1], 102);
	init_running_request(&requests[2], 103);
	init_running_request(&requests[3], 104);

	memset(&completion, 0, sizeof(completion));
	completion.request_id = requests[0].descriptor.request_id;
	completion.owner_token = requests[0].descriptor.owner_token + 1U;
	completion.lifetime_token = requests[0].descriptor.lifetime_token;
	completion.cycle_id = 1;
	completion.status = 0;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -3);
	assert(ck_request_state(&requests[0]) == CK_REQUEST_RUNNING);
	assert(runtime.shutdown_requested == 0);

	completion.owner_token = requests[0].descriptor.owner_token;
	completion.lifetime_token = requests[0].descriptor.lifetime_token + 1U;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -3);
	assert(ck_request_state(&requests[0]) == CK_REQUEST_RUNNING);
	assert(runtime.shutdown_requested == 0);

	completion.lifetime_token = requests[0].descriptor.lifetime_token;
	completion.request_id = 999U;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -3);
	assert(ck_request_state(&requests[0]) == CK_REQUEST_RUNNING);
	assert(runtime.shutdown_requested == 0);

	completion.request_id = requests[0].descriptor.request_id;
	completion.cycle_id++;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 3) == -3);
	assert(ck_request_state(&requests[0]) == CK_REQUEST_RUNNING);
	assert(runtime.shutdown_requested == 0);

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
	completion.status = CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 4)
			== CK_RUNTIME_COMPLETION_FATAL);
	assert(ck_request_state(&requests[2]) == CK_REQUEST_RUNNING);
	assert(ck_request_error(&requests[2]) == NULL);
	assert(runtime.shutdown_requested == 1);
	assert(runtime.shutdown_status == -ERROR_INVALID_DATA);
	printf("CKARTA_JAVA_TASK_FATAL_STATUS_OK\n");

	/* Unknown private ABI status remains a separate fatal protocol error. */
	completion.request_id = requests[3].descriptor.request_id;
	completion.owner_token = requests[3].descriptor.owner_token;
	completion.lifetime_token = requests[3].descriptor.lifetime_token;
	completion.status = 7;
	assert(ck_completion_queue_push(&runtime.completion_queue,
			&completion) == 0);
	assert(ck_runtime_poll_completion(&runtime, requests, 4)
			== CK_RUNTIME_COMPLETION_FATAL);
	assert(ck_request_state(&requests[3]) == CK_REQUEST_RUNNING);
	assert(ck_request_error(&requests[3]) == NULL);
	assert(runtime.shutdown_requested == 1);
	assert(runtime.shutdown_status == -ERROR_INVALID_DATA);
	printf("CKARTA_UNKNOWN_COMPLETION_FATAL_STATUS_OK\n");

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

	memset(&other_queue, 0, sizeof(other_queue));
	assert(ck_completion_queue_init(&other_queue) == 0);

	/*
	 * A separate mock VM exercises the successful destruction path.
	 */
	memset(&successful_teardown_runtime, 0,
			sizeof(successful_teardown_runtime));
	InitializeCriticalSection(&successful_teardown_runtime.lock);
	InitializeConditionVariable(&successful_teardown_runtime.condition);
	successful_teardown_runtime.sync_initialized = 1;
	successful_teardown_runtime.vm = &success_mock_vm;
	assert(ck_completion_queue_init(
			&successful_teardown_runtime.completion_queue) == 0);
	successful_teardown_runtime.completion_queue_initialized = 1;
	assert(ck_runtime_test_bind_completion_queue(
			&successful_teardown_runtime.completion_queue) == 0);
	assert(ck_completion_queue_close(
			&successful_teardown_runtime.completion_queue) == 0);
	assert(ck_runtime_test_publish_completion(201, 1, 2, 1, 0, 0) == 2);
	assert(ck_runtime_test_destroy_jvm(&successful_teardown_runtime) == JNI_OK);
	assert(ck_runtime_test_publish_completion(201, 1, 2, 1, 0, 0) == -1);
	assert(InterlockedCompareExchange(
			&mock_success_jvm_state.admission_open, 0, 0) == 0);
	assert(InterlockedCompareExchange(
			&mock_success_jvm_state.executor_shutdown_started, 0, 0) == 1);
	assert(InterlockedCompareExchange(
			&mock_success_jvm_state.native_publisher_active, 0, 0) == 0);
	assert(InterlockedCompareExchange(
			&mock_success_jvm_state.partial_resource_released, 0, 0) == 1);
	assert(successful_teardown_runtime.vm == NULL);
	assert(successful_teardown_runtime.completion_queue.initialized == 1);
	assert(ck_runtime_test_bind_completion_queue(&other_queue) == 0);
	ck_runtime_test_unbind_completion_queue(&other_queue);
	successful_teardown_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&successful_teardown_runtime);
	assert(successful_teardown_runtime.sync_initialized == 0);

	/*
	 * Model a partially completed DestroyJavaVM failure. Keep the native
	 * publisher, VM pointer, queue, and singleton callback binding pinned.
	 */
	memset(&teardown_runtime, 0, sizeof(teardown_runtime));
	InitializeCriticalSection(&teardown_runtime.lock);
	InitializeConditionVariable(&teardown_runtime.condition);
	teardown_runtime.sync_initialized = 1;
	teardown_runtime.vm = &partial_mock_vm;
	assert(ck_completion_queue_init(&teardown_runtime.completion_queue) == 0);
	teardown_runtime.completion_queue_initialized = 1;
	assert(ck_runtime_test_bind_completion_queue(
			&teardown_runtime.completion_queue) == 0);
	assert(ck_completion_queue_close(&teardown_runtime.completion_queue) == 0);
	assert(ck_runtime_test_publish_completion(202, 1, 2, 1, 0, 0) == 2);
	assert(ck_runtime_test_destroy_jvm(&teardown_runtime) == JNI_ERR);
	assert(ck_runtime_test_publish_completion(202, 1, 2, 1, 0, 0) == 2);
	printf("CKARTA_JNI_CALLBACK_BINDING_RETIREMENT_OK\n");
	assert(InterlockedCompareExchange(
			&mock_partial_jvm_state.admission_open, 0, 0) == 0);
	assert(InterlockedCompareExchange(
			&mock_partial_jvm_state.executor_shutdown_started, 0, 0) == 1);
	assert(InterlockedCompareExchange(
			&mock_partial_jvm_state.partial_resource_released, 0, 0) == 1);
	assert(InterlockedCompareExchange(
			&mock_partial_jvm_state.native_publisher_active, 0, 0) == 1);
	assert(teardown_runtime.vm == &partial_mock_vm);
	assert(teardown_runtime.shutdown_status == JNI_ERR);
	assert(teardown_runtime.completion_queue.initialized == 1);
	assert(ck_runtime_test_bind_completion_queue(&other_queue) != 0);
	/* Keep this partially dismantled mock runtime pinned until process exit. */
	assert(ck_completion_queue_destroy(&other_queue) == 0);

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
	assert(join_runtime.shutdown_joining == 0);
	assert(join_runtime.bootstrap_thread == (HANDLE)(uintptr_t)1U);
	assert(join_runtime.shutdown_complete == 0);
	assert(join_runtime.completion_queue.initialized == 1);
	join_runtime.bootstrap_thread = NULL;
	join_runtime.bootstrap_thread_started = 0;
	join_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&join_runtime);
	assert(join_runtime.sync_initialized == 0);

	/*
	 * A second shutdown caller must not wait on or close a bootstrap HANDLE
	 * already owned by the first caller.
	 */
	memset(&concurrent_shutdown_runtime, 0,
			sizeof(concurrent_shutdown_runtime));
	InitializeCriticalSection(&concurrent_shutdown_runtime.lock);
	InitializeConditionVariable(&concurrent_shutdown_runtime.condition);
	concurrent_shutdown_runtime.sync_initialized = 1;
	assert(ck_completion_queue_init(
			&concurrent_shutdown_runtime.completion_queue) == 0);
	concurrent_shutdown_runtime.completion_queue_initialized = 1;
	mock_shutdown_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	mock_shutdown_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(mock_shutdown_entered_event != NULL);
	assert(mock_shutdown_release_event != NULL);
	concurrent_shutdown_runtime.bootstrap_thread = CreateThread(NULL, 0,
			mock_blocked_bootstrap_thread, NULL, 0, NULL);
	assert(concurrent_shutdown_runtime.bootstrap_thread != NULL);
	concurrent_shutdown_runtime.bootstrap_thread_started = 1;
	shutdown_call.runtime = &concurrent_shutdown_runtime;
	shutdown_call.result = -1;
	concurrent_shutdown_caller = CreateThread(NULL, 0,
			mock_shutdown_caller_thread, &shutdown_call, 0, NULL);
	assert(concurrent_shutdown_caller != NULL);
	assert(WaitForSingleObject(mock_shutdown_entered_event, INFINITE)
			== WAIT_OBJECT_0);
	joining_observed = 0;
	for (spin = 0; spin < 5000U; ++spin)
	{
		EnterCriticalSection(&concurrent_shutdown_runtime.lock);
		joining_observed = concurrent_shutdown_runtime.shutdown_joining;
		LeaveCriticalSection(&concurrent_shutdown_runtime.lock);
		if (joining_observed)
		{
			break;
		}
		Sleep(1U);
	}
	assert(joining_observed == 1);
	assert(ck_runtime_shutdown(&concurrent_shutdown_runtime) == -ERROR_BUSY);
	assert(concurrent_shutdown_runtime.shutdown_joining == 1);
	assert(SetEvent(mock_shutdown_release_event));
	assert(WaitForSingleObject(concurrent_shutdown_caller, INFINITE)
			== WAIT_OBJECT_0);
	assert(shutdown_call.result == 0);
	assert(concurrent_shutdown_runtime.shutdown_complete == 1);
	assert(concurrent_shutdown_runtime.bootstrap_thread == NULL);
	assert(concurrent_shutdown_runtime.bootstrap_thread_started == 0);
	assert(concurrent_shutdown_runtime.shutdown_joining == 0);
	assert(CloseHandle(concurrent_shutdown_caller));
	ck_runtime_destroy(&concurrent_shutdown_runtime);
	assert(concurrent_shutdown_runtime.sync_initialized == 0);
	assert(CloseHandle(mock_shutdown_entered_event));
	assert(CloseHandle(mock_shutdown_release_event));

	/*
	 * Force bootstrap startup to fail before JVM loading, then inject a
	 * failure at ck_runtime_init's distinct bootstrap-thread join site.
	 */
	java_home_length = GetEnvironmentVariableW(L"JAVA_HOME", java_home,
			(DWORD)(sizeof(java_home) / sizeof(java_home[0])));
	assert(java_home_length > 0);
	assert(java_home_length < (DWORD)(sizeof(java_home) / sizeof(java_home[0])));
	path_length = swprintf(failing_java_home,
			sizeof(failing_java_home) / sizeof(failing_java_home[0]),
			L"%ls\\include", java_home);
	assert(path_length > 0);
	assert((size_t)path_length
			< sizeof(failing_java_home) / sizeof(failing_java_home[0]));
	assert(SetEnvironmentVariableW(L"JAVA_HOME", failing_java_home));
	memset(&bootstrap_join_runtime, 0, sizeof(bootstrap_join_runtime));
	ck_runtime_test_fail_next_wait(CK_RUNTIME_TEST_WAIT_BOOTSTRAP_INIT,
			ERROR_INVALID_HANDLE);
	bootstrap_result = ck_runtime_init(&bootstrap_join_runtime,
			"bootstrap-join-failure-test");
	assert(bootstrap_result != 0);
	assert(bootstrap_join_runtime.bootstrap_done == 1);
	assert(bootstrap_join_runtime.bootstrap_status != 0);
	assert(bootstrap_join_runtime.shutdown_requested == 1);
	assert(bootstrap_join_runtime.shutdown_status != 0);
	assert(bootstrap_join_runtime.bootstrap_thread_started == 1);
	assert(bootstrap_join_runtime.bootstrap_thread != NULL);
	assert(bootstrap_join_runtime.completion_queue.initialized == 1);
	assert(WaitForSingleObject(bootstrap_join_runtime.bootstrap_thread,
			INFINITE) == WAIT_OBJECT_0);
	assert(CloseHandle(bootstrap_join_runtime.bootstrap_thread));
	bootstrap_join_runtime.bootstrap_thread = NULL;
	bootstrap_join_runtime.bootstrap_thread_started = 0;
	bootstrap_join_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&bootstrap_join_runtime);
	assert(bootstrap_join_runtime.sync_initialized == 0);
	assert(SetEnvironmentVariableW(L"JAVA_HOME", java_home));

	/*
	 * The dispatch worker's AttachCurrentThread failure is immediate and
	 * does not touch the request array. Inject the distinct worker-join
	 * failure and prove admission is stopped while the worker record stays
	 * on the intentionally retained process-lifetime path.
	 */
	memset(&dispatch_join_runtime, 0, sizeof(dispatch_join_runtime));
	InitializeCriticalSection(&dispatch_join_runtime.lock);
	InitializeConditionVariable(&dispatch_join_runtime.condition);
	dispatch_join_runtime.sync_initialized = 1;
	dispatch_join_runtime.vm = &mock_vm;
	assert(ck_completion_queue_init(&dispatch_join_runtime.completion_queue) == 0);
	dispatch_join_runtime.completion_queue_initialized = 1;
	mock_attach_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	mock_attach_release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(mock_attach_entered_event != NULL);
	assert(mock_attach_release_event != NULL);
	InterlockedExchange(&mock_attach_seen, 0);
	ck_runtime_test_fail_next_wait(CK_RUNTIME_TEST_WAIT_DISPATCH_WORKER,
			ERROR_INVALID_HANDLE);
	assert(ck_runtime_dispatch_async_smoke(&dispatch_join_runtime,
			&requests[0], 1) == -ERROR_INVALID_HANDLE);
	assert(dispatch_join_runtime.shutdown_requested == 1);
	assert(dispatch_join_runtime.shutdown_status == -ERROR_INVALID_HANDLE);
	failed_dispatch_thread = ck_runtime_test_take_failed_wait_handle();
	assert(failed_dispatch_thread != NULL);
	assert(WaitForSingleObject(mock_attach_entered_event, INFINITE)
			== WAIT_OBJECT_0);
	assert(dispatch_join_runtime.active_dispatch_workers == 1UL);

	/*
	 * Even with the ordinary destroy preconditions satisfied, an unjoined
	 * worker pins the runtime until it has made its last runtime access.
	 */
	dispatch_join_runtime.vm = NULL;
	dispatch_join_runtime.shutdown_complete = 1;
	ck_runtime_destroy(&dispatch_join_runtime);
	assert(dispatch_join_runtime.sync_initialized == 1);
	assert(dispatch_join_runtime.completion_queue_initialized == 1);

	assert(SetEvent(mock_attach_release_event));
	assert(WaitForSingleObject(failed_dispatch_thread, INFINITE) == WAIT_OBJECT_0);
	assert(dispatch_join_runtime.active_dispatch_workers == 0UL);
	assert(InterlockedCompareExchange(&mock_attach_seen, 0, 0) == 1);
	assert(CloseHandle(failed_dispatch_thread));
	ck_runtime_destroy(&dispatch_join_runtime);
	assert(dispatch_join_runtime.sync_initialized == 0);
	assert(CloseHandle(mock_attach_entered_event));
	assert(CloseHandle(mock_attach_release_event));
	return 0;
}
