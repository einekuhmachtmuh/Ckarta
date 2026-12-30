#include "ck_jni_runtime.h"

#include "../error/ck_error.h"

#include <errno.h>
#include <limits.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

struct ck_worker_args
{
	ck_runtime_t *runtime;
	JavaVM *vm;
	ck_request_t *requests;
	size_t request_count;
	int result;
	/*
	 * 0: caller owns the record while waiting;
	 * 1: caller abandoned it after a failed join, so the worker must free it;
	 * 2: worker exited before the caller abandoned it, so caller may free it;
	 * 3: worker owns final cleanup and is freeing the record.
	 */
	volatile LONG ownership_state;
};

/*
 * One JVM/completion runtime is active per process. Java receives no native
 * address: the callback resolves the queue while holding a shared lifetime
 * lock. Shutdown closes the queue before unbinding it, waking blocked
 * publishers before the exclusive unbind waits for all callbacks to leave.
 */
static SRWLOCK native_completion_lock = SRWLOCK_INIT;
static ck_completion_queue_t *native_completion_queue;

enum ck_runtime_wait_site
{
	CK_RUNTIME_WAIT_SITE_BOOTSTRAP_INIT = 1,
	CK_RUNTIME_WAIT_SITE_DISPATCH_WORKER = 2,
	CK_RUNTIME_WAIT_SITE_SHUTDOWN = 3
};

enum ck_runtime_dispatch_status
{
	CK_RUNTIME_DISPATCH_ACCEPTED = 0,
	CK_RUNTIME_DISPATCH_REJECTED = 1
};

#ifdef CKARTA_TEST_BUILD
static volatile LONG ck_runtime_test_wait_failure_site;
static DWORD ck_runtime_test_wait_failure_error;
static HANDLE ck_runtime_test_failed_wait_handle;

void ck_runtime_test_fail_next_wait(enum ck_runtime_test_wait_site site,
		DWORD error)
{
	ck_runtime_test_wait_failure_error = error;
	InterlockedExchange(&ck_runtime_test_wait_failure_site, (LONG)site);
}

HANDLE ck_runtime_test_take_failed_wait_handle(void)
{
	HANDLE thread = ck_runtime_test_failed_wait_handle;
	ck_runtime_test_failed_wait_handle = NULL;
	return thread;
}
#endif

static DWORD ck_runtime_wait_for_single_object(HANDLE thread,
		DWORD timeout, enum ck_runtime_wait_site site)
{
#ifdef CKARTA_TEST_BUILD
	if (InterlockedCompareExchange(&ck_runtime_test_wait_failure_site,
			0, (LONG)site) == (LONG)site)
	{
		if (site == CK_RUNTIME_WAIT_SITE_DISPATCH_WORKER)
		{
			(void)DuplicateHandle(GetCurrentProcess(), thread,
					GetCurrentProcess(), &ck_runtime_test_failed_wait_handle,
					0, FALSE, DUPLICATE_SAME_ACCESS);
		}
		SetLastError(ck_runtime_test_wait_failure_error);
		return WAIT_FAILED;
	}
#else
	(void)site;
#endif
	return WaitForSingleObject(thread, timeout);
}

static int ck_native_completion_queue_bind(ck_completion_queue_t *queue)
{
	int result = 0;

	if (queue == NULL)
	{
		return -1;
	}
	AcquireSRWLockExclusive(&native_completion_lock);
	if (native_completion_queue != NULL)
	{
		result = -1;
	}
	else
	{
		native_completion_queue = queue;
	}
	ReleaseSRWLockExclusive(&native_completion_lock);
	return result;
}

static void ck_native_completion_queue_unbind(ck_completion_queue_t *queue)
{
	AcquireSRWLockExclusive(&native_completion_lock);
	if (native_completion_queue == queue)
	{
		native_completion_queue = NULL;
	}
	ReleaseSRWLockExclusive(&native_completion_lock);
}

static int ck_check_java_exception(JNIEnv *env, const char *operation)
{
	if (!(*env)->ExceptionCheck(env))
	{
		return 0;
	}

	fprintf(stderr, "CKARTA_JAVA_EXCEPTION=%s\n", operation);
#ifdef CKARTA_DEBUG
	(*env)->ExceptionDescribe(env);
#endif
	(*env)->ExceptionClear(env);
	return -1;
}

static void ck_runtime_publish_bootstrap(ck_runtime_t *runtime, int status)
{
	EnterCriticalSection(&runtime->lock);
	runtime->bootstrap_status = status;
	runtime->bootstrap_done = 1;
	WakeConditionVariable(&runtime->condition);
	LeaveCriticalSection(&runtime->lock);
}

static void ck_runtime_record_shutdown_status(ck_runtime_t *runtime,
		int status)
{
	EnterCriticalSection(&runtime->lock);
	if (runtime->shutdown_status == 0)
	{
		runtime->shutdown_status = status;
	}
	LeaveCriticalSection(&runtime->lock);
}

static int ck_runtime_load_jvm(ck_runtime_t *runtime)
{
	wchar_t java_home[32768];
	wchar_t java_bin[32768];
	wchar_t jvm_path[32768];
	DWORD length;
	int written;
	FARPROC entry;

	length = GetEnvironmentVariableW(L"JAVA_HOME", java_home,
			(DWORD)(sizeof(java_home) / sizeof(java_home[0])));
	if (length == 0 || length >= (DWORD)(sizeof(java_home) / sizeof(java_home[0])))
	{
		DWORD error = length == 0 ? GetLastError() : ERROR_BUFFER_OVERFLOW;
		return -(int)(error == ERROR_SUCCESS ? ERROR_ENVVAR_NOT_FOUND : error);
	}

	written = swprintf(java_bin,
			sizeof(java_bin) / sizeof(java_bin[0]), L"%ls\\bin", java_home);
	if (written < 0 || (size_t)written >= sizeof(java_bin) / sizeof(java_bin[0]))
	{
		return -ERROR_INSUFFICIENT_BUFFER;
	}
	written = swprintf(jvm_path,
			sizeof(jvm_path) / sizeof(jvm_path[0]),
			L"%ls\\server\\jvm.dll", java_bin);
	if (written < 0 || (size_t)written >= sizeof(jvm_path) / sizeof(jvm_path[0]))
	{
		return -ERROR_INSUFFICIENT_BUFFER;
	}

	runtime->java_bin_cookie = AddDllDirectory(java_bin);
	if (runtime->java_bin_cookie == NULL)
	{
		DWORD error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_PATH_NOT_FOUND : error);
	}

	runtime->jvm_module = LoadLibraryExW(jvm_path, NULL,
			LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
			| LOAD_LIBRARY_SEARCH_USER_DIRS
			| LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (runtime->jvm_module == NULL)
	{
		DWORD error = GetLastError();
		(void)RemoveDllDirectory(runtime->java_bin_cookie);
		runtime->java_bin_cookie = NULL;
		return -(int)(error == ERROR_SUCCESS ? ERROR_MOD_NOT_FOUND : error);
	}

	entry = GetProcAddress(runtime->jvm_module, "JNI_CreateJavaVM");
	if (entry == NULL)
	{
		DWORD error = GetLastError();
		(void)FreeLibrary(runtime->jvm_module);
		runtime->jvm_module = NULL;
		(void)RemoveDllDirectory(runtime->java_bin_cookie);
		runtime->java_bin_cookie = NULL;
		return -(int)(error == ERROR_SUCCESS ? ERROR_PROC_NOT_FOUND : error);
	}

	_Static_assert(sizeof(entry) == sizeof(runtime->create_java_vm),
			"GetProcAddress and JNI function pointer sizes must match");
	memcpy(&runtime->create_java_vm, &entry, sizeof(entry));
	return 0;
}

static void ck_runtime_unload_jvm(ck_runtime_t *runtime)
{
	runtime->create_java_vm = NULL;
	if (runtime->jvm_module != NULL)
	{
		(void)FreeLibrary(runtime->jvm_module);
		runtime->jvm_module = NULL;
	}
	if (runtime->java_bin_cookie != NULL)
	{
		(void)RemoveDllDirectory(runtime->java_bin_cookie);
		runtime->java_bin_cookie = NULL;
	}
}

static jint ck_runtime_destroy_jvm(ck_runtime_t *runtime, JavaVM *vm)
{
	jint result;
	int matches;

	if (runtime == NULL || vm == NULL || !runtime->sync_initialized)
	{
		return JNI_ERR;
	}

	EnterCriticalSection(&runtime->lock);
	matches = runtime->vm == vm;
	LeaveCriticalSection(&runtime->lock);
	if (!matches)
	{
		return JNI_ERR;
	}

	result = (*vm)->DestroyJavaVM(vm);
	if (result != JNI_OK)
	{
		ck_runtime_record_shutdown_status(runtime, (int)result);
		return result;
	}

	EnterCriticalSection(&runtime->lock);
	runtime->vm = NULL;
	LeaveCriticalSection(&runtime->lock);
	ck_native_completion_queue_unbind(&runtime->completion_queue);
	ck_runtime_unload_jvm(runtime);
	return JNI_OK;
}

#ifdef CKARTA_TEST_BUILD
jint ck_runtime_test_destroy_jvm(ck_runtime_t *runtime)
{
	JavaVM *vm;

	if (runtime == NULL || !runtime->sync_initialized)
	{
		return JNI_ERR;
	}
	EnterCriticalSection(&runtime->lock);
	vm = runtime->vm;
	LeaveCriticalSection(&runtime->lock);
	if (vm == NULL)
	{
		return JNI_ERR;
	}
	return ck_runtime_destroy_jvm(runtime, vm);
}

int ck_runtime_test_bind_completion_queue(ck_completion_queue_t *queue)
{
	return ck_native_completion_queue_bind(queue);
}

void ck_runtime_test_unbind_completion_queue(ck_completion_queue_t *queue)
{
	ck_native_completion_queue_unbind(queue);
}
#endif

static jint ck_native_publish_completion(JNIEnv *env, jclass clazz,
	jlong request_id, jlong owner_token, jlong lifetime_token,
	jlong cycle_id, jlong result, jint status)
{
	ck_completion_record_t record;
	ck_completion_queue_t *queue;
	int publish_result;

	(void)env;
	(void)clazz;

	if (request_id <= 0 || owner_token < 0
			|| lifetime_token < 0 || cycle_id <= 0)
	{
		return -1;
	}

	record.request_id = (uint64_t)request_id;
	record.owner_token = (uint64_t)owner_token;
	record.lifetime_token = (uint64_t)lifetime_token;
	record.cycle_id = (uint64_t)cycle_id;
	record.result = (int64_t)result;
	record.status = (int32_t)status;

	AcquireSRWLockShared(&native_completion_lock);
	queue = native_completion_queue;
	if (queue == NULL)
	{
		ReleaseSRWLockShared(&native_completion_lock);
		return -1;
	}
	publish_result = ck_completion_queue_push_wait(queue, &record);
	ReleaseSRWLockShared(&native_completion_lock);
	return (jint)publish_result;
}

#ifdef CKARTA_TEST_BUILD
jint ck_runtime_test_publish_completion(jlong request_id, jlong owner_token,
		jlong lifetime_token, jlong cycle_id, jlong result, jint status)
{
	return ck_native_publish_completion(NULL, NULL, request_id, owner_token,
			lifetime_token, cycle_id, result, status);
}
#endif

static int ck_call_start(JNIEnv *env, ck_completion_queue_t *queue,
	int *start_invoked)
{
	jclass runtime_class;
	jmethodID method;
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
	static const JNINativeMethod methods[] = {
		{ "publishCompletion", "(JJJJJI)I",
				(void *)ck_native_publish_completion }
	};
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
	if (start_invoked == NULL)
	{
		return -1;
	}
	*start_invoked = 0;
	if (env == NULL || queue == NULL)
	{
		return -1;
	}

	runtime_class = (*env)->FindClass(env, "org/ckarta/bootstrap/CkartaRuntime");
	if (ck_check_java_exception(env, "FindClass") != 0 || runtime_class == NULL)
	{
		return -1;
	}

	if ((*env)->RegisterNatives(env, runtime_class, methods,
			(jint)(sizeof(methods) / sizeof(methods[0]))) != JNI_OK)
	{
		(void)ck_check_java_exception(env, "RegisterNatives");
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	method = (*env)->GetStaticMethodID(env, runtime_class, "start", "()V");
	if (ck_check_java_exception(env, "GetStaticMethodID(start)") != 0
			|| method == NULL)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	if (ck_native_completion_queue_bind(queue) != 0)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	/*
	 * start() may publish a usable executor before throwing from later
	 * initialization/logging code. The bootstrap owner must roll that
	 * partial state back; keep the callback binding alive until the queue
	 * is closed, publishers have left, and DestroyJavaVM succeeds.
	 */
	*start_invoked = 1;
	(*env)->CallStaticVoidMethod(env, runtime_class, method);
	if (ck_check_java_exception(env, "CallStaticVoidMethod(start)") != 0)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	(*env)->DeleteLocalRef(env, runtime_class);
	return 0;
}

static int ck_call_stop(JNIEnv *env)
{
	jclass runtime_class;
	jmethodID method;

	runtime_class = (*env)->FindClass(env, "org/ckarta/bootstrap/CkartaRuntime");
	if (ck_check_java_exception(env, "FindClass(stop)") != 0 || runtime_class == NULL)
	{
		return -1;
	}

	method = (*env)->GetStaticMethodID(env, runtime_class, "stop", "()V");
	if (ck_check_java_exception(env, "GetStaticMethodID(stop)") != 0 || method == NULL)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	(*env)->CallStaticVoidMethod(env, runtime_class, method);
	if (ck_check_java_exception(env, "CallStaticVoidMethod(stop)") != 0)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	(*env)->DeleteLocalRef(env, runtime_class);
	return 0;
}

static int ck_call_await_stopped(JNIEnv *env)
{
	jclass runtime_class;
	jmethodID method;
	jboolean stopped;

	runtime_class = (*env)->FindClass(env, "org/ckarta/bootstrap/CkartaRuntime");
	if (ck_check_java_exception(env, "FindClass(awaitStopped)") != 0
			|| runtime_class == NULL)
	{
		return -1;
	}

	method = (*env)->GetStaticMethodID(env, runtime_class, "awaitStopped", "()Z");
	if (ck_check_java_exception(env, "GetStaticMethodID(awaitStopped)") != 0
			|| method == NULL)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	stopped = (*env)->CallStaticBooleanMethod(env, runtime_class, method);
	if (ck_check_java_exception(env, "CallStaticBooleanMethod(awaitStopped)") != 0)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	(*env)->DeleteLocalRef(env, runtime_class);
	return stopped == JNI_TRUE ? 0 : -ERROR_TIMEOUT;
}

static unsigned __stdcall ck_bootstrap_main(void *argument)
{
	ck_runtime_t *runtime = (ck_runtime_t *)argument;
	JNIEnv *env = NULL;
	JavaVMInitArgs args;
	JavaVMOption option;
	JavaVM *vm = NULL;
	char option_string[4096];
	jint create_result;
	int start_status;
	int option_length;
	int stop_status;
	int start_invoked = 0;
	int shutdown_wait_failed = 0;

	start_status = ck_runtime_load_jvm(runtime);
	if (start_status != 0)
	{
		ck_runtime_record_shutdown_status(runtime, start_status);
		ck_runtime_publish_bootstrap(runtime, start_status);
		return 1;
	}

	option_length = snprintf(option_string, sizeof(option_string),
			"-Djava.class.path=%s", runtime->class_path);
	if (option_length < 0 || (size_t)option_length >= sizeof(option_string))
	{
		ck_runtime_record_shutdown_status(runtime, JNI_EINVAL);
		ck_runtime_publish_bootstrap(runtime, JNI_EINVAL);
		ck_runtime_unload_jvm(runtime);
		return 1;
	}

	option.optionString = option_string;
	option.extraInfo = NULL;
	memset(&args, 0, sizeof(args));
	args.version = JNI_VERSION_21;
	args.nOptions = 1;
	args.options = &option;
	args.ignoreUnrecognized = JNI_TRUE;

	create_result = runtime->create_java_vm(&vm, (void **)&env, &args);
	if (create_result != JNI_OK || vm == NULL || env == NULL)
	{
		start_status = create_result == JNI_OK ? JNI_ERR : (int)create_result;
		ck_runtime_record_shutdown_status(runtime, start_status);
		ck_runtime_publish_bootstrap(runtime, start_status);
		ck_runtime_unload_jvm(runtime);
		return 1;
	}

	EnterCriticalSection(&runtime->lock);
	runtime->vm = vm;
	LeaveCriticalSection(&runtime->lock);
	start_status = ck_call_start(env, &runtime->completion_queue,
			&start_invoked);

	EnterCriticalSection(&runtime->lock);
	runtime->bootstrap_status = start_status;
	runtime->bootstrap_done = 1;
	WakeConditionVariable(&runtime->condition);
	while (!runtime->shutdown_requested && start_status == 0)
	{
		if (!SleepConditionVariableCS(&runtime->condition,
				&runtime->lock, INFINITE))
		{
			DWORD error = GetLastError();
			runtime->shutdown_status = -(int)(error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : error);
			shutdown_wait_failed = 1;
			break;
		}
	}
	LeaveCriticalSection(&runtime->lock);

	if (shutdown_wait_failed)
	{
		/* Keep the VM, callback binding, queue and runtime pinned. */
		return 0;
	}

	/*
	 * start() can fail after partially installing the Java executor. If the
	 * Java entry point was reached, always close its admission even when the
	 * call returned with a pending exception. Keep the completion binding
	 * published while the queue is closed and publishers are drained.
	 */
	stop_status = 0;
	if (start_status != 0)
	{
		ck_runtime_record_shutdown_status(runtime, start_status);
	}
	if (start_invoked)
	{
		stop_status = ck_call_stop(env);
		if (stop_status != 0)
		{
			ck_runtime_record_shutdown_status(runtime, stop_status);
			fprintf(stderr,
					"CKARTA_JAVA_START_ROLLBACK_STOP_ERROR status=%d; JVM retained\n",
					stop_status);
		}
	}

	{
		int close_status = ck_completion_queue_close(&runtime->completion_queue);
		if (close_status < 0)
		{
			ck_runtime_record_shutdown_status(runtime, close_status);
		}
	}

	EnterCriticalSection(&runtime->lock);
	while (runtime->active_dispatch_workers != 0UL)
	{
		if (!SleepConditionVariableCS(&runtime->condition,
				&runtime->lock, INFINITE))
		{
			DWORD error = GetLastError();
			if (runtime->shutdown_status == 0)
			{
				runtime->shutdown_status = -(int)(error == ERROR_SUCCESS
						? ERROR_GEN_FAILURE : error);
			}
			shutdown_wait_failed = 1;
			break;
		}
	}
	LeaveCriticalSection(&runtime->lock);

	if (shutdown_wait_failed)
	{
		/* Keep the VM, closed queue, binding and runtime pinned. */
		return 0;
	}
	if (stop_status != 0)
	{
		/* Java admission/stop state is unknown; never destroy a live executor. */
		return 0;
	}

	if (start_invoked)
	{
		stop_status = ck_call_await_stopped(env);
		if (stop_status != 0)
		{
			ck_runtime_record_shutdown_status(runtime, stop_status);
			fprintf(stderr,
					"CKARTA_JAVA_EXECUTOR_STOP_ERROR status=%d; JVM retained\n",
					stop_status);
			return 0;
		}
	}

	create_result = ck_runtime_destroy_jvm(runtime, vm);
	if (create_result != JNI_OK)
	{
		/*
		 * Keep the closed queue bound and all referenced storage alive if
		 * DestroyJavaVM fails while a native publisher may still exist.
		 */
	}
	return 0;
}

static int ck_call_dispatch_async(JNIEnv *env,
	const ck_request_descriptor_t *descriptor)
{
	jclass runtime_class;
	jmethodID method;
	jobject metadata_buffer = NULL;
	jobject body_buffer = NULL;
	jint dispatch_status;

	runtime_class = (*env)->FindClass(env, "org/ckarta/bootstrap/CkartaRuntime");
	if (ck_check_java_exception(env, "FindClass(dispatchAsync)") != 0
			|| runtime_class == NULL)
	{
		return -1;
	}

	method = (*env)->GetStaticMethodID(env, runtime_class, "dispatchAsync",
			"(JJJLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)I");
	if (ck_check_java_exception(env, "GetStaticMethodID(dispatchAsync)") != 0
			|| method == NULL)
	{
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	if (descriptor->metadata_length != 0)
	{
		metadata_buffer = (*env)->NewDirectByteBuffer(env,
				(void *)descriptor->metadata,
				(jlong)descriptor->metadata_length);
		if (ck_check_java_exception(env, "NewDirectByteBufferMetadata") != 0
				|| metadata_buffer == NULL)
		{
			(*env)->DeleteLocalRef(env, runtime_class);
			return -1;
		}
	}
	if (descriptor->body_length != 0)
	{
		body_buffer = (*env)->NewDirectByteBuffer(env,
				(void *)descriptor->body,
				(jlong)descriptor->body_length);
		if (ck_check_java_exception(env, "NewDirectByteBufferBody") != 0
				|| body_buffer == NULL)
		{
			if (metadata_buffer != NULL)
			{
				(*env)->DeleteLocalRef(env, metadata_buffer);
			}
			(*env)->DeleteLocalRef(env, runtime_class);
			return -1;
		}
	}

	dispatch_status = (*env)->CallStaticIntMethod(env, runtime_class, method,
			(jlong)descriptor->request_id,
			(jlong)descriptor->owner_token,
			(jlong)descriptor->lifetime_token,
			metadata_buffer,
			body_buffer);
	if (ck_check_java_exception(env, "CallStaticIntMethod(dispatchAsync)") != 0)
	{
		if (body_buffer != NULL)
		{
			(*env)->DeleteLocalRef(env, body_buffer);
		}
		if (metadata_buffer != NULL)
		{
			(*env)->DeleteLocalRef(env, metadata_buffer);
		}
		(*env)->DeleteLocalRef(env, runtime_class);
		return -1;
	}

	if (body_buffer != NULL)
	{
		(*env)->DeleteLocalRef(env, body_buffer);
	}
	if (metadata_buffer != NULL)
	{
		(*env)->DeleteLocalRef(env, metadata_buffer);
	}
	(*env)->DeleteLocalRef(env, runtime_class);
	if (dispatch_status == CK_RUNTIME_DISPATCH_ACCEPTED)
	{
		return 0;
	}
	return dispatch_status == CK_RUNTIME_DISPATCH_REJECTED
			? CK_RUNTIME_DISPATCH_REJECTED : -1;
}

static void ck_runtime_dispatch_worker_leave(ck_runtime_t *runtime)
{
	EnterCriticalSection(&runtime->lock);
	if (runtime->active_dispatch_workers != 0UL)
	{
		--runtime->active_dispatch_workers;
	}
	WakeConditionVariable(&runtime->condition);
	LeaveCriticalSection(&runtime->lock);
}

static unsigned __stdcall ck_worker_main(void *argument)
{
	struct ck_worker_args *worker = (struct ck_worker_args *)argument;
	ck_runtime_t *runtime = worker->runtime;
	JNIEnv *env = NULL;
	jint result;
	size_t i;
	unsigned exit_code = 0U;
	LONG handoff;

	if (worker->request_count == 0)
	{
		worker->result = -1;
		goto worker_done;
	}

	result = (*worker->vm)->AttachCurrentThread(worker->vm,
			(void **)&env, NULL);
	if (result != JNI_OK)
	{
		worker->result = (int)result;
		goto worker_done;
	}

	worker->result = 0;
	for (i = 0; i < worker->request_count; i++)
	{
		int dispatch_status;

		if (ck_request_begin(&worker->requests[i]) != 0)
		{
			worker->result = -1;
			continue;
		}

		dispatch_status = ck_call_dispatch_async(env,
				&worker->requests[i].descriptor);
		if (dispatch_status != CK_RUNTIME_DISPATCH_ACCEPTED)
		{
			ck_error_t error;
			ck_error_category_t category =
				dispatch_status == CK_RUNTIME_DISPATCH_REJECTED
						? CK_ERROR_CATEGORY_RESOURCE : CK_ERROR_CATEGORY_JNI;
			ck_error_code_t code =
				dispatch_status == CK_RUNTIME_DISPATCH_REJECTED
						? CK_ERROR_CODE_RESOURCE_EXHAUSTED : CK_ERROR_CODE_JNI_FAILURE;
			int http_status =
				dispatch_status == CK_RUNTIME_DISPATCH_REJECTED ? 503 : 500;

			ck_error_init(&error);
			if (ck_error_set(&error, category, code, http_status,
					CK_ERROR_FLAG_CLIENT_VISIBLE, 1,
					worker->requests[i].descriptor.request_id) != 0
					|| ck_request_fail(&worker->requests[i], &error) != 0)
			{
				worker->result = -1;
				continue;
			}
			worker->result = -1;
		}
	}

	if ((*worker->vm)->DetachCurrentThread(worker->vm) != JNI_OK
			&& worker->result == 0)
	{
		worker->result = -1;
	}

worker_done:
	/*
	 * This is the worker's last access to runtime. Once the count reaches
	 * zero, shutdown may safely stop the JVM and later destroy runtime state.
	 */
	ck_runtime_dispatch_worker_leave(runtime);
	handoff = InterlockedCompareExchange(&worker->ownership_state, 2, 0);
	if (handoff == 1
			&& InterlockedCompareExchange(&worker->ownership_state, 3, 1) == 1)
	{
		free(worker);
	}
	return exit_code;
}

int ck_runtime_dispatch_async_smoke(ck_runtime_t *runtime,
	ck_request_t *requests, size_t request_count)
{
	struct ck_worker_args *worker;
	uintptr_t thread_value;
	HANDLE thread;
	DWORD wait_result;
	DWORD wait_error;
	int rejected;
	JavaVM *vm;
	int worker_result;
	LONG handoff;

	if (runtime == NULL || requests == NULL || request_count == 0
			|| !runtime->sync_initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&runtime->lock);
	vm = runtime->vm;
	rejected = !runtime->sync_initialized || runtime->shutdown_requested
			|| runtime->shutdown_complete || runtime->shutdown_joining
			|| vm == NULL
			|| runtime->active_dispatch_workers == ULONG_MAX;
	if (!rejected)
	{
		++runtime->active_dispatch_workers;
	}
	LeaveCriticalSection(&runtime->lock);
	if (rejected)
	{
		return -ERROR_SHUTDOWN_IN_PROGRESS;
	}

	worker = (struct ck_worker_args *)calloc(1, sizeof(*worker));
	if (worker == NULL)
	{
		ck_runtime_dispatch_worker_leave(runtime);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	worker->runtime = runtime;
	worker->vm = vm;
	worker->requests = requests;
	worker->request_count = request_count;

	thread_value = _beginthreadex(NULL, 0, ck_worker_main, worker, 0, NULL);
	if (thread_value == 0)
	{
		int error = errno == 0 ? ERROR_NOT_ENOUGH_MEMORY : errno;
		free(worker);
		ck_runtime_dispatch_worker_leave(runtime);
		return -error;
	}
	thread = (HANDLE)thread_value;
	wait_result = ck_runtime_wait_for_single_object(thread, INFINITE,
			CK_RUNTIME_WAIT_SITE_DISPATCH_WORKER);
	if (wait_result != WAIT_OBJECT_0)
	{
		wait_error = GetLastError();
		if (wait_error == ERROR_SUCCESS)
		{
			wait_error = ERROR_GEN_FAILURE;
		}
		fprintf(stderr,
				"CKARTA_DISPATCH_WORKER_JOIN_ERROR wait=%lu os_error=%lu\n",
				(unsigned long)wait_result, (unsigned long)wait_error);
		EnterCriticalSection(&runtime->lock);
		runtime->shutdown_requested = 1;
		if (runtime->shutdown_status == 0)
		{
			runtime->shutdown_status = -(int)wait_error;
		}
		WakeConditionVariable(&runtime->condition);
		LeaveCriticalSection(&runtime->lock);

		/*
		 * Transfer argument ownership to the worker unless it has already
		 * completed its final runtime access. This avoids both use-after-free
		 * and leaking the argument if the injected/real wait failure races
		 * with a fast worker exit.
		 */
		handoff = InterlockedCompareExchange(&worker->ownership_state, 1, 0);
		if (handoff == 2)
		{
			free(worker);
		}
		(void)CloseHandle(thread);
		return -(int)wait_error;
	}

	(void)CloseHandle(thread);
	worker_result = worker->result;
	free(worker);
	return worker_result;
}

int ck_runtime_poll_completion(ck_runtime_t *runtime, ck_request_t *requests,
	size_t request_count)
{
	ck_completion_record_t completion;
	int result;
	size_t i;

	if (runtime == NULL || requests == NULL || request_count == 0
			|| !runtime->completion_queue_initialized)
	{
		return -1;
	}

	result = ck_completion_queue_pop(&runtime->completion_queue, &completion);
	if (result <= 0)
	{
		return result;
	}

	for (i = 0; i < request_count; i++)
	{
		if (completion.request_id == requests[i].descriptor.request_id
				&& completion.owner_token == requests[i].descriptor.owner_token
				&& completion.lifetime_token == requests[i].descriptor.lifetime_token
				&& completion.cycle_id == 1U)
		{
			printf("CKARTA_DISPATCH handle=%llu owner=%llu lifetime=%llu result=%lld status=%d\n",
					(unsigned long long)completion.request_id,
					(unsigned long long)completion.owner_token,
					(unsigned long long)completion.lifetime_token,
					(long long)completion.result,
					(int)completion.status);
			if (completion.status == 0)
			{
				result = ck_request_finish(&requests[i]);
				return result == 0 ? 1 : (result == 1 ? 2 : -1);
			}
			{
				ck_error_t error;
				ck_error_category_t category;
				ck_error_code_t code;
				int32_t http_status;
				if (completion.status == -2)
				{
					category = CK_ERROR_CATEGORY_RESOURCE;
					code = CK_ERROR_CODE_RESOURCE_EXHAUSTED;
					http_status = 503;
				}
				else if (completion.status == -1)
				{
					category = CK_ERROR_CATEGORY_APPLICATION;
					code = CK_ERROR_CODE_APPLICATION_EXCEPTION;
					http_status = 500;
				}
				else
				{
					/*
					 * An unknown completion status violates the private JNI
					 * completion ABI. Do not turn a runtime invariant failure
					 * into an ordinary request-level HTTP 500.
					 */
					if (completion.status
							== CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR)
					{
						fprintf(stderr,
								"CKARTA_FATAL_JAVA_TASK_ERROR request=%llu\n",
								(unsigned long long)completion.request_id);
					}
					else
					{
						fprintf(stderr,
								"CKARTA_FATAL_COMPLETION_STATUS request=%llu status=%d\n",
								(unsigned long long)completion.request_id,
								(int)completion.status);
					}
					if (runtime->sync_initialized)
					{
						EnterCriticalSection(&runtime->lock);
						if (runtime->shutdown_status == 0)
						{
							runtime->shutdown_status = -ERROR_INVALID_DATA;
						}
						runtime->shutdown_requested = 1;
						WakeConditionVariable(&runtime->condition);
						LeaveCriticalSection(&runtime->lock);
					}
					return CK_RUNTIME_COMPLETION_FATAL;
				}
				ck_error_init(&error);
				if (ck_error_set(&error, category, code, http_status,
						CK_ERROR_FLAG_CLIENT_VISIBLE, 2,
						requests[i].descriptor.request_id) != 0)
				{
					return -1;
				}
				result = ck_request_fail(&requests[i], &error);
				return result == 0 ? -2 : (result == 1 ? 2 : -1);
			}
		}
	}
	return -3;
}

int ck_runtime_wait_for_completions(ck_runtime_t *runtime, uint32_t timeout_ms)
{
	if (runtime == NULL || !runtime->completion_queue_initialized)
		return -ERROR_INVALID_PARAMETER;
	return ck_completion_queue_wait(&runtime->completion_queue, timeout_ms);
}

int ck_runtime_init(ck_runtime_t *runtime, const char *class_path)
{
	uintptr_t thread_value;
	DWORD wait_result;
	DWORD wait_error;
	int status;
	int bootstrap_done;
	JavaVM *vm;

	if (runtime == NULL || class_path == NULL || class_path[0] == '\0'
			|| runtime->sync_initialized)
		return -ERROR_INVALID_PARAMETER;

	memset(runtime, 0, sizeof(*runtime));
	runtime->class_path = class_path;
	InitializeCriticalSection(&runtime->lock);
	InitializeConditionVariable(&runtime->condition);
	runtime->sync_initialized = 1;

	status = ck_completion_queue_init(&runtime->completion_queue);
	if (status != 0)
	{
		DeleteCriticalSection(&runtime->lock);
		runtime->sync_initialized = 0;
		return status;
	}
	runtime->completion_queue_initialized = 1;

	thread_value = _beginthreadex(NULL, 0, ck_bootstrap_main, runtime, 0, NULL);
	if (thread_value == 0)
	{
		status = errno == 0 ? -ERROR_NOT_ENOUGH_MEMORY : -errno;
		if (ck_completion_queue_destroy(&runtime->completion_queue) != 0)
		{
			EnterCriticalSection(&runtime->lock);
			runtime->shutdown_complete = 1;
			runtime->shutdown_status = status;
			LeaveCriticalSection(&runtime->lock);
			return status;
		}
		DeleteCriticalSection(&runtime->lock);
		memset(runtime, 0, sizeof(*runtime));
		return status;
	}
	runtime->bootstrap_thread = (HANDLE)thread_value;
	runtime->bootstrap_thread_started = 1;

	EnterCriticalSection(&runtime->lock);
	while (!runtime->bootstrap_done)
	{
		if (!SleepConditionVariableCS(&runtime->condition, &runtime->lock, INFINITE))
		{
			DWORD error = GetLastError();
			runtime->shutdown_requested = 1;
			runtime->shutdown_status = -(int)(error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : error);
			WakeConditionVariable(&runtime->condition);
			break;
		}
	}
	status = runtime->bootstrap_status;
	bootstrap_done = runtime->bootstrap_done;
	LeaveCriticalSection(&runtime->lock);

	if (!bootstrap_done || status != 0)
	{
		wait_result = ck_runtime_wait_for_single_object(runtime->bootstrap_thread,
			INFINITE, CK_RUNTIME_WAIT_SITE_BOOTSTRAP_INIT);
		if (wait_result != WAIT_OBJECT_0)
		{
			wait_error = GetLastError();
			if (wait_error == ERROR_SUCCESS)
			{
				wait_error = ERROR_GEN_FAILURE;
			}
			if (status == 0)
			{
				status = -(int)wait_error;
			}
			fprintf(stderr,
					"CKARTA_BOOTSTRAP_JOIN_ERROR wait=%lu os_error=%lu status=%d\n",
					(unsigned long)wait_result,
					(unsigned long)wait_error, status);
			EnterCriticalSection(&runtime->lock);
			runtime->shutdown_requested = 1;
			if (runtime->shutdown_status == 0)
			{
				runtime->shutdown_status = status;
			}
			WakeConditionVariable(&runtime->condition);
			LeaveCriticalSection(&runtime->lock);
			/*
			 * The bootstrap thread may still reference runtime, its queue,
			 * and class_path. Preserve them; the caller must retain storage.
			 */
			return status == 0 ? -1 : status;
		}

		(void)CloseHandle(runtime->bootstrap_thread);
		EnterCriticalSection(&runtime->lock);
		runtime->bootstrap_thread = NULL;
		runtime->bootstrap_thread_started = 0;
		runtime->shutdown_complete = 1;
		if (status == 0 && runtime->shutdown_status != 0)
		{
			status = runtime->shutdown_status;
		}
		vm = runtime->vm;
		LeaveCriticalSection(&runtime->lock);

		/*
		 * DestroyJavaVM failure leaves vm, the closed queue, and its callback
		 * binding live. Do not free or clear any of that storage on rollback.
		 */
		if (vm != NULL)
		{
			return status == 0 ? -1 : status;
		}

		ck_runtime_destroy(runtime);
		return status == 0 ? -1 : status;
	}
	return 0;
}

int ck_runtime_shutdown(ck_runtime_t *runtime)
{
	HANDLE thread;
	DWORD wait_result;
	DWORD wait_error;
	int status;

	if (runtime == NULL || !runtime->sync_initialized)
		return -ERROR_INVALID_PARAMETER;

	EnterCriticalSection(&runtime->lock);
	for (;;)
	{
		if (runtime->shutdown_complete)
		{
			status = runtime->shutdown_status;
			LeaveCriticalSection(&runtime->lock);
			return status;
		}
		if (runtime->shutdown_joining)
		{
			/*
			 * A concurrent caller must not wait on a HANDLE that another
			 * caller may close. It can retry after the current owner returns.
			 */
			LeaveCriticalSection(&runtime->lock);
			return -ERROR_BUSY;
		}
		if (!runtime->bootstrap_thread_started
				|| runtime->bootstrap_thread == NULL)
		{
			LeaveCriticalSection(&runtime->lock);
			return -1;
		}

		/*
		 * Claim the sole right to wait for and close the bootstrap HANDLE.
		 * Other callers receive ERROR_BUSY and may retry after this owner returns.
		 */
		runtime->shutdown_requested = 1;
		runtime->shutdown_joining = 1;
		WakeConditionVariable(&runtime->condition);
		thread = runtime->bootstrap_thread;
		break;
	}
	LeaveCriticalSection(&runtime->lock);

	wait_result = ck_runtime_wait_for_single_object(thread, INFINITE,
			CK_RUNTIME_WAIT_SITE_SHUTDOWN);
	if (wait_result != WAIT_OBJECT_0)
	{
		wait_error = GetLastError();
		if (wait_error == ERROR_SUCCESS)
		{
			wait_error = ERROR_GEN_FAILURE;
		}
		fprintf(stderr,
				"CKARTA_SHUTDOWN_JOIN_ERROR wait=%lu os_error=%lu\n",
				(unsigned long)wait_result, (unsigned long)wait_error);
		EnterCriticalSection(&runtime->lock);
		if (runtime->shutdown_status == 0)
		{
			runtime->shutdown_status = -(int)wait_error;
		}
		runtime->shutdown_joining = 0;
		status = runtime->shutdown_status;
		WakeConditionVariable(&runtime->condition);
		LeaveCriticalSection(&runtime->lock);
		return status;
	}

	if (!CloseHandle(thread))
	{
		wait_error = GetLastError();
		if (wait_error == ERROR_SUCCESS)
		{
			wait_error = ERROR_GEN_FAILURE;
		}
		EnterCriticalSection(&runtime->lock);
		if (runtime->shutdown_status == 0)
		{
			runtime->shutdown_status = -(int)wait_error;
		}
		runtime->shutdown_joining = 0;
		status = runtime->shutdown_status;
		WakeConditionVariable(&runtime->condition);
		LeaveCriticalSection(&runtime->lock);
		return status;
	}

	EnterCriticalSection(&runtime->lock);
	if (runtime->bootstrap_thread == thread)
	{
		runtime->bootstrap_thread = NULL;
		runtime->bootstrap_thread_started = 0;
		runtime->shutdown_complete = 1;
	}
	runtime->shutdown_joining = 0;
	status = runtime->shutdown_status;
	WakeConditionVariable(&runtime->condition);
	LeaveCriticalSection(&runtime->lock);
	return status;
}

void ck_runtime_destroy(ck_runtime_t *runtime)
{
	if (runtime == NULL || !runtime->sync_initialized)
		return;
	EnterCriticalSection(&runtime->lock);
	if (!runtime->shutdown_complete || runtime->vm != NULL
			|| runtime->active_dispatch_workers != 0UL
			|| runtime->shutdown_joining)
	{
		LeaveCriticalSection(&runtime->lock);
		return;
	}
	LeaveCriticalSection(&runtime->lock);
	if (runtime->completion_queue_initialized)
	{
		if (ck_completion_queue_destroy(&runtime->completion_queue) != 0)
		{
			return;
		}
		runtime->completion_queue_initialized = 0;
	}
	DeleteCriticalSection(&runtime->lock);
	memset(runtime, 0, sizeof(*runtime));
}
