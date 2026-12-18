#ifndef Datalogger_h
#define Datalogger_h

#include <Jsonwriter.h>

class Datalogger {
public:
    enum {
        SK_NONE = 0,    // unspecified
        SK_TF,          // temp deg F
        SK_TC,          // temp deg C
        SK_RH,          // relative humidity
        SK_DIGITAL,     // simple digital input
        SK_SDIGITAL,    // subsampled digital input
        SK_RANGE,       // range in meters
        SK_20MA,        // 20mA loop 0-100%
    };

private:
    /** Sample is a single reading of one sensor. */
    struct Sample {
        char m_id[19];          // sensor name
        char m_kind;            // sensor kind
        float m_value;          // sensor value for normal reading, also most recent digital sample
        short m_noff;           // number of 'off' samples for digital reading or -1 for normal reading
        short m_non;            // number of 'on' samples
        short m_changes;        // number of off<->on transitions seen
        short m_duration;       // time duration of accumulating
        Sample() { reset(); }
        void reset() {
            m_id[0] = 0;
            m_kind = SK_NONE;
            m_value = 0;
            m_noff = 0;
            m_non = 0;
            m_changes = 0;
            m_duration = 0;
        }
        void set( const char *id, float value );
        void set( const char *id, int value, int noff, int non, int changes, int duration );
        const char *get_id() { return m_id; }
        float get_value() { return m_value; }
    };

    /** Report is a set of probe readings at a time. */
    struct Report {
        int m_time;
        int m_head;
        int m_tail;
        Report() { reset(); }
        void reset() {
            m_time = -1;
            m_head = m_tail = -1;
        }
        void init( int time, int sample ) {
            m_time = time;
            m_head = m_tail = sample;
        }
        bool empty() { return m_head == m_tail; }
    };

    int m_sample_size;          // number of slots in sample ring
    int m_sample_head;          // one past newest sample (next slot to use)
    int m_sample_tail;          // oldest slot still in use
    Sample *m_samples;          // probe sample ring

    int m_report_size;
    int m_report_head;
    int m_report_tail;
    Report *m_reports;

    int m_time;                 // used for reports
    char m_id[32];

    void retire_report();

public:
#if 0
    /**
     * interface class for consuming serialized logger data.
     */
    class Writer {
    public:
        virtual void write( const char *str ) = 0;
    };
#endif

    Datalogger( int samples, int reports );

    void new_report( int time );

    bool new_sample( const char *id, float value );

    bool new_sample( const char *id, int kind, float value );

    bool new_sample( const char *id, int value, int noff, int non, int changes, int duration );

    void get_json( Jsonwriter &writer );

    void clear();

    void set_id( const char *id );

    void set_time( int time ) { m_time = time; }
};

#endif /*Datalogger_h*/
