
/*
 * defining UNIT_TEST enables stubs for other libraries needed,
 * and creates a unit test main.
 */

#ifndef UNIT_TEST
#include <Arduino.h>
#include "EEPROM.h"
#endif

#include "NVConfig.h"

///////////////////////////////////////////////////////////////////////////////
#ifdef UNIT_TEST
#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef unsigned char uint8_t;
typedef unsigned char byte;

void hex_dump( const void *pp, int n, int addr = 0 )
{
  const unsigned char *p = (unsigned char *)pp;
  if (n < 0) n = 0;
  int i = 0;
  while (i < n) {
    int m = (i + 15 < n) ? 16 : n - i;
    printf("%04x:", i + addr);
    for ( int j = 0; j < m; j++ )
      printf(" %02x", p[i + j] & 0xff);
    for ( int j = 0; j < (16 - m) * 3; j++)
      printf(" ");
    printf(" | ");
    for ( int j = 0; j < m; j++ )
      printf("%c", (p[i + j] >= 32 && p[i + j] < 127) ? p[i + j] : '~');
    i += m;
    printf("\n");
  }
}

class EEPROMImpl {
    int m_size;
    unsigned char *m_contents;
    unsigned char *m_flash;
public:
    EEPROMImpl() : m_size(0), m_contents(0), m_flash(0) { }
    ~EEPROMImpl() { delete[] m_contents; delete[] m_flash; }

    void begin( int length )
    {
        if (length < 0)
            length = 0;
        if (length > 4096)
            length = 4096;
        if (m_size != 0 && m_size != length) {
            std::cerr << "Can't change EEPROM size from " << m_size << " to " << length << "\n";
            exit(1);
        }
        m_size = length;
        if (!m_flash) {
            m_flash = new unsigned char[m_size];
            //memset(m_flash, 0xff, m_size);
            memset(m_flash, 0x55, m_size);
        }
        if (!m_contents)
            m_contents = new unsigned char[m_size];
        memcpy(m_contents, m_flash, m_size);
    }

    size_t length() { return m_size; }

    void commit()
    {
        hex_dump(m_contents,  128);
        printf(" ..\n");
        hex_dump(m_contents + m_size - 128,  128, m_size - 128);
        memcpy(m_flash, m_contents, m_size);
    }

    uint8_t *getDataPtr() {
        return &m_contents[0];
    }

    template< class T > void get( int addr, T &obj )
    {
        memcpy(&obj, &m_contents[addr], sizeof(obj));
    }

    template< class T > void put( int addr, T &obj )
    {
        memcpy(&m_contents[addr], &obj, sizeof(obj));
    }
};
EEPROMImpl EEPROM;

class Serialer {
public:
    void println( const char *msg )
    {
        std::cout << msg << "\n";
    }
};
Serialer Serial;

#endif /*UNIT_TEST*/
///////////////////////////////////////////////////////////////////////////////

/*
 * Config format stored in EEPROM:
 *
 * uint32 version      config resets to empty unless match
 * 12 bytes reserved   not modified on reset
 * [kv record]*
 * 0xff
 *
 * kv record:
 *   byte keylen
 *   byte valuelen
 *   [key]
 *   [value]
 */

#define EEPROM_CONFIG_LENGTH 4096

NVConfigMgr NVConfig;

bool NVConfigMgr::initialize( unsigned int version, bool reinit )
{
    if (m_size > 0 && !reinit)
        return true;

    EEPROM.begin(EEPROM_CONFIG_LENGTH);
    m_size = EEPROM.length();

    unsigned int ev;
    EEPROM.get(0, ev);
    if (ev == version) {
        // XXX should have a sanity check here of record formats
        // XXX and keep track of the end position
        Serial.println("NVConfig ok");
        // reset dirty bits
        uint8_t *ebase = EEPROM.getDataPtr();
        NVConfigMgr::Cursor it = get_first();
        while (it) {
            ebase[it.position()] &= 0x7f;
            ++it;
        }
        return true;
    }

    char buf[40];
    snprintf(buf, sizeof(buf), "NVConfig ver %08x != %08x", ev, version);
    Serial.println(buf);
    reset(version);
    return false;
}

bool NVConfigMgr::reset( unsigned int version )
{
    EEPROM.put(0, version);
    int x = 16;
    byte b;
    b = 0xff;
    EEPROM.put(x, b);
    return true;
}

bool NVConfigMgr::save()
{
    if (m_size > 0) {
        EEPROM.commit();
        // reset dirty bits
        uint8_t *ebase = EEPROM.getDataPtr();
        NVConfigMgr::Cursor it = get_first();
        while (it) {
            ebase[it.position()] &= 0x7f;
            ++it;
        }
        return true;
    }
    return false;
}

unsigned short NVConfigMgr::get1h()
{
    unsigned short x;
    EEPROM.get(4, x);
    return x;
}

void NVConfigMgr::set1h( unsigned short x )
{
    EEPROM.put(4, x);
}

bool NVConfigMgr::is_kv( int posn )
{
    if (posn < 0 || posn >= m_size)
        return false;
    uint8_t *ebase = EEPROM.getDataPtr();
    return ebase[posn] == 0xff ? false : true;
}

void NVConfigMgr::write_entry(
    const char *key,
    const char *value,
    int posn )
{
    int kl = strlen(key) + 1;
    int vl = strlen(value) + 1;
    uint8_t *ebase = EEPROM.getDataPtr();
    ebase[posn] = kl | 0x80;
    ebase[posn + 1] = vl;
    strcpy((char *)&ebase[posn + 2], key);
    strcpy((char *)&ebase[posn + 2 + kl], value);
    ebase[posn + 2 + kl + vl] = 0xff;
//std::cout << "write_entry [" << posn << ":" << posn + 2 + kl + vl << "]\n";
}

void NVConfigMgr::remove_entry(
    int posn )
{
    uint8_t *ebase = EEPROM.getDataPtr();
    int reclen = 2 + (ebase[posn] & 0x7f) + ebase[posn + 1];
//std::cout << "remove_entry [" << posn << ":" << posn + reclen << "]\n";
    if (posn + reclen < m_size) {
        memmove(&ebase[posn], &ebase[posn + reclen], m_size - posn - reclen);
    }
    memset(&ebase[m_size - reclen], 0xff, reclen);
}

NVConfigMgr::Cursor::Cursor( NVConfigMgr &mgr )
    : m_mgr(mgr), m_posn(16)
{
}

NVConfigMgr::Cursor::Cursor( const NVConfigMgr::Cursor& other )
    : m_mgr(other.m_mgr), m_posn(other.m_posn)
{
}

NVConfigMgr::Cursor& NVConfigMgr::Cursor::operator=( const Cursor& other )
{
    m_mgr = other.m_mgr;
    m_posn = other.m_posn;
    return *this;
}

NVConfigMgr::Cursor NVConfigMgr::insert(
    const char *key,
    const char *value,
    bool replace )
{
    NVConfigMgr::Cursor it = NVConfig.get_first();
    while (it) {
        if (!strcmp(key, it.key())) {
            if (!replace) {
//std::cout << "NVConfigMgr::insert key already exists\n";
                return get_end();
            }
            // if value hasn't changed do nothing
            if (!strcmp(it.value(), value))
                return it;
            // XXX if we won't be able to insert below, be nice to not remove
            remove_entry(it.position());
            while (it)
                ++it;
            break;
        }
        ++it;
    }
    // XXX unfortunate to have to compute lengths again
    int kl = strlen(key) + 1;
    int vl = strlen(value) + 1;
    if (it.position() + 2 + kl + vl > m_size - 2)
        return get_end();
    write_entry(key, value, it.position());
    return it;
}

bool NVConfigMgr::remove(
    const char *key )
{
    NVConfigMgr::Cursor it = NVConfig.get_first();
    while (it) {
        if (!strcmp(key, it.key())) {
            remove_entry(it.position());
            return true;
        }
        ++it;
    }
    return false;
}

NVConfigMgr::Cursor NVConfigMgr::find(
    const char *key )
{
    NVConfigMgr::Cursor it = get_first();
    while (it) {
        if (!strcmp(key, it.key()))
            return it;
        ++it;
    }
    return get_end();
}

const char *NVConfigMgr::get(
    const char *key,
    const char *defval )
{
    NVConfigMgr::Cursor c = find(key);
    return c ? c.value() : defval;
}

const char *NVConfigMgr::get(
    bool &dirty,
    const char *key,
    const char *defval )
{
    NVConfigMgr::Cursor c = find(key);
    dirty = c && c.is_dirty();
    return c ? c.value() : defval;
}

int NVConfigMgr::get_int(
    const char *key,
    int defval )
{
    const char *v = get(key);
    char *endp;
    int i = strtol(v, &endp, 0);
    return (v[0] != 0 && endp[0] == 0) ? i : defval;
}

int NVConfigMgr::get_int(
    bool &dirty,
    const char *key,
    int defval )
{
    const char *v = get(dirty, key);
    char *endp;
    int i = strtol(v, &endp, 0);
    return (v[0] != 0 && endp[0] == 0) ? i : defval;
}

NVConfigMgr::Cursor& NVConfigMgr::Cursor::operator++()
{
//int old = posn;
    if (m_mgr.is_kv(m_posn)) {
        byte kl, vl;
        EEPROM.get(m_posn, kl);
        EEPROM.get(m_posn + 1, vl);
        kl &= 0x7f;
        m_posn += 2 + kl + vl;
    }
//std::cout << "Cursor++ from " << old << " to " << m_posn << "\n";
    return *this;
}

int NVConfigMgr::Cursor::key_len()
{
    if (m_mgr.is_kv(m_posn)) {
        uint8_t *ebase = EEPROM.getDataPtr();
        return ebase[m_posn] & 0x7f;
    }
    return 0;
}

int NVConfigMgr::Cursor::value_len()
{
    if (m_mgr.is_kv(m_posn)) {
        uint8_t *ebase = EEPROM.getDataPtr();
        return ebase[m_posn + 1];
    }
    return 0;
}

bool NVConfigMgr::Cursor::is_dirty()
{
    if (m_mgr.is_kv(m_posn)) {
        uint8_t *ebase = EEPROM.getDataPtr();
        return ebase[m_posn] & 0x80;
    }
    return false;
}

const char *NVConfigMgr::Cursor::key()
{
    if (m_mgr.is_kv(m_posn)) {
        uint8_t *ebase = EEPROM.getDataPtr();
        return (const char *)(ebase + m_posn + 2);
    }
    return "";
}

const char *NVConfigMgr::Cursor::value()
{
    if (m_mgr.is_kv(m_posn)) {
        uint8_t *ebase = EEPROM.getDataPtr();
        return (const char *)(ebase + m_posn + 2 + (ebase[m_posn] & 0x7f));
    }
    return "";
}

NVConfigMgr::SortedCursor::SortedCursor( NVConfigMgr &mgr )
    : NVConfigMgr::Cursor(mgr)
{
    NVConfigMgr::Cursor it = mgr.get_first();
    NVConfigMgr::Cursor least(mgr);

    while (it) {
        if (strcmp(it.key(), least.key()) < 0)
            least = it;
        ++it;
    }
    m_posn = least.position();
}

NVConfigMgr::SortedCursor& NVConfigMgr::SortedCursor::operator++()
{
//int old = posn;
    if (m_mgr.is_kv(m_posn)) {
        const char *k = key();
        NVConfigMgr::Cursor least(*this);
        NVConfigMgr::Cursor it = m_mgr.get_first();

        while (it) {
            if (strcmp(k, it.key()) < 0 && (*this == least || strcmp(it.key(), least.key()) < 0))
                least = it;
            ++it;
        }
        if (!strcmp(k, least.key()))
            m_posn = it.position();
        else
            m_posn = least.position();
    }
    return *this;
}

#ifdef UNIT_TEST
struct sampleconfig {
    const char *key;
    const char *value;
} samples[] = {
    { "wifi", "wps" },
    { "server", "192.168.1.3:80/therm/v1" },
    { "test", "orig test value" },
    { "sample", "60" },
    { "report", "300" },
    { "hex", "0x100" },
    { "test", "new test value" },
    { "action", "get" },
};

void
count_config()
{
    int nk = 0;
    int nd = 0;
    for (NVConfigMgr::Cursor it = NVConfig.get_first(); it; ++it) {
        ++nk;
        if (it.is_dirty()) ++nd;
    }
    std::cout << "Dump: " << nk << " keys " << nd << " dirty\n";
}

void
dump_config()
{
    count_config();
    std::cout << "Dump:\n";
    for (NVConfigMgr::Cursor it = NVConfig.get_first(); it; ++it) {
        std::cout << "  " << it.position() << " " << (it.is_dirty() ? "*" : " ") << " \"" << it.key() << "\"=\"" << it.value() << "\"\n";
    }
}

void
dump_sorted()
{
    count_config();
    std::cout << "Dump Sorted:\n";
    for (NVConfigMgr::SortedCursor it = NVConfig.get_first_sorted(); it; ++it) {
        std::cout << "  " << it.position() << " " << (it.is_dirty() ? "*" : " ") << " \"" << it.key() << "\"=\"" << it.value() << "\"\n";
    }
}

void
test_phase( const char *msg )
{
    std::cout << "------------------- " << msg << " -------------------\n";
}

int
main(
    int argc,
    char **argv )
{
    test_phase("Initialize");
    {
        bool ib = NVConfig.initialize(0xdeadbeef);
        std::cout << "  returns " << ib << "\n";
    }
    NVConfig.set1h(0x1234);
    NVConfig.save();
    dump_config();

    test_phase("Insert keys");
    for (int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        NVConfigMgr::Cursor c = NVConfig.insert(samples[i].key, samples[i].value);
        if (c)
            std::cout << "  inserted entry " << samples[i].key << " at " << c.position() << "\n";
        else
            std::cout << "  failed to insert entry " << samples[i].key << "\n";
    }
    dump_config();
    dump_sorted();

    test_phase("Retrieve keys");
    std::cout << "  " << samples[0].key << "=\"" << NVConfig.get(samples[0].key) << "\"\n";
    std::cout << "  " << samples[1].key << "=\"" << NVConfig.get(samples[1].key) << "\"\n";
    std::cout << "  " << "nosuchkey" << "=\"" << NVConfig.get("nosuchkey") << "\"\n";

    test_phase("Retrieve numerics");
    std::cout << "  " << "sample" << "=\"" << NVConfig.get_int("sample", -1) << "\"\n";
    std::cout << "  " << "hex" << "=\"" << NVConfig.get_int("hex", -1) << "\"\n";
    std::cout << "  " << "test" << "=\"" << NVConfig.get_int("test", -1) << "\"\n";
    std::cout << "  " << "missing" << "=\"" << NVConfig.get_int("missing", -1) << "\"\n";

    test_phase("Save and then update some keys");
    NVConfig.save();
    for (int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        char vbuf[256];
        strcpy(vbuf, samples[i].value);
        if (i % 2 == 1)
            strcat(vbuf, "+");
        NVConfigMgr::Cursor c = NVConfig.insert(samples[i].key, vbuf);
        if (c)
            std::cout << "  inserted entry " << samples[i].key << " at " << c.position() << "\n";
        else
            std::cout << "  failed to insert entry " << samples[i].key << "\n";
    }
    dump_config();

    test_phase("Test dirty get");
    for (int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        bool dirty;
        const char *v = NVConfig.get(dirty, samples[i].key);
        std::cout << "  " << samples[i].key << (dirty ? " dirty" : "") << "\n";
    }

    test_phase("Remove same keys");
    for (int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        bool b = NVConfig.remove(samples[i].key);
    }
    dump_config();

    test_phase("Insert without replace");
    for (int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        NVConfigMgr::Cursor c = NVConfig.insert(samples[i].key, samples[i].value, false);
        if (c)
            std::cout << "  inserted entry " << samples[i].key << " at " << c.position() << "\n";
        else
            std::cout << "  failed to insert entry " << samples[i].key << "\n";
    }
    dump_config();

    test_phase("Remove all keys");
    while (true) {
        NVConfigMgr::Cursor c = NVConfig.get_first();
        if (c) {
            NVConfig.remove(c.key());
        } else {
            break;
        }
    }
    dump_config();

    test_phase("Insert too many keys");
    for (int i = 1; i < 9999; i++) {
        char buf[12];
        snprintf(buf, sizeof(buf), "entry%d", i);
        NVConfigMgr::Cursor c = NVConfig.insert(buf, buf);
        if (!c) {
            std::cout << "  overflow at " << i << "\n";
            break;
        }
    }
    count_config();
    test_phase("And then stuff the end");
    {
        char buf[27];
        strcpy(buf, "abcdefghijklmnopqrstuvwxyz");
        for (int i = 25; i > 0; i--) {
            buf[i] = 0;
            NVConfigMgr::Cursor c = NVConfig.insert(buf, "");
            if (c) {
                std::cout << "  last key: " << buf << "\n";
                break;
            }
        }
    }
    count_config();

    test_phase("Save this config");
    NVConfig.save();
    count_config();

    test_phase("Remove all keys");
    while (true) {
        NVConfigMgr::Cursor c = NVConfig.get_first();
        if (c) {
            NVConfig.remove(c.key());
        } else {
            break;
        }
    }
    dump_config();
    count_config();

    test_phase("Begin again to revert");
    {
        bool ib = NVConfig.initialize(0xdeadbeef, true);
        std::cout << "  returns " << ib << "\n";
    }
    count_config();
    NVConfig.save();

    return 0;
}
#endif /*UNIT_TEST*/
