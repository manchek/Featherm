#ifndef NVConfig_h
#define NVConfig_h

class NVConfigMgr {
    int m_size;         // nonzero indicates initialize done

    /** return whether position has a K/V record (false if EOF) */
    bool is_kv( int posn );

    void write_entry( const char *key, const char *value, int posn );
    void remove_entry( int posn );

public:
    NVConfigMgr() : m_size(0) { }

    /**
     * init configuration, expecting version magic.
     * if magic incorrect (or other errors) revert to empty.
     * false return indicates this was the case.
     *
     * if called again with reinit true, reloads from flash.
     */
    bool initialize( unsigned int version, bool reinit=false );

    /**
     * reset already-initialized config to empty.
     */
    bool reset( unsigned int version );

    /**
     * write current config back to flash.
     */
    bool save();

    /**
     * get first reserved bytes as short
     */
    unsigned short get1h();

    /**
     * set first reserved bytes as short
     */
    void set1h( unsigned short x );

    class Cursor {
    protected:
        NVConfigMgr &m_mgr;
        int m_posn;

    public:
        Cursor( NVConfigMgr &mgr );
        Cursor( const Cursor& other );
        Cursor& operator=( const Cursor& other );

        bool operator==( const Cursor& other ) {
            return m_posn == other.m_posn;
        }
        Cursor& operator++();
        operator bool() {
            return m_mgr.is_kv(m_posn);
        }
        int position() { return m_posn; }

        /** returns length of key name */
        int key_len();

        /** returns length of value */
        int value_len();

        /** returns true if key/value has changed since load/save */
        bool is_dirty();

        /** returns key for entry at cursor */
        const char *key();

        /** returns value for entry at cursor */
        const char *value();
    };

    class SortedCursor : public Cursor {
    public:
        SortedCursor( NVConfigMgr &mgr );
        SortedCursor& operator++();
    };

    /** find an entry by key. returned cursor is true if found. */
    Cursor find( const char *key );

    /** insert or replace an entry */
    Cursor insert( const char *key, const char *value, bool replace=true );

    /** delete entry by key if it exists. returns true if deleted */
    bool remove( const char *key );

    /** get cursor to the first entry, for iterating over config store. */
    Cursor get_first() {
        return Cursor(*this);
    }

    /** get cursor to first entry, for iterating sortedly. */
    SortedCursor get_first_sorted() {
        return SortedCursor(*this);
    }

    /** get cursor to end of config store. */
    Cursor get_end() {
        NVConfigMgr::Cursor c(*this);
        while (c)
            ++c;
        return c;
    }

    /**
     * simplified get if we don't care to mess with cursor.
     * returns defval if key not found, which might be "" or null.
     */
    const char *get( const char *key, const char *defval = "" );

    const char *get( bool &dirty, const char *key, const char *defval = "" );

    /**
     * get config value as integer.
     * returns defval if key not found or value can't be converted.
     */
    int get_int( const char *key, int defval = 0 );

    int get_int( bool &dirty, const char *key, int defval = 0 );
};

extern NVConfigMgr NVConfig;

#endif /*NVConfig_h*/
