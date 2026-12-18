
#include <Arduino.h>
#include <ESP8266WiFi.h>

#include "Sysstats.h"

Sysstats sysstats;

void Sysstats::set_id( const char *id )
{
    int n = strlen(id);
    if (n < sizeof(m_id))
        strcpy(m_id, id);
    else
        memcpy(m_id, id, sizeof(m_id));
    m_id[sizeof(m_id)-1] = 0;
}

void Sysstats::set_devname( const char *name )
{
    int n = strlen(name);
    if (n < sizeof(m_devname))
        strcpy(m_devname, name);
    else
        memcpy(m_devname, name, sizeof(m_devname));
    m_devname[sizeof(m_devname)-1] = 0;
}

void writeSysstatsJson( Jsonwriter &w )
{
    w.addObject();
    if (sysstats.m_id[0])
        w.addString("id", sysstats.m_id);
    if (sysstats.m_devname[0])
        w.addString("devname", sysstats.m_devname);
    w.addNumber("serialnumber", sysstats.serial);
    w.addNumber("uptime", (int)sysstats.uptime);
    w.addObject("sysstats");
    if (sysstats.version)
        w.addString("fw", sysstats.version);
    w.addObject("sht");
    w.addNumber("addr", sysstats.sht_addr);
    w.addNumber("reads", sysstats.sht_reads);
    w.addNumber("errors", sysstats.sht_errors);
    w.endObject();
    w.addObject("dow");
    w.addNumber("reads", sysstats.dow_reads);
    w.addNumber("errors", sysstats.dow_errors);
    w.addNumber("shorts", sysstats.dow_shorts);
    w.addNumber("bad_crc", sysstats.dow_badcrc);
    w.addNumber("ds1820_errors", sysstats.dow_ds1820_errors);
    w.endObject();
    w.addObject("net");
    w.addNumber("last_report", sysstats.last_report);
    w.addNumber("last_stats", sysstats.last_stats);
    w.addNumber("state_changes", sysstats.net_state_changes);
    w.addNumber("fail_count", sysstats.net_fail_count);
    String s = WiFi.SSID();
    w.addString("ssid", s.c_str());
    IPAddress a = WiFi.localIP();
    char buf[32];
    snprintf(buf, sizeof(buf), "%d.%d.%d.%d", a[0], a[1], a[2], a[3]);
    w.addString("ip_addr", buf);
    w.endObject();
    w.endObject();
    w.endObject();
}

