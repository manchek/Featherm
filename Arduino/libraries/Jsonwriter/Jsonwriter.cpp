#ifdef UNIT_TEST
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#else
#include <Arduino.h>
#endif

#include "Jsonwriter.h"

/*
 * stack states:
 *  0000 - top level expect value
 * 10000 - top level after value
 *  0100 - beginning array expect value
 *  0110 - adding to array expect value
 *  1001 - beginning object expect name
 *  1000 - beginning object expect value
 *  1011 - adding to object expect name
 *  1010 - adding to object expect value
 */

Jsonwriter::Jsonwriter( Consumer &c )
    : m_consumer(c),
      m_sp(0),
      m_error(false)
{
    m_stack[0] = 0;
}

void Jsonwriter::write( const char *str, int len )
{
}

void Jsonwriter::setError( const char *message )
{
    char buf[16];
    m_consumer.write("<<ERROR:");
    m_consumer.write(message);
    m_consumer.write(":stack=");
    for (int i = m_sp; i >= 0; i--) {
        snprintf(buf, sizeof(buf), "%x,", m_stack[i]);
        m_consumer.write(buf);
    }
    m_consumer.write(">>");
}

void Jsonwriter::reset()
{
    m_stack[0] = 0;
    m_sp = 0;
}

void Jsonwriter::preName()
{
    if (m_stack[m_sp] & 1) {
        if (m_stack[m_sp] & 2)
            m_consumer.write(",");
    } else {
        setError("preName");
    }
}

void Jsonwriter::postName()
{
    m_stack[m_sp] ^= 1;
}

void Jsonwriter::preValue()
{
    if (m_stack[m_sp] & 17) {
        setError("preValue");
    } else {
        if (m_stack[m_sp] & 8)
            m_consumer.write(":");
        else if (m_stack[m_sp] & 2)
            m_consumer.write(",");
    }
}

void Jsonwriter::postValue()
{
    if (m_stack[m_sp] == 0) {
        m_stack[m_sp] = 16;
    } else {
        m_stack[m_sp] |= 2;
        if (m_stack[m_sp] & 8)
            m_stack[m_sp] ^= 1;
    }
}

void Jsonwriter::addName( const char *name )
{
    preName();
    m_consumer.write("\"");
    m_consumer.write(name);
    m_consumer.write("\"");
    postName();
}

void Jsonwriter::addString( const char *value )
{
    preValue();
    m_consumer.write("\"");
    int n = strlen(value);
    int i = 0;
    int j = 0;
    while (j < n) {
        char esc = 0;
        switch(value[j]) {
        case '"':
        case '/':
        case '\\':
            esc = value[j];
            break;
        case '\b':
            esc = 'b';
            break;
        case '\f':
            esc = 'f';
            break;
        case '\n':
            esc = 'n';
            break;
        case '\r':
            esc = 'r';
            break;
        case '\t':
            esc = 't';
            break;
        default:
            break;
        }
        if (esc) {
            char buf[3];
            buf[0] = '\\';
            buf[1] = esc;
            buf[2] = 0;
            if (j > i)
                m_consumer.write(&value[i], j - i);
            m_consumer.write(buf);
            i = j + 1;
        }
        ++j;
    }
    if (j > i)
        m_consumer.write(&value[i], j - i);
    //m_consumer.write(value);
    m_consumer.write("\"");
    postValue();
}

void Jsonwriter::addString( const char *name, const char *value )
{
    addName(name);
    addString(value);
}

void Jsonwriter::addNumber( int value )
{
    preValue();
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", value);
    m_consumer.write(buf);
    postValue();
}

void Jsonwriter::addNumber( const char *name, int value )
{
    addName(name);
    addNumber(value);
}

void Jsonwriter::addNumber( long value )
{
    preValue();
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", value);
    m_consumer.write(buf);
    postValue();
}

void Jsonwriter::addNumber( const char *name, long value )
{
    addName(name);
    addNumber(value);
}

void Jsonwriter::addNumber( double value )
{
    preValue();
    char buf[32];
    snprintf(buf, sizeof(buf), "%lg", value);
    m_consumer.write(buf);
    postValue();
}

void Jsonwriter::addNumber( const char *name, double value )
{
    addName(name);
    addNumber(value);
}

void Jsonwriter::addNumber( double value, int precision )
{
    preValue();
    char buf[32];
    snprintf(buf, sizeof(buf), "%.*lf", precision, value);
    m_consumer.write(buf);
    postValue();
}

void Jsonwriter::addNumber( const char *name, double value, int precision )
{
    addName(name);
    addNumber(value, precision);
}


void Jsonwriter::addBool( bool value )
{
    preValue();
    m_consumer.write(value ? "true" : "false");
    postValue();
}

void Jsonwriter::addBool( const char *name, bool value )
{
    addName(name);
    addBool(value);
}

void Jsonwriter::addNull()
{
    preValue();
    m_consumer.write("null");
    postValue();
}

void Jsonwriter::addNull( const char *name )
{
    addName(name);
    addNull();
}

void Jsonwriter::addObject()
{
    preValue();
    m_consumer.write("{");
    m_stack[++m_sp] = 9;
}

void Jsonwriter::addObject( const char *name )
{
    addName(name);
    addObject();
}

void Jsonwriter::endObject()
{
    m_consumer.write("}");
    --m_sp;
    postValue();
    if (m_sp == 0)
        m_consumer.write("\n");
}

void Jsonwriter::addArray()
{
    preValue();
    m_consumer.write("[");
    m_stack[++m_sp] = 4;
}

void Jsonwriter::addArray( const char *name )
{
    addName(name);
    addArray();
}

void Jsonwriter::endArray()
{
    m_consumer.write("]");
    --m_sp;
    postValue();
    if (m_sp == 0)
        m_consumer.write("\n");
}

