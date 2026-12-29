#include "../../c/jni/ck_request.h"

#include <assert.h>
#include <process.h>
#include <string.h>
#include <windows.h>

typedef struct race_args
{
	ck_request_t *request;
	int result;
} race_args_t;

static unsigned __stdcall fail_thread(void *argument)
{
	race_args_t *args = (race_args_t *)argument;
	ck_error_t error;
	ck_error_init(&error);
	assert(ck_error_set(&error, CK_ERROR_CATEGORY_APPLICATION,
			CK_ERROR_CODE_APPLICATION_EXCEPTION, 500,
			CK_ERROR_FLAG_CLIENT_VISIBLE, 4,
			args->request->descriptor.request_id) == 0);
	args->result = ck_request_fail(args->request, &error);
	return 0;
}

static unsigned __stdcall cancel_thread(void *argument)
{
	race_args_t *args = (race_args_t *)argument;
	args->result = ck_request_cancel(args->request);
	return 0;
}

static unsigned __stdcall finish_thread(void *argument)
{
	race_args_t *args = (race_args_t *)argument;
	args->result = ck_request_finish(args->request);
	return 0;
}

static int init_request(ck_request_t *request, ck_request_descriptor_t *descriptor,
		unsigned char *body, uint64_t request_id)
{
	memset(descriptor, 0, sizeof(*descriptor));
	descriptor->abi_version = CK_JNI_ABI_VERSION;
	descriptor->struct_size = sizeof(*descriptor);
	descriptor->feature_flags = CK_REQUEST_FEATURE_DIRECT_BUFFER;
	descriptor->ownership_flags = CK_REQUEST_OWNS_NATIVE_STORAGE |
			CK_REQUEST_JAVA_BORROWS_BUFFER;
	descriptor->owner_token = request_id + 1;
	descriptor->lifetime_token = request_id + 2;
	descriptor->request_id = request_id;
	descriptor->body = body;
	descriptor->body_length = 1;
	return ck_request_init(request, descriptor);
}

static void join_pair(uintptr_t first, uintptr_t second)
{
	HANDLE threads[2];

	assert(first != 0 && second != 0);
	threads[0] = (HANDLE)first;
	threads[1] = (HANDLE)second;
	assert(WaitForMultipleObjects(2, threads, TRUE, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(threads[0]));
	assert(CloseHandle(threads[1]));
}

int main(void)
{
	unsigned char body[] = "x";
	ck_request_descriptor_t descriptor;
	ck_request_t request;
	race_args_t cancel = { 0 };
	race_args_t finish = { 0 };
	uintptr_t cancel_thread_id;
	uintptr_t finish_thread_id;
	int winners;

	assert(init_request(&request, &descriptor, body, 101) == 0);
	assert(ck_request_begin(&request) == 0);
	cancel.request = &request;
	finish.request = &request;
	cancel_thread_id = _beginthreadex(NULL, 0, cancel_thread,
			&cancel, 0, NULL);
	finish_thread_id = _beginthreadex(NULL, 0, finish_thread,
			&finish, 0, NULL);
	join_pair(cancel_thread_id, finish_thread_id);
	winners = (cancel.result == 0) + (finish.result == 0);
	assert(winners == 1);
	assert(ck_request_state(&request) == CK_REQUEST_CANCELLING
			|| ck_request_state(&request) == CK_REQUEST_COMPLETED);
	if (ck_request_state(&request) == CK_REQUEST_CANCELLING)
	{
		assert(ck_request_finish(&request) == 1);
	}

	assert(init_request(&request, &descriptor, body, 202) == 0);
	assert(ck_request_begin(&request) == 0);
	assert(ck_request_finish(&request) == 0);
	assert(ck_request_cancel(&request) == 1);
	assert(ck_request_state(&request) == CK_REQUEST_COMPLETED);

	assert(init_request(&request, &descriptor, body, 303) == 0);
	assert(ck_request_begin(&request) == 0);
	cancel.request = &request;
	finish.request = &request;
	cancel_thread_id = _beginthreadex(NULL, 0, fail_thread,
			&finish, 0, NULL);
	finish_thread_id = _beginthreadex(NULL, 0, finish_thread,
			&cancel, 0, NULL);
	join_pair(cancel_thread_id, finish_thread_id);
	winners = (finish.result == 0) + (cancel.result == 0);
	assert(winners == 1);
	assert(ck_request_state(&request) == CK_REQUEST_FAILED
			|| ck_request_state(&request) == CK_REQUEST_COMPLETED);
	if (ck_request_state(&request) == CK_REQUEST_FAILED)
	{
		assert(ck_request_error(&request) != NULL);
		assert(ck_request_error(&request)->code == CK_ERROR_CODE_APPLICATION_EXCEPTION);
		assert(ck_request_finish(&request) == 1);
	}
	return 0;
}
