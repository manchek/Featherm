
#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <NVConfig.h>
#include <Datalogger.h>
#include <Jsonwriter.h>
#include <URL.h>

#include "Platform.h"
#include "Normal.h"
#include "Sysstats.h"
#include "Netmachine.h"

/*
 *  parse and hold elements of an HTTP reply.
 */
struct ReplyBuffer {
    int status;         // HTTP status code or 0 if not present
    int atcr;           // last character was \r
    int atbody;         // into reply body
    int lineLen;        // length of current line
    int nLines;         // number of lines returned, up to size of lines
    int bufUsed;        // length of buf filled
    char buf[1024];     // reply body or header + body if not 200 OK
    char *lines[128];   // pointers to start of up to nLines lines
    int lens[128];      // strlen of each line

    void reset()
    {
        status = 0;
        atcr = 0;
        atbody = 0;
        lineLen = 0;
        nLines = 0;
        bufUsed = 0;
        buf[0] = 0;
        lines[nLines] = &buf[bufUsed];
    }

    void finalize()
    {
        for (int i = 0; i < nLines; ++i)
        {
            lens[i] = strlen(lines[i]);
        }
    }

    void addCh( int ch )
    {
        if (ch == '\r') {
            atcr = 1;

        } else if (ch == '\n') {
            if (1 || atcr) {
                if (bufUsed < sizeof(buf) - 1) {
                    buf[bufUsed++] = 0;
                    buf[bufUsed] = 0;
                }
                if (nLines == 0 && !atbody) {
                    char *p = index(buf, ' ');
                    if (p)
                        status = atoi(p);
                }
                if (nLines < sizeof(lines)/sizeof(lines[0])) {
                    nLines += 1;
                    lines[nLines] = &buf[bufUsed];
                }
                if (lineLen == 0 && !atbody) {
                    if (status == 200) {
                        atbody = 1;
                        nLines = 0;
                        bufUsed = 0;
                        buf[0] = 0;
                        lines[nLines] = &buf[bufUsed];
                    }
                }
                atcr = 0;
                lineLen = 0;
            }

        } else {
            atcr = 0;
            // not correctly counting isolated \r or \n
            lineLen += 1;
            if (bufUsed < sizeof(buf) - 1) {
                buf[bufUsed++] = ch;
                buf[bufUsed] = 0;
            }
        }
    }
};

Datalogger logger(80, 20);

static WiFiClient client;
static ReplyBuffer reply;
static int sample_timer = 0;            // uptime for next probe sample
static int subsample_timer = 0;         // uptime for next sub-sample
static int report_timer = 0;            // uptime for next HTTP report
static int http_call = 0;               // is HTTP call in progress, and what kind
static int report_start = 0;            // current HTTP call start time
static int stats_timer = 0;             // uptime for next HTTP report of sysstats
static int dp_last = 0;                 // digital input pseudo-probe stats
static int dp_value = -1;
static int dp_noff = 0;
static int dp_non = 0;
static int dp_changes = 0;

class LengthCounter : public Jsonwriter::Consumer {
public:
    int length;
    LengthCounter() : length(0) { }
    virtual void write( const char *str ) { length += strlen(str); }
    virtual void write( const char *str, int len ) { length += len; }
};

class ClientWriter : public Jsonwriter::Consumer {
public:
    int length;
    ClientWriter() : length(0) { }
    virtual void write( const char *str )
    {
        int n = strlen(str);
        length += n;
        if (n > 0)
            client.write(str, n);
    }
    virtual void write( const char *str, int len )
    {
        length += len;
        if (len > 0)
            client.write(str, len);
    }
};

static void start_http_call( int how )
{
    URL url(NVConfig.get("url"));
    String server(url.host());
    int port = url.port();
    if (port <= 0) port = 80;
    String path(url.path());

    if (server.length() < 1 || path.length() < 1) {
        logf("No HTTP server configured");
        return;
    }
    logf("Trying to connect to %s:%d at %s", server.c_str(), port, path.c_str());
    if (client.connect(server, port)) {
        logf("Connect succeeded");
        logger.set_time(getUptime());
        LengthCounter l;
        {
            Jsonwriter jw(l);
            if (how == 1)
                logger.get_json(jw);
            else
                writeSysstatsJson(jw);
        }
        char buf[32];
        client.print("PUT ");
        client.print(path);
        client.println(" HTTP/1.1");
        client.print("Host: ");
        client.println(server);
        snprintf(buf, sizeof(buf), "Content-Length: %d", l.length);
        client.println(buf);
        client.println("Content-Type: application/json");
        client.println("Connection: close");
        client.println("");
        ClientWriter w;
        {
            Jsonwriter jw(w);
            if (how == 1)
                logger.get_json(jw);
            else
                writeSysstatsJson(jw);
        }
        http_call = how;
        report_start = getUptime();
        reply.reset();
        logf("Sent request len %d", l.length);

    } else {
        logf("Connect failed");
    }
}

static void continue_http_call()
{
    // http_call must be set
    if (networkUp()) {
        if (client.available()) {
            logf("Available %d", client.available());
            int c;
            while ((c = client.read()) != -1) {
                reply.addCh(c);
            }

        } else if (!client.connected()) {
            client.stop();
            reply.finalize();
            logf("HTTP status %d", reply.status);
            //process reply for confg
            if (reply.status == 200) {
                if (http_call == 1) {
                    logger.clear();
                    sysstats.last_report = getUptime();
                } else {
                    sysstats.last_stats = getUptime();
                }
            }
            http_call = 0;

        } else {
            int t = NVConfig.get_int("http_timeout", 60);
            if (getUptime() > report_start + t) {
                logf("HTTP call timeout, restarting");
                delay(500);
                ESP.reset();
            }
        }

    } else {
        http_call = 0;
    }
}

/**
 * read all probes that we can find and insert into log buffer.
 */
static void read_probes()
{
    redLED(true);
    logger.new_report(getUptime());

    char buf[32];
    SHT40::IDstring idbuf;
    float tc, rh;
    sht.clearError();
    sht.getID(idbuf);
    if (sht.readSensor(tc, rh)) {
        snprintf(buf, sizeof(buf), "%s_tc", idbuf);
        logger.new_sample(buf, Datalogger::SK_TC, tc);
        snprintf(buf, sizeof(buf), "%s_rh", idbuf);
        logger.new_sample(buf, Datalogger::SK_RH, rh);
        sysstats.sht_reads++;
    }

    DOW::ROM rom;
    DOW::ROMstring rom_str;
    DOW::Search sstate;
    dow_bus.clearError();
    while (DOW::searchROM(dow_bus, sstate, rom)) {
        for (int tries = 0; tries < 2; ++tries) {
            DOW::ds1820ConvertAndWait(dow_bus, &rom);
            float t;
            if (DOW::ds1820ReadTemp(dow_bus, &rom, t)) {
                rom.toString(rom_str);
                logger.new_sample(rom_str, Datalogger::SK_TC, t);
                sysstats.dow_reads++;
                break;
            }
        }
    }

    if (dp_last) {
        logger.new_sample("switch", dp_value, dp_noff, dp_non, dp_changes, getUptime() - dp_last);
        dp_noff = dp_non = dp_changes = 0;
    }
    dp_last = getUptime();

    if (NVConfig.get_int("ultra", 0)) {
        logger.new_sample("range", Datalogger::SK_RANGE, readDistance());
    }

    if (NVConfig.get_int("cloop", 0)) {
        logger.new_sample("cloop", Datalogger::SK_20MA, currentLoop(readADC()));
    }

    if (sht.isError()) {
        logf("SHT error : %s", sht.getError());
        sysstats.sht_errors++;
    }
    if (dow_bus.isError()) {
        logf("DOW error : %s", dow_bus.getError());
        sysstats.dow_errors++;
        if (dow_bus.errorFlags() & DOW::DOW_E_SHORTED)
            sysstats.dow_shorts++;
        if (dow_bus.errorFlags() & DOW::DOW_E_CRC)
            sysstats.dow_badcrc++;
        if (dow_bus.errorFlags() & DOW::DOW_E_DS1820)
            sysstats.dow_ds1820_errors++;
    }

    redLED(false);
}

/**
 * handle sampling and reporting at the correct intervals.
 */
static void sandr()
{
    if (http_call) {
        continue_http_call();
        return;
    }

    if (getUptime() >= subsample_timer) {
        int t = NVConfig.get_int("subsample", 1);
        if (t < 1)
            t = 1;
        if (subsample_timer + t > getUptime())
            subsample_timer += t;
        else
            subsample_timer = getUptime() + t;
        int v = digitalRead(DIGITAL_PIN) ? 0 : 1;
        if (v != dp_value && dp_value != -1)
            ++dp_changes;
        dp_value = v;
        if (v)
            ++dp_non;
        else
            ++dp_noff;
    }

    if (getUptime() >= sample_timer) {
        logf("Sample %d", getUptime());
        int t = NVConfig.get_int("sample", 60);
        if (t < 1)
            t = 1;
        if (sample_timer + t > getUptime())
            sample_timer += t;
        else
            sample_timer = getUptime() + t;

        read_probes();

        if (networkUp() && getUptime() >= report_timer) {
            int t = NVConfig.get_int("report", 60);
            if (t >= 1) {
                if (report_timer + t > getUptime())
                    report_timer += t;
                else
                    report_timer = getUptime() + t;
                logf("Report %d next %d", getUptime(), report_timer);

                // XXX begin HTTP request
                start_http_call(1);
                return;
            }
        }
    }

    if (networkUp() && getUptime() >= stats_timer) {
        int t = NVConfig.get_int("sysstats", 3600);
        if (t >= 1) {
            if (stats_timer + t > getUptime())
                stats_timer += t;
            else
                stats_timer = getUptime() + t;
            logf("Upload stats %d next %d", getUptime(), stats_timer);
            start_http_call(2);
        }
    }
}

void normalEnter() {
    logf("Enter Normal Mode");
    logger.set_id(mac_string);
    networkStart();
}

void normalPoll() {
    sandr();

    // from the "end of" the old main loop
    if (Serial.available() < 1)
        delay(1000);
}

void normalExit() {
    logf("Exit Normal Mode");
}

