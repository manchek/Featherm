
#ifdef UNIT_TEST
#include <iostream>
#include <stdlib.h>
#include <string.h>

class String {
    char *m_ptr;
    int m_len;
public:
    String() : m_ptr(0), m_len(0) { }
    String( const String& s ) : String() { concat(s.m_ptr, s.m_len); }
    String( const char *s ) : String() { concat(s, strlen(s)); }
    ~String() { delete[] m_ptr; }
    String &operator+=( const char * s )
    {
        concat(s, strlen(s));
    }
    void concat( const char * s, int n )
    {
        char *p = new char[m_len + n + 1];
        if (m_ptr) {
            strcpy(p, m_ptr);
            delete[] m_ptr;
        }
        p[m_len] = 0;
        strncat(p, s, n);
        m_ptr = p;
        m_len += n;
    }
    int length() { return m_len; }
    const char *c_str() { return m_ptr ? m_ptr : ""; };
    String substring( unsigned int left, unsigned int right )
    {
        if (left > right) {
            left ^= right;
            right ^= left;
            left ^= right;
        }
        if (left >= m_len)
            return String();
        if (right > m_len)
            right = m_len;
        String s;
        s.concat(m_ptr + left, right - left);
        return s;
    }
};
#endif /*UNIT_TEST*/

#include "URL.h"

/*
 *  [ scheme : ] [ // [ user [ : pw ] @ ] host [ : port ] ] / path
 *  ([a-zA-Z][a-zA-Z0-9+.-]*):
 */

static bool hostchar( char c )
{
    return (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z')
            || (c >= '0' && c <= '9')
            || c == '-' || c == '.';
}

void URL::parse()
{
    const char *url = m_url.c_str();
    int n = m_url.length();
    int i = 0;
    if (!strncmp(&url[i], "url:", 4))
        i += 4;
    if (!strncmp(&url[i], "http:", 5))
        i += 5;
    if (!strncmp(&url[i], "//", 2))
        i += 2;
    m_host = i;
    while (i < n && hostchar(url[i]))
        ++i;
    m_ehost = i;
    if (url[i] == ':') {
        char *endp;
        ++i;
        m_port = strtol(&url[i], &endp, 10);
        i = endp - url;
    }
    m_path = i;
    m_epath = n;
}

URL::URL( const char *url ) : m_url(url), m_host(0), m_ehost(0), m_port(-1), m_path(0), m_epath(0)
{
    parse();
}

URL::URL( String& url ) : m_url(url), m_host(0), m_ehost(0), m_port(-1), m_path(0), m_epath(0)
{
    parse();
}

String URL::host()
{
    return m_url.substring(m_host, m_ehost);
}

int URL::port()
{
    return m_port;
}

String URL::path()
{
    return m_url.substring(m_path, m_epath);
}

#ifdef UNIT_TEST

const char *tests[] = {
    "",
    "url:",
    "http:",
    "http://lab.spiderplant.com",
    "//lab.spiderplant.com/path",
    "lab.spiderplant.com/path",
    "lab.spiderplant.com:99/path",
    "url:http://lab.spiderplant.com:4004/tw/api",
    "url:http://lab.spiderplant.com:4004/tw/api?a=b&c=d",
};

int
main(
    int argc,
    char **argv )
{
/*
    String s("a");
    s += "bc";
    s += "def";
    printf("%s\n", s.c_str());
    printf("%s\n", s.substring(0, 99).c_str());
    printf("%s\n", s.substring(1, 3).c_str());
    exit(3);
*/
    int n = sizeof(tests)/sizeof(tests[0]);
    for (int i = 0; i < n; i++) {
        URL url(tests[i]);
        printf("\"%s\" host \"%s\" port %d path \"%s\"\n", tests[i], url.host().c_str(), url.port(), url.path().c_str());
    }
}
#endif /*UNIT_TEST*/
