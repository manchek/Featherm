#ifndef Jsonwriter_h
#define Jsonwriter_h

class Jsonwriter {

public:
    /**
     * interface class for consuming serialized form.
     */
    class Consumer {
    public:
        virtual void write( const char *str ) = 0;
        virtual void write( const char *str, int len ) = 0;
    };

protected:
    Consumer &m_consumer;
    char m_stack[32];
    int m_sp;
    bool m_error;

    void write( const char *str, int len );
    void setError( const char *message );
    void preName();
    void postName();
    void preValue();
    void postValue();

public:
    Jsonwriter( Consumer &c );

    void reset();

    void addName( const char *name );

    void addString( const char *value );
    void addString( const char *name, const char *value );

    void addNumber( int val );
    void addNumber( const char *name, int val );

    void addNumber( long val );
    void addNumber( const char *name, long val );

    void addNumber( double val );
    void addNumber( const char *name, double val );
    void addNumber( double val, int precision );
    void addNumber( const char *name, double val, int precision );

    void addBool( bool val );
    void addBool( const char *name, bool val );

    void addNull();
    void addNull( const char *name );

    void addObject();
    void addObject( const char *name );
    void endObject();

    void addArray();
    void addArray( const char *name );
    void endArray();

};

#endif /*Jsonwriter_h*/
