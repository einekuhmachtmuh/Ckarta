#ifndef CKARTA_TLS_POLICY_H
#define CKARTA_TLS_POLICY_H

#include <stddef.h>

#define CK_TLS_CLIENT_VERIFY_DEPTH_MAX 100
#define CK_TLS_SERVER_DNS_NAME_MAX 253U

/*
 * Accept an ASCII DNS name supplied in A-label form. This checks label
 * syntax only; it does not perform IDNA conversion or validate Punycode.
 * Wildcards and numeric dotted-quad IP literals are not accepted.
 */
static inline int ck_tls_server_dns_name_is_valid(const char *name)
{
	size_t length = 0;
	size_t label_length = 0;
	size_t label_count = 1;
	int label_numeric = 1;
	int all_labels_numeric = 1;
	int previous_hyphen = 0;

	if (name == NULL)
	{
		return 0;
	}
	while (name[length] != '\0')
	{
		unsigned char ch = (unsigned char)name[length];

		if (length >= CK_TLS_SERVER_DNS_NAME_MAX)
		{
			return 0;
		}
		if (ch == '.')
		{
			if (label_length == 0 || previous_hyphen)
			{
				return 0;
			}
			if (!label_numeric)
			{
				all_labels_numeric = 0;
			}
			label_count++;
			label_length = 0;
			label_numeric = 1;
			previous_hyphen = 0;
			length++;
			continue;
		}
		if (!((ch >= 'A' && ch <= 'Z') ||
				(ch >= 'a' && ch <= 'z') ||
				(ch >= '0' && ch <= '9') || ch == '-'))
		{
			return 0;
		}
		if (label_length == 0 && ch == '-')
		{
			return 0;
		}
		if (ch < '0' || ch > '9')
		{
			label_numeric = 0;
		}
		previous_hyphen = (ch == '-');
		label_length++;
		if (label_length > 63U)
		{
			return 0;
		}
		length++;
	}
	if (length == 0 || label_length == 0 || previous_hyphen)
	{
		return 0;
	}
	if (!label_numeric)
	{
		all_labels_numeric = 0;
	}
	if (label_count == 4U && all_labels_numeric)
	{
		return 0;
	}
	return 1;
}

#endif
