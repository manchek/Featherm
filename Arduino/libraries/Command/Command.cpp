
#ifdef UNIT_TEST
#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
//typedef char int8_t;
typedef unsigned char uint8_t;

class SerialPort {
public:
    int available() { return 1; }
    int read() { char ch; std::cin.get(ch); return (int)ch; }

    void write( int ch )
    {
        std::cout << (char)ch;
    }
    void print( const char *msg )
    {
        std::cout << msg;
    }
    void println( const char *msg )
    {
        std::cout << msg << "\n";
    }
    void flush()
    {
        std::cout << std::flush;
    }
};
SerialPort Serial;

#else
#include <Arduino.h>
#endif

#include <Command.h>

Command::Command( int buflen, Function *funcs[] )
    : m_buf(0),
      m_buflen(buflen),
      m_len(0),
      m_functions(funcs)
{
    m_buf = new char[buflen];
}

void Command::input( int ch )
{
    switch (ch) {
    case 10:
        m_buf[m_len] = 0;
        Serial.print("\n");
        Serial.flush();
        run();
        m_len = 0;
        Serial.print("> ");
        Serial.flush();
        break;

    case 8:
        if (m_len > 0) {
            --m_len;
            Serial.write(8);
            Serial.write(32);
            Serial.write(8);
            Serial.flush();
        }
        break;

    default:
        if (m_len < m_buflen - 1) {
            m_buf[m_len++] = ch;
            Serial.write(ch);
            Serial.flush();
        }
        break;
    }
}

void Command::run()
{
    char *av[10];
    int ac = 0;
    char *p = m_buf;

    while (*p) {
        while (*p == ' ')
            ++p;
        if (*p) {
            if (ac >= sizeof(av)/sizeof(av[0])) {
                Serial.println("Command too long");
                return;
            }
// XXX check ac
            av[ac++] = p;
            while (*p && *p != ' ')
                ++p;
            if (*p)
                *p++ = 0;
        }
    }
    if (ac < 1)
        return;

    for (int i = 0; m_functions[i]; i++) {
        Function *f = m_functions[i];
        if (!strcmp(av[0], f->m_name)) {
            f->invoke(ac, av);
            return;
        }
    }
    Serial.println("Unknown command");
}

void Command::poll()
{
    while (Serial.available() > 0) {
        input(Serial.read());
    }
}

#ifdef UNIT_TEST
class X : public Command::Function {
public:
    X() : Function("x") { }
    X( const char *name ) : Function(name) { }
    virtual void invoke( int argc, char **argv )
    {
std::cout << "x argc=" << argc << "\n";
    }
};

/*
    command.word.word.#arg[:type[:name]]
    echo.*
    st
    net
    net.reset
    log
    nv.show
    nv.save
    nv.set.0:s:name.1:s:value
    nv.unset.0:s:name
    nv.revert
    nv.defaults
    nv.sn
    nv.sn.0:d
    wps
    cfg
    reset
*/


X x;
Command::Function *functions[] = {
    &x,
    0
};
Command c(128, functions);

int
main(
    int argc,
    char **argv )
{
    c.poll();
    return 0;
}
#endif
