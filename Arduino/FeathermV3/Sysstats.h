#ifndef SYSSTATS_H
#define SYSSTATS_H

#include <Jsonwriter.h>

class Sysstats {
public:
    char m_id[32];
    char m_devname[32];
    unsigned int uptime;
    const char *version;
    int serial;
    int sht_addr;
    int sht_reads;
    int sht_errors;
    int dow_reads;
    int dow_errors;
    int dow_shorts;
    int dow_badcrc;
    int dow_ds1820_errors;
    int net_state_changes;              // network state changes
    int net_fail_count;                 // network failure counter
    int last_report;                    // last successful report upload
    int last_stats;                     // last successful sysstats upload
    Sysstats()
    : uptime(0), version(0),
      sht_reads(0), sht_errors(0),
      dow_reads(0), dow_errors(0), dow_shorts(0), dow_badcrc(0), dow_ds1820_errors(0),
      net_state_changes(0), net_fail_count(0), last_report(0), last_stats(0)
    {
        m_id[0] = 0;
        m_devname[0] = 0;
    }
    void set_id( const char *id );
    void set_devname( const char *name );
};

extern Sysstats sysstats;               // global system stats

void writeSysstatsJson( Jsonwriter &w );

#endif /*SYSSTATS_H*/
