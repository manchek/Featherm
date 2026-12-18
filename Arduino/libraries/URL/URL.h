#ifndef URL_H
#define URL_H

#include <Arduino.h>

class URL {
    String m_url;
    int m_host;
    int m_ehost;
    int m_port;
    int m_path;
    int m_epath;

    void parse();

public:
    URL( const char *url );
    URL( String& url );
    String host();
    int port();
    String path();
};

#endif /*URL_H*/
