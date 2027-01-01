#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static volatile int sanitizer_probe_sink;

static int run_address_probe(void)
{
	volatile size_t index = 8U;
	volatile unsigned char *buffer;

	buffer = (volatile unsigned char *)malloc(8U);
	if (buffer == NULL)
	{
		return 3;
	}

	buffer[index] = 0x42U;
	free((void *)buffer);
	return 0;
}

static int run_undefined_probe(void)
{
	volatile int left = INT_MAX;
	volatile int right = 1;

	sanitizer_probe_sink = left + right;
	return 0;
}

int main(int argument_count, char **arguments)
{
	if (argument_count != 2)
	{
		return 2;
	}

	if (strcmp(arguments[1], "address") == 0)
	{
		return run_address_probe();
	}

	if (strcmp(arguments[1], "undefined") == 0)
	{
		return run_undefined_probe();
	}

	return 2;
}
