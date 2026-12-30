#include "../../c/jni/ck_jni_runtime.h"
#include "../../c/http/ck_http_parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define CK_TEST_REQUEST_ID UINT64_C(0xC4A7C)
#define CK_TEST_OWNER_TOKEN UINT64_C(0xC4A7D)
#define CK_TEST_LIFETIME_TOKEN UINT64_C(0xC4A7E)
#define CK_TEST_FATAL_REQUEST_ID UINT64_C(0xC4A80)
#define CK_TEST_FATAL_OWNER_TOKEN UINT64_C(0xC4A81)
#define CK_TEST_FATAL_LIFETIME_TOKEN UINT64_C(0xC4A82)

static ck_runtime_t runtime;
static ck_request_t request;
static ck_request_t fatal_request;

static int call_java_test_support(const char *method_name)
{
	JNIEnv *env = NULL;
	jclass support_class = NULL;
	jmethodID method;
	jint status;
	int result = -1;

	if (runtime.vm == NULL || method_name == NULL)
	{
		return -1;
	}

	status = (*runtime.vm)->AttachCurrentThread(runtime.vm,
			(void **)&env, NULL);
	if (status != JNI_OK || env == NULL)
	{
		fprintf(stderr, "CKARTA_TEST_JNI_ATTACH_ERROR status=%d\n",
				(int)status);
		return -1;
	}

	support_class = (*env)->FindClass(env,
			"org/ckarta/bootstrap/CkartaRuntimeTestSupport");
	if (support_class == NULL || (*env)->ExceptionCheck(env))
	{
		goto done;
	}

	method = (*env)->GetStaticMethodID(env, support_class, method_name, "()V");
	if (method == NULL || (*env)->ExceptionCheck(env))
	{
		goto done;
	}

	(*env)->CallStaticVoidMethod(env, support_class, method);
	if ((*env)->ExceptionCheck(env))
	{
		goto done;
	}
	result = 0;

done:
	if ((*env)->ExceptionCheck(env))
	{
		(*env)->ExceptionDescribe(env);
		(*env)->ExceptionClear(env);
	}
	if (support_class != NULL)
	{
		(*env)->DeleteLocalRef(env, support_class);
	}
	if ((*runtime.vm)->DetachCurrentThread(runtime.vm) != JNI_OK)
	{
		result = -1;
	}
	return result;
}

static int initialize_request(ck_request_t *target, uint64_t request_id,
		uint64_t owner_token, uint64_t lifetime_token)
{
	static const char wire_request[] =
			"GET /native-rejection HTTP/1.1\r\n"
			"Host: localhost\r\n"
			"\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed = 0;
	ck_http_parse_result_t parse_result;

	ck_http_parser_init(&parser);
	parse_result = ck_http_parser_feed(&parser, wire_request,
			sizeof(wire_request) - 1U, &consumed, &parsed);
	if (parse_result != CK_HTTP_PARSE_COMPLETE
			|| consumed != sizeof(wire_request) - 1U)
	{
		fprintf(stderr, "CKARTA_TEST_HTTP_PARSE_ERROR result=%d consumed=%zu\n",
				(int)parse_result, consumed);
		return -1;
	}

	return ck_request_init_http(target, &parsed, NULL, 0U,
			request_id, owner_token, lifetime_token);
}

static int call_java_submit_fatal_error_task(void)
{
	JNIEnv *env = NULL;
	jclass support_class = NULL;
	jmethodID method;
	jint status;
	int result = -1;

	if (runtime.vm == NULL)
	{
		return -1;
	}
	status = (*runtime.vm)->AttachCurrentThread(runtime.vm,
			(void **)&env, NULL);
	if (status != JNI_OK || env == NULL)
	{
		return -1;
	}
	support_class = (*env)->FindClass(env,
			"org/ckarta/bootstrap/CkartaRuntimeTestSupport");
	if (support_class == NULL || (*env)->ExceptionCheck(env))
	{
		goto done;
	}
	method = (*env)->GetStaticMethodID(env, support_class,
			"submitFatalErrorTask", "(JJJ)V");
	if (method == NULL || (*env)->ExceptionCheck(env))
	{
		goto done;
	}
	(*env)->CallStaticVoidMethod(env, support_class, method,
			(jlong)CK_TEST_FATAL_REQUEST_ID,
			(jlong)CK_TEST_FATAL_OWNER_TOKEN,
			(jlong)CK_TEST_FATAL_LIFETIME_TOKEN);
	if ((*env)->ExceptionCheck(env))
	{
		goto done;
	}
	result = 0;

done:
	if ((*env)->ExceptionCheck(env))
	{
		(*env)->ExceptionDescribe(env);
		(*env)->ExceptionClear(env);
	}
	if (support_class != NULL)
	{
		(*env)->DeleteLocalRef(env, support_class);
	}
	if ((*runtime.vm)->DetachCurrentThread(runtime.vm) != JNI_OK)
	{
		result = -1;
	}
	return result;
}

int main(int argc, char **argv)
{
	const ck_error_t *error;
	ck_completion_record_t unexpected_completion;
	int result;
	int test_passed = 0;
	int runtime_initialized = 0;
	int saturation_attempted = 0;
	int fatal_test_passed = 0;
	int expected_shutdown_status = 0;
	int cleanup_status = 0;

	if (argc != 2 || argv[1] == NULL || argv[1][0] == '\0')
	{
		fprintf(stderr, "Usage: %s <Windows Java class path>\n", argv[0]);
		return EXIT_FAILURE;
	}

	if (initialize_request(&request, CK_TEST_REQUEST_ID,
			CK_TEST_OWNER_TOKEN, CK_TEST_LIFETIME_TOKEN) != 0
			|| initialize_request(&fatal_request, CK_TEST_FATAL_REQUEST_ID,
					CK_TEST_FATAL_OWNER_TOKEN,
					CK_TEST_FATAL_LIFETIME_TOKEN) != 0)
	{
		fprintf(stderr, "CKARTA_TEST_REQUEST_INIT_ERROR\n");
		return EXIT_FAILURE;
	}

	result = ck_runtime_init(&runtime, argv[1]);
	if (result != 0)
	{
		fprintf(stderr, "CKARTA_TEST_RUNTIME_INIT_ERROR=%d\n", result);
		if (runtime.bootstrap_thread_started)
		{
			(void)ck_runtime_shutdown(&runtime);
		}
		ck_runtime_destroy(&runtime);
		return EXIT_FAILURE;
	}
	runtime_initialized = 1;

	saturation_attempted = 1;
	if (call_java_test_support("saturateExecutor") != 0)
	{
		fprintf(stderr, "CKARTA_TEST_EXECUTOR_SATURATION_ERROR\n");
		goto cleanup;
	}

	result = ck_runtime_dispatch_async_smoke(&runtime, &request, 1U);
	if (result != -1)
	{
		fprintf(stderr, "CKARTA_TEST_DISPATCH_RESULT_ERROR=%d\n", result);
		goto cleanup;
	}
	if (ck_request_state(&request) != CK_REQUEST_FAILED)
	{
		fprintf(stderr, "CKARTA_TEST_REQUEST_STATE_ERROR=%d\n",
				(int)ck_request_state(&request));
		goto cleanup;
	}

	error = ck_request_error(&request);
	if (error == NULL
			|| error->category != CK_ERROR_CATEGORY_RESOURCE
			|| error->code != CK_ERROR_CODE_RESOURCE_EXHAUSTED
			|| error->http_status != 503
			|| error->flags != CK_ERROR_FLAG_CLIENT_VISIBLE
			|| error->phase != 1U
			|| error->request_id != CK_TEST_REQUEST_ID)
	{
		fprintf(stderr, "CKARTA_TEST_REQUEST_ERROR_RECORD_MISMATCH\n");
		goto cleanup;
	}

	if (ck_completion_queue_pop(&runtime.completion_queue,
			&unexpected_completion) != 0)
	{
		fprintf(stderr, "CKARTA_TEST_REJECTED_REQUEST_PUBLISHED_COMPLETION\n");
		goto cleanup;
	}

	printf("CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK\n");
	test_passed = 1;

	/* Release the saturation task before submitting the accepted fatal task. */
	if (call_java_test_support("releaseSaturatedExecutor") != 0)
	{
		fprintf(stderr, "CKARTA_TEST_EXECUTOR_RELEASE_ERROR\n");
		goto cleanup;
	}
	saturation_attempted = 0;

	if (ck_request_begin(&fatal_request) != 0)
	{
		fprintf(stderr, "CKARTA_TEST_FATAL_REQUEST_BEGIN_ERROR\n");
		goto cleanup;
	}
	if (call_java_submit_fatal_error_task() != 0)
	{
		fprintf(stderr, "CKARTA_TEST_FATAL_TASK_SUBMIT_ERROR\n");
		goto cleanup;
	}
	result = ck_runtime_wait_for_completions(&runtime, 5000U);
	if (result != 1)
	{
		fprintf(stderr, "CKARTA_TEST_FATAL_COMPLETION_WAIT_ERROR=%d\n", result);
		goto cleanup;
	}
	result = ck_runtime_poll_completion(&runtime, &fatal_request, 1U);
	if (result != CK_RUNTIME_COMPLETION_FATAL
			|| ck_request_state(&fatal_request) != CK_REQUEST_RUNNING
			|| ck_request_error(&fatal_request) != NULL
			|| runtime.shutdown_requested != 1
			|| runtime.shutdown_status != -ERROR_INVALID_DATA)
	{
		fprintf(stderr, "CKARTA_TEST_FATAL_COMPLETION_CLASSIFICATION_ERROR=%d\n",
				result);
		goto cleanup;
	}
	expected_shutdown_status = -ERROR_INVALID_DATA;
	fatal_test_passed = 1;
	printf("CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK\n");

cleanup:
	if (saturation_attempted
			&& call_java_test_support("releaseSaturatedExecutor") != 0)
	{
		fprintf(stderr, "CKARTA_TEST_EXECUTOR_RELEASE_ERROR\n");
		cleanup_status = -1;
	}
	if (runtime_initialized)
	{
		result = ck_runtime_shutdown(&runtime);
		if (result != expected_shutdown_status)
		{
			fprintf(stderr,
					"CKARTA_TEST_RUNTIME_SHUTDOWN_ERROR expected=%d actual=%d\n",
					expected_shutdown_status, result);
			cleanup_status = -1;
		}
	}
	ck_runtime_destroy(&runtime);
	if (runtime.sync_initialized)
	{
		fprintf(stderr, "CKARTA_TEST_RUNTIME_RETAINED_AFTER_SHUTDOWN\n");
		cleanup_status = -1;
	}

	if (test_passed && cleanup_status == 0)
	{
		printf("CKARTA_JNI_NATIVE_REJECTION_CLEANUP_OK\n");
		return EXIT_SUCCESS;
	}
	return EXIT_FAILURE;
}
