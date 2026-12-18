#ifndef Command_h
#define Command_h

class Command {
public:
    class Function {
    public:
        const char *m_name;

        Function( const char *name ) : m_name(name) { }

        virtual void invoke( int argc, char **argv ) = 0;
    };

//protected:
    char *m_buf;
    int m_buflen;
    int m_len;
    Function **m_functions;

    void run();

public:
    Command( int buflen, Function *funcs[] );

    void input( int ch );

    void poll();
};

#endif /*Command_h*/
