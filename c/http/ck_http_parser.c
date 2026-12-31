#include "ck_http_parser.h"

#include <ctype.h>
#include <string.h>

static int is_tchar(unsigned char c)
{
	return c != 0 && ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')
			|| (c >= 'a' && c <= 'z') || c == '!' || c == '#' || c == '$'
			|| c == '%' || c == '&' || c == '\'' || c == '*' || c == '+'
			|| c == '-' || c == '.' || c == '^' || c == '_' || c == 0x60
			|| c == '|' || c == '~');
}

static int span_equal_ci(ck_http_span_t span, const char *literal)
{
	size_t length = strlen(literal);

	if (span.length != length)
	{
		return 0;
	}
	for (size_t i = 0; i < length; i++)
	{
		if (tolower((unsigned char)span.data[i]) !=
				tolower((unsigned char)literal[i]))
		{
			return 0;
		}
	}
	return 1;
}

static void trim_ows(ck_http_span_t *span)
{
	size_t start = 0;
	size_t end = span->length;

	while (start < end && (span->data[start] == ' '
			|| span->data[start] == '\t'))
	{
		start++;
	}
	while (end > start && (span->data[end - 1] == ' '
			|| span->data[end - 1] == '\t'))
	{
		end--;
	}
	span->data += start;
	span->length = end - start;
}

static int parse_uint64(ck_http_span_t span, uint64_t *value)
{
	uint64_t result = 0;

	if (span.length == 0)
	{
		return 0;
	}
	for (size_t i = 0; i < span.length; i++)
	{
		unsigned char digit = (unsigned char)span.data[i];
		if (digit < '0' || digit > '9')
		{
			return 0;
		}
		if (result > (UINT64_MAX - (uint64_t)(digit - '0')) / 10u)
		{
			return 0;
		}
		result = result * 10u + (uint64_t)(digit - '0');
	}
	*value = result;
	return 1;
}

static int find_crlf(const char *buffer, size_t length, size_t start,
	size_t *line_end)
{
	for (size_t i = start; i + 1 < length; i++)
	{
		if (buffer[i] == '\r' && buffer[i + 1] == '\n')
		{
			*line_end = i;
			return 1;
		}
	}
	return 0;
}

static int valid_request_target(ck_http_span_t s)
{
	if (!s.length) return 0;
	for (size_t i=0;i<s.length;i++)
	{
		unsigned char c=(unsigned char)s.data[i];
		int unreserved=(c>='A'&&c<='Z')||(c>='a'&&c<='z')
				||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'||c=='~';
		int subdelim=c=='!'||c=='$'||c=='&'||c=='\''||c=='('||c==')'
				||c=='*'||c=='+'||c==','||c==';'||c=='=';
		if (c=='%')
		{
			if(i+2>=s.length)return 0;
			for(size_t j=1;j<=2;j++)
			{
				unsigned char h=(unsigned char)s.data[i+j];
				if(!((h>='0'&&h<='9')||(h>='A'&&h<='F')||(h>='a'&&h<='f')))return 0;
			}
			i+=2;continue;
		}
		if(!unreserved&&!subdelim&&c!=':'&&c!='/'&&c!='?'&&c!='@'&&c!='['&&c!=']')return 0;
	}
	return 1;
}

static int valid_request_target_form(ck_http_span_t method, ck_http_span_t target);

static int parse_request_line(const char *buffer,size_t end,
	ck_http_request_t *request,int *target_long)
{
	size_t method_end=0,target_start,target_end,version_start;
	ck_http_span_t target;
	while(method_end<end && buffer[method_end]!=' ')method_end++;
	if(!method_end||method_end>CK_HTTP_MAX_METHOD_BYTES||method_end==end)return 0;
	for(size_t i=0;i<method_end;i++)if(!is_tchar((unsigned char)buffer[i]))return 0;
	target_start=method_end+1;if(target_start>=end)return 0;
	target_end=target_start;
	while(target_end<end&&buffer[target_end]!=' ')
	{if(buffer[target_end]=='\t')return 0;target_end++;}
	if(target_end==target_start||target_end==end)return 0;
	if(target_end-target_start>CK_HTTP_MAX_TARGET_BYTES){*target_long=1;return 0;}
	target.data=buffer+target_start;target.length=target_end-target_start;
	if(!valid_request_target(target)
			||!valid_request_target_form(
				(ck_http_span_t){buffer,method_end},target))return 0;
	version_start=target_end+1;
	if(version_start>=end||end-version_start!=sizeof("HTTP/1.1")-1
			||memcmp(buffer+version_start,"HTTP/1.1",sizeof("HTTP/1.1")-1)!=0)return 0;
	request->method.data=buffer;request->method.length=method_end;
	request->target=target;request->version.data=buffer+version_start;
	request->version.length=end-version_start;return 1;
}

static int is_hex_digit(unsigned char c)
{return (c>='0'&&c<='9')||(c>='A'&&c<='F')||(c>='a'&&c<='f');}
static int valid_field_value(ck_http_span_t s)
{
	for(size_t i=0;i<s.length;i++){unsigned char c=(unsigned char)s.data[i];
		if(c=='\r'||c=='\n'||c==0||c==0x7f||(c<0x20&&c!='\t'))return 0;}
	return 1;
}
static int valid_ipv4(ck_http_span_t s)
{
	size_t start=0;
	unsigned parts=0;
	while(start<s.length)
	{
		size_t end=start;
		unsigned value=0;
		if(parts>=4)return 0;
		while(end<s.length&&s.data[end]!='.')
		{
			unsigned char c=(unsigned char)s.data[end];
			if(c<'0'||c>'9'||end-start>=3)return 0;
			value=value*10u+(unsigned)(c-'0');
			end++;
		}
		if(end==start||value>255u||(end-start>1&&s.data[start]=='0'))return 0;
		parts++;
		if(end==s.length)start=end;
		else {start=end+1;if(start==s.length)return 0;}
	}
	return parts==4;
}
static int ipv6_side(ck_http_span_t s,int allow_ipv4,size_t *groups)
{
	size_t start=0;
	while(start<s.length)
	{
		size_t end=start;
		int dotted=0;
		while(end<s.length&&s.data[end]!=':')
		{
			if(s.data[end]=='.')dotted=1;
			end++;
		}
		if(end==start)return 0;
		if(dotted)
		{
			ck_http_span_t v4={s.data+start,end-start};
			if(!allow_ipv4||end!=s.length||!valid_ipv4(v4))return 0;
			*groups+=2;
		}
		else
		{
			if(end-start>4)return 0;
			for(size_t i=start;i<end;i++)
				if(!is_hex_digit((unsigned char)s.data[i]))return 0;
			(*groups)++;
		}
		if(end==s.length)break;
		start=end+1;
		if(start==s.length)return 0;
	}
	return 1;
}
static int valid_ipv6(ck_http_span_t s)
{
	size_t compression=SIZE_MAX;
	size_t groups=0;
	if(!s.length)return 0;
	for(size_t i=0;i+1<s.length;i++)
	{
		if(s.data[i]==':'&&s.data[i+1]==':')
		{
			if(compression!=SIZE_MAX)return 0;
			compression=i++;
		}
	}
	if(compression==SIZE_MAX)
		return ipv6_side(s,1,&groups)&&groups==8;
	{
		ck_http_span_t left={s.data,compression};
		ck_http_span_t right={s.data+compression+2,s.length-compression-2};
		return ipv6_side(left,0,&groups)
				&&ipv6_side(right,1,&groups)&&groups<8;
	}
}
static int valid_ipvfuture(ck_http_span_t s)
{
	size_t p=1;
	if(s.length<4||(s.data[0]!='v'&&s.data[0]!='V'))return 0;
	while(p<s.length&&is_hex_digit((unsigned char)s.data[p]))p++;
	if(p==1||p>=s.length||s.data[p++]!='.'||p==s.length)return 0;
	for(;p<s.length;p++)
	{
		unsigned char c=(unsigned char)s.data[p];
		if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')
				||c=='-'||c=='.'||c=='_'||c=='~'||c=='!'||c=='$'||c=='&'
				||c=='\''||c=='('||c==')'||c=='*'||c=='+'||c==','||c==';'||c=='='||c==':'))
			return 0;
	}
	return 1;
}

static int valid_host(ck_http_span_t s)
{
	size_t end=s.length;
	if(!s.length)return 1;
	if(s.data[0]=='[')
	{
		size_t close=1;
		while(close<s.length&&s.data[close]!=']')close++;
		if(close==s.length||close==1)return 0;
		{
			ck_http_span_t literal={s.data+1,close-1};
			if(!valid_ipv6(literal)&&!valid_ipvfuture(literal))return 0;
		}
		if(close+1==s.length)return 1;
		if(s.data[close+1]!=':')return 0;
		for(size_t i=close+2;i<s.length;i++)if(s.data[i]<'0'||s.data[i]>'9')return 0;
		return 1;
	}
	for(size_t i=0;i<s.length;i++)if(s.data[i]==':')
		{if(end!=s.length)return 0;end=i;}
	if(!end)return 0;
	for(size_t i=0;i<end;i++)
	{
		unsigned char c=(unsigned char)s.data[i];
		if(c=='%')
		{
			if(i+2>=end||!is_hex_digit((unsigned char)s.data[i+1])
					||!is_hex_digit((unsigned char)s.data[i+2]))return 0;
			i+=2;
		}
		else if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')
				||c=='-'||c=='.'||c=='_'||c=='~'||c=='!'||c=='$'||c=='&'
				||c=='\''||c=='('||c==')'||c=='*'||c=='+'||c==','||c==';'||c=='='))
			return 0;
	}
	if(end<s.length)for(size_t i=end+1;i<s.length;i++)
		if(s.data[i]<'0'||s.data[i]>'9')return 0;
	return 1;
}

static int valid_uri_userinfo(ck_http_span_t userinfo)
{
	for (size_t i = 0; i < userinfo.length; i++)
	{
		unsigned char c = (unsigned char)userinfo.data[i];
		int unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
				|| (c >= '0' && c <= '9') || c == '-' || c == '.'
				|| c == '_' || c == '~';
		int subdelim = c == '!' || c == '$' || c == '&' || c == '\''
				|| c == '(' || c == ')' || c == '*' || c == '+'
				|| c == ',' || c == ';' || c == '=';
		if (c == '%')
		{
			if (i + 2 >= userinfo.length
					|| !is_hex_digit((unsigned char)userinfo.data[i + 1])
					|| !is_hex_digit((unsigned char)userinfo.data[i + 2]))
			{
				return 0;
			}
			i += 2;
		}
		else if (!unreserved && !subdelim && c != ':')
		{
			return 0;
		}
	}
	return 1;
}

static int span_equal_exact(ck_http_span_t span, const char *literal)
{
	size_t length = strlen(literal);
	return span.length == length && memcmp(span.data, literal, length) == 0;
}

static int valid_connect_authority(ck_http_span_t target)
{
	ck_http_span_t host;
	size_t port_start;

	if (!target.length) return 0;
	if (target.data[0] == '[')
	{
		size_t close = 1;
		while (close < target.length && target.data[close] != ']') close++;
		if (close == target.length || close + 1 >= target.length
				|| target.data[close + 1] != ':') return 0;
		host.data = target.data;
		host.length = close + 1;
		port_start = close + 2;
	}
	else
	{
		size_t colon = 0;
		while (colon < target.length && target.data[colon] != ':') colon++;
		if (colon == 0 || colon == target.length) return 0;
		for (size_t i = colon + 1; i < target.length; i++)
			if (target.data[i] == ':') return 0;
		host.data = target.data;
		host.length = colon;
		port_start = colon + 1;
	}
	if (!valid_host(host) || port_start == target.length) return 0;
	{
		uint32_t port = 0;
		for (size_t i = port_start; i < target.length; i++)
		{
			unsigned char digit = (unsigned char)target.data[i];
			if (digit < '0' || digit > '9') return 0;
			if (port > (65535u - (uint32_t)(digit - '0')) / 10u)
				return 0;
			port = port * 10u + (uint32_t)(digit - '0');
		}
	}
	return 1;
}

static int valid_absolute_uri_scheme(ck_http_span_t target)
{
	size_t position = 0;
	unsigned char first;

	if (!target.length) return 0;
	first = (unsigned char)target.data[position++];
	if (!((first >= 'A' && first <= 'Z')
			|| (first >= 'a' && first <= 'z'))) return 0;
	while (position < target.length && target.data[position] != ':')
	{
		unsigned char c = (unsigned char)target.data[position++];
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
				|| (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))
			return 0;
	}
	return position < target.length;
}


static int parse_absolute_target_authority(ck_http_span_t target,
	ck_http_span_t *authority)
{
	size_t scheme_end = 0;
	size_t authority_start;
	size_t authority_end;
	size_t userinfo_at;
	ck_http_span_t scheme;
	int http_scheme;
	int https_scheme;

	while (scheme_end < target.length && target.data[scheme_end] != ':')
	{
		scheme_end++;
	}
	if (scheme_end == target.length) return 0;

	scheme.data = target.data;
	scheme.length = scheme_end;
	http_scheme = span_equal_ci(scheme, "http");
	https_scheme = span_equal_ci(scheme, "https");
	authority_start = scheme_end + 1U;

	if (target.length - authority_start < 2U
			|| target.data[authority_start] != '/'
			|| target.data[authority_start + 1U] != '/')
	{
		if (http_scheme || https_scheme) return 0;
		authority->data = NULL;
		authority->length = 0;
		return 1;
	}

	authority_start += 2U;
	authority_end = authority_start;
	while (authority_end < target.length && target.data[authority_end] != '/'
			&& target.data[authority_end] != '?' && target.data[authority_end] != '#')
	{
		authority_end++;
	}

	userinfo_at = target.length;
	for (size_t i = authority_start; i < authority_end; i++)
	{
		if (target.data[i] == '@')
		{
			if (userinfo_at != target.length) return 0;
			userinfo_at = i;
		}
	}
	if (userinfo_at != target.length)
	{
		ck_http_span_t userinfo;

		if (http_scheme || https_scheme) return 0;
		userinfo.data = target.data + authority_start;
		userinfo.length = userinfo_at - authority_start;
		if (!valid_uri_userinfo(userinfo)) return 0;
	}

	{
		ck_http_span_t host_port;
		size_t host_port_start = userinfo_at == target.length
				? authority_start : userinfo_at + 1U;

		host_port.data = target.data + host_port_start;
		host_port.length = authority_end - host_port_start;
		if (!valid_host(host_port)) return 0;
		if ((http_scheme || https_scheme) && host_port.length == 0) return 0;
	}

	/* Preserve the URI authority bytes, including non-http(s) userinfo. */
	authority->data = target.data + authority_start;
	authority->length = authority_end - authority_start;
	return 1;
}

static int parse_effective_authority(const ck_http_request_t *request,
	ck_http_span_t host_header, ck_http_span_t *authority,
	ck_http_authority_source_t *source)
{
	if (span_equal_exact(request->target, "*")
			|| (request->target.length && request->target.data[0] == '/'))
	{
		*authority = host_header;
		*source = CK_HTTP_AUTHORITY_SOURCE_HOST_HEADER;
		return 1;
	}
	if (span_equal_exact(request->method, "CONNECT"))
	{
		*authority = request->target;
		*source = CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET;
		return 1;
	}
	if (!parse_absolute_target_authority(request->target, authority)) return 0;
	*source = CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET;
	return 1;
}

static int valid_request_target_form(ck_http_span_t method, ck_http_span_t target)
{
	if (span_equal_exact(target, "*"))
		return span_equal_exact(method, "OPTIONS");
	if (span_equal_exact(method, "CONNECT"))
		return valid_connect_authority(target);
	if (target.length && target.data[0] == '/')
	{
		for (size_t i = 0; i < target.length; i++)
			if (target.data[i] == '[' || target.data[i] == ']') return 0;
		return 1;
	}
	return valid_absolute_uri_scheme(target);
}

static int parse_host_header(const ck_http_request_t *r,
	ck_http_span_t *host)
{
	size_t count = 0;

	host->data = NULL;
	host->length = 0;
	for (size_t i = 0; i < r->header_count; i++)
	{
		if (span_equal_ci(r->headers[i].name, "Host"))
		{
			if (++count > 1 || !valid_host(r->headers[i].value)) return 0;
			*host = r->headers[i].value;
		}
	}
	return count == 1;
}

static int parse_content_length_headers(const ck_http_request_t *r,
	uint64_t *value,int *present)
{
	uint64_t canonical=0;int found=0;
	for(size_t i=0;i<r->header_count;i++)
	{
		ck_http_span_t src;size_t start=0;
		if(!span_equal_ci(r->headers[i].name,"Content-Length"))continue;
		src=r->headers[i].value;if(!src.length)return 0;
		for(;;)
		{
			size_t end=start;ck_http_span_t item;uint64_t n;
			while(end<src.length&&src.data[end]!=',')end++;
			item.data=src.data+start;item.length=end-start;trim_ows(&item);
			if(!parse_uint64(item,&n))return 0;
			if(!found){canonical=n;found=1;}else if(canonical!=n)return 0;
			if(end==src.length)break;
			start=end+1;if(start==src.length)return 0;
		}
	}
	*value=canonical;*present=found;return 1;
}

static void skip_ows(ck_http_span_t s,size_t *p)
{while(*p<s.length&&(s.data[*p]==' '||s.data[*p]=='\t'))(*p)++;}
static int consume_token(ck_http_span_t s,size_t *p,ck_http_span_t *t)
{
	size_t start=*p;while(*p<s.length&&is_tchar((unsigned char)s.data[*p]))(*p)++;
	if(*p==start)return 0;
	t->data=s.data+start;t->length=*p-start;return 1;
}
static int consume_quoted_string(ck_http_span_t s,size_t *p)
{
	if(*p>=s.length||s.data[*p]!='"')return 0;
	(*p)++;
	while(*p<s.length)
	{
		unsigned char c=(unsigned char)s.data[*p];
		if(c=='"'){(*p)++;return 1;}
		if(c=='\\')
		{
			(*p)++;if(*p>=s.length)return 0;c=(unsigned char)s.data[*p];
			if(!(c=='\t'||c==' '||(c>=0x21&&c<=0x7e)||c>=0x80))return 0;
			(*p)++;continue;
		}
		if(!(c=='\t'||c==' '||c==0x21||(c>=0x23&&c<=0x5b)
				||(c>=0x5d&&c<=0x7e)||c>=0x80))return 0;
		(*p)++;
	}
	return 0;
}
static int parse_connection_headers(const ck_http_request_t *r,int *close_required)
{
	int close=0;
	for(size_t i=0;i<r->header_count;i++)
	{
		ck_http_span_t src;size_t p=0;
		if(!span_equal_ci(r->headers[i].name,"Connection"))continue;
		src=r->headers[i].value;if(!src.length)return 0;
		for(;;)
		{
			ck_http_span_t token;skip_ows(src,&p);
			if(!consume_token(src,&p,&token))return 0;
			if(span_equal_ci(token,"close"))close=1;
			skip_ows(src,&p);if(p==src.length)break;
			if(src.data[p]!=',')return 0;
			p++;if(p==src.length)return 0;
		}
	}
	*close_required=close;return 1;
}

static int parse_transfer_coding(ck_http_span_t s,size_t *chunk_count,
	int *last,int *unsupported)
{
	size_t p=0;if(!s.length)return 0;
	for(;;)
	{
		ck_http_span_t coding;skip_ows(s,&p);
		if(!consume_token(s,&p,&coding))return 0;
		if(span_equal_ci(coding,"chunked"))
		{
			if(++(*chunk_count)>1)return 0;
			*last=1;
		}
		else {*unsupported=1;*last=0;}
		skip_ows(s,&p);
		while(p<s.length&&s.data[p]==';')
		{
			ck_http_span_t parameter;
			if(span_equal_ci(coding,"chunked"))return 0;
			p++;skip_ows(s,&p);
			if(!consume_token(s,&p,&parameter))return 0;
			skip_ows(s,&p);
			if(p>=s.length||s.data[p]!='=')return 0;
			p++;skip_ows(s,&p);
			if(p<s.length&&s.data[p]=='"')
			{if(!consume_quoted_string(s,&p))return 0;}
			else if(!consume_token(s,&p,&parameter))return 0;
			skip_ows(s,&p);
		}
		if(p==s.length)return 1;
		if(s.data[p]!=',')return 0;
		p++;if(p==s.length)return 0;
	}
}
static int parse_transfer_encoding_headers(const ck_http_request_t *r,
	int *present,int *chunked,int *unsupported)
{
	size_t count=0;int last=0,found=0;
	for(size_t i=0;i<r->header_count;i++)
	{
		if(!span_equal_ci(r->headers[i].name,"Transfer-Encoding"))continue;
		found=1;
		if(!parse_transfer_coding(r->headers[i].value,&count,&last,unsupported))return 0;
	}
	if(found&&!last)return 0;
	*present=found;*chunked=found&&last;return 1;
}

static ck_http_parse_result_t parse_header_block(
	ck_http_parser_t *parser,size_t header_end,ck_http_request_t *r)
{
	size_t start=0,end;uint64_t cl=0;
	ck_http_span_t host_header;
	int has_cl=0,has_te=0,te_chunked=0,unsupported=0,close=0,target_long=0;
	memset(r,0,sizeof(*r));
	if(!find_crlf(parser->buffer,header_end,0,&end)
			||!parse_request_line(parser->buffer,end,r,&target_long))
		return target_long?CK_HTTP_PARSE_URI_TOO_LONG:CK_HTTP_PARSE_BAD_REQUEST;
	start=end+2;
	while(start<header_end-2)
	{
		ck_http_span_t name,value;size_t colon=start;
		if(!find_crlf(parser->buffer,header_end,start,&end))return CK_HTTP_PARSE_BAD_REQUEST;
		if(end==start)break;
		if(r->header_count>=CK_HTTP_MAX_HEADERS)return CK_HTTP_PARSE_HEADER_TOO_LARGE;
		while(colon<end&&parser->buffer[colon]!=':')colon++;
		if(colon==start||colon>=end||colon-start>CK_HTTP_MAX_HEADER_NAME_BYTES)
			return CK_HTTP_PARSE_BAD_REQUEST;
		for(size_t i=start;i<colon;i++)
			if(!is_tchar((unsigned char)parser->buffer[i]))return CK_HTTP_PARSE_BAD_REQUEST;
		name.data=parser->buffer+start;name.length=colon-start;
		value.data=parser->buffer+colon+1;value.length=end-colon-1;
		if(!valid_field_value(value))return CK_HTTP_PARSE_BAD_REQUEST;
		trim_ows(&value);
		if(value.length>CK_HTTP_MAX_HEADER_VALUE_BYTES)return CK_HTTP_PARSE_HEADER_TOO_LARGE;
		r->headers[r->header_count].name=name;r->headers[r->header_count].value=value;
		r->header_count++;start=end+2;
	}
	if (!parse_host_header(r, &host_header)
			|| !parse_effective_authority(r, host_header, &r->effective_authority,
					&r->authority_source)
			|| !parse_content_length_headers(r, &cl, &has_cl)
			|| !parse_transfer_encoding_headers(r, &has_te, &te_chunked, &unsupported)
			|| !parse_connection_headers(r, &close))
	{
		return CK_HTTP_PARSE_BAD_REQUEST;
	}
	if(has_cl&&has_te)return CK_HTTP_PARSE_BAD_REQUEST;
	if(has_te)
	{
		if(unsupported)return CK_HTTP_PARSE_NOT_IMPLEMENTED;
		if(!te_chunked)return CK_HTTP_PARSE_BAD_REQUEST;
		r->body_mode=CK_HTTP_BODY_CHUNKED;r->content_length=0;
		r->connection_close_required=close;
	}
	else if(has_cl)
	{
		r->body_mode=CK_HTTP_BODY_CONTENT_LENGTH;r->content_length=cl;
		r->connection_close_required=close;
	}
	else
	{
		r->body_mode=CK_HTTP_BODY_NONE;r->content_length=0;
		r->connection_close_required=close;
	}
	return CK_HTTP_PARSE_COMPLETE;
}

void ck_http_parser_init(ck_http_parser_t *parser)
{
	if (parser == NULL)
	{
		return;
	}
	parser->length = 0;
	parser->complete = 0;
	parser->failed = 0;
}

ck_http_parse_result_t ck_http_parser_feed(
	ck_http_parser_t *parser,
	const void *data,
	size_t length,
	size_t *consumed,
	ck_http_request_t *request)
{
	const unsigned char *source = data;
	size_t position = 0;
	ck_http_parse_result_t result;

	if (parser == NULL || consumed == NULL || request == NULL
			|| (length != 0 && source == NULL))
	{
		return CK_HTTP_PARSE_BAD_REQUEST;
	}

	*consumed = 0;
	if (parser->failed) return CK_HTTP_PARSE_BAD_REQUEST;
	if (parser->complete) return CK_HTTP_PARSE_COMPLETE;

	while(position<length)
	{
		unsigned char value=source[position++];
		if((parser->length&&parser->buffer[parser->length-1]=='\r'&&value!='\n')
				||(value=='\n'&&(!parser->length||parser->buffer[parser->length-1]!='\r'))
				||value==0||value==0x7f||(value<0x20&&value!='\t'&&value!='\r'&&value!='\n'))
		{parser->failed=1;*consumed=position;return CK_HTTP_PARSE_BAD_REQUEST;}
		if(parser->length >= CK_HTTP_MAX_HEADER_BYTES)
		{
			parser->failed=1;*consumed=position;return CK_HTTP_PARSE_HEADER_TOO_LARGE;
		}

		parser->buffer[parser->length++] = (char)value;
		if (parser->length >= 4U
				&& parser->buffer[parser->length - 4] == '\r'
				&& parser->buffer[parser->length - 3] == '\n'
				&& parser->buffer[parser->length - 2] == '\r'
				&& parser->buffer[parser->length - 1] == '\n')
		{
			result = parse_header_block(parser, parser->length, request);
			if (result != CK_HTTP_PARSE_COMPLETE)
			{
				parser->failed=1;
				*consumed = position;
				return result;
			}
			parser->complete = 1;
			*consumed = position;
			return CK_HTTP_PARSE_COMPLETE;
		}
	}

	*consumed = position;
	return CK_HTTP_PARSE_INCOMPLETE;
}
