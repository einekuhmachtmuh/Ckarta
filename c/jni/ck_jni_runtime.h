#ifndef CKARTA_JNI_RUNTIME_H
#define CKARTA_JNI_RUNTIME_H

#include <windows.h>
#include <jni.h>
#include <stddef.h>
#include <stdint.h>

#include "ck_request.h"
#include "../completion/ck_completion_queue.h"

#define CK_RUNTIME_COMPLETION_FATAL (-4)
/* Java task Error: report fatal completion, trigger controlled shutdown. */
#define CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR INT32_MIN

typedef jint (JNICALL *ck_jni_create_java_vm_fn_t)(
		JavaVM **pvm, void **penv, void *args);

struct ck_runtime
{
	JavaVM *vm;
	HMODULE jvm_module;
	/* Valid only while jvm_module remains loaded. */
	ck_jni_create_java_vm_fn_t create_java_vm;
	DLL_DIRECTORY_COOKIE java_bin_cookie;
	HANDLE bootstrap_thread;
	CRITICAL_SECTION lock;
	CONDITION_VARIABLE condition;
	/* Borrowed; must remain valid until the bootstrap thread has exited. */
	const char *class_path;
	int bootstrap_done;
	int bootstrap_status;
	int shutdown_requested;
	int shutdown_status;
	/* Protected by lock; join owner is exclusive across shutdown callers. */
	int shutdown_joining;
	/* Protected by lock; includes workers that have not joined cleanly. */
	unsigned long active_dispatch_workers;
	int sync_initialized;
	int bootstrap_thread_started;
	int shutdown_complete;
	ck_completion_queue_t completion_queue;
	int completion_queue_initialized;
};

typedef struct ck_runtime ck_runtime_t;

/*
 * runtime must be zero-initialized and unused. If init returns with
 * sync_initialized still set, its storage is pinned by an unfinished
 * bootstrap/JVM teardown; do not reinitialize or overwrite it.
 */
int ck_runtime_init(ck_runtime_t *runtime, const char *class_path);
/*
 * The runtime must outlive this call. Request objects and borrowed body
 * buffers must remain owned until their matching completion is consumed.
 * If the worker wait fails, shutdown must drain active_dispatch_workers
 * before runtime/VM storage can be destroyed.
 */
int ck_runtime_dispatch_async_smoke(ck_runtime_t *runtime, ck_request_t *requests,
		size_t request_count);
int ck_runtime_poll_completion(ck_runtime_t *runtime, ck_request_t *requests,
		size_t request_count);
int ck_runtime_wait_for_completions(ck_runtime_t *runtime,
		uint32_t timeout_ms);
int ck_runtime_shutdown(ck_runtime_t *runtime);
void ck_runtime_destroy(ck_runtime_t *runtime);

#ifdef CKARTA_TEST_BUILD
enum ck_runtime_test_wait_site
{
	CK_RUNTIME_TEST_WAIT_BOOTSTRAP_INIT = 1,
	CK_RUNTIME_TEST_WAIT_DISPATCH_WORKER = 2,
	CK_RUNTIME_TEST_WAIT_SHUTDOWN = 3
};

void ck_runtime_test_fail_next_wait(enum ck_runtime_test_wait_site site,
		DWORD error);
HANDLE ck_runtime_test_take_failed_wait_handle(void);
jint ck_runtime_test_destroy_jvm(ck_runtime_t *runtime);
int ck_runtime_test_bind_completion_queue(ck_completion_queue_t *queue);
void ck_runtime_test_unbind_completion_queue(ck_completion_queue_t *queue);
jint ck_runtime_test_publish_completion(jlong request_id, jlong owner_token,
		jlong lifetime_token, jlong cycle_id, jlong result, jint status);
#endif

#endif
