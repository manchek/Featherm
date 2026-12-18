
/*
 * featherm V2 - therm on a Feather Huzzah with HTTP REST reporting.
 *
 * 2023-6
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <NVConfig.h>
#include <Command.h>
#include <Jsonwriter.h>

#include "Platform.h"
#include "Sysstats.h"
#include "Netmachine.h"
#include "Normal.h"
#include "StartupDelay.h"
#include "Webconfig.h"

#define CONFIG_VERSION 0x46543331

/*
 * globals
 */

//const char *version = "$Revision: 1.42 $ $Date: 2025/06/23 21:40:14 $";
const char *version = "3.1.2 2025-6-23";

void resetConfig()
{
    logf("resetConfig");
    NVConfig.reset(CONFIG_VERSION);
    NVConfig.insert("auth", "pass");
    NVConfig.insert("sample", "60");
    NVConfig.insert("subsample", "1");
    NVConfig.insert("report", "300");
    NVConfig.insert("sysstats", "86400");
    NVConfig.insert("http_timeout", "60");
    NVConfig.insert("fails", "10");
}

void reloadConfig()
{
    logf("reloadConfig");
    if (!NVConfig.initialize(CONFIG_VERSION, true)) {
        if (!NVConfig.get("auth")[0])
            resetConfig();
    }
}

/**
 * used to consume serialized JSON to serial port
 */
class OutputWriter : public Jsonwriter::Consumer {
public:
    virtual void write( const char *str )
    {
        Serial.print(str);
    }
    virtual void write( const char *str, int len )
    {
        Serial.write(str, len);
    }
};

class StatF : public Command::Function {
public:
    StatF() : Function("st") { }
    virtual void invoke( int argc, char **argv )
    {
        writef("FW rev %s\n", version);
        writef("uptime %d\n", getUptime());
        OutputWriter ow;
        Jsonwriter jw(ow);
        writeSysstatsJson(jw);
    }
};

class NetstatF : public Command::Function {
public:
    NetstatF() : Function("net") { }
    virtual void invoke( int argc, char **argv )
    {
        if (argc == 2 && !strcmp("reset", argv[1])) {
            writef("Restart network\n");
            networkRestart();
            return;
        }
        if (argc == 2 && !strcmp("stop", argv[1])) {
            writef("Network offline\n");
            networkStop();
            return;
        }
        if (argc == 2 && !strcmp("start", argv[1])) {
            writef("Network online\n");
            networkStart();
            return;
        }
        writef("Network state %d(%s) @ t=%d\n",
            getNetworkState(), networkStateName(getNetworkState()), getNetworkTime());
        int ws = WiFi.status();
        writef("WiFi status=%d(%s)\n", ws, wifiStatusName(ws));

        uint8_t mac[6];
        WiFi.macAddress(mac);
        writef("MAC=%02x:%02x:%02x:%02x:%02x:%02x\n",
               mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

        String s = WiFi.SSID();
        writef("SSID[%d]=%s\n", s.length(), s.c_str());

        IPAddress a = WiFi.localIP();
        writef("ip=%d.%d.%d.%d\n", a[0], a[1], a[2], a[3]);
        a = WiFi.gatewayIP();
        writef("gw=%d.%d.%d.%d\n", a[0], a[1], a[2], a[3]);
        a = WiFi.subnetMask();
        writef("mask=%d.%d.%d.%d\n", a[0], a[1], a[2], a[3]);
        a = WiFi.dnsIP();
        writef("dns=%d.%d.%d.%d\n", a[0], a[1], a[2], a[3]);
        writef("last_report=%d\n", sysstats.last_report);
// XXX maybe commands should move into their modules?
        //writef("http_call=%d\n", http_call);
        //writef("report_start=%d\n", report_start);
    }
};

class LogF : public Command::Function {
public:
    LogF() : Function("log") { }
    virtual void invoke( int argc, char **argv )
    {
        OutputWriter ow;
        Jsonwriter jw(ow);
        logger.get_json(jw);
    }
};

class NvF : public Command::Function {
public:
    NvF() : Function("nv") { }
    virtual void invoke( int argc, char **argv )
    {
        if (argc == 2 && !strcmp("show", argv[1])) {
            for (NVConfigMgr::Cursor it = NVConfig.get_first(); it; ++it) {
                writef("%c %s=%s\n", (it.is_dirty() ? '*' : ' '), it.key(), it.value());
            }
            return;
        }
        if (argc == 2 && !strcmp("save", argv[1])) {
            NVConfig.save();
            writef("saved\n");
            return;
        }
        if (argc == 4 && !strcmp("set", argv[1])) {
            NVConfig.insert(argv[2], argv[3]);
            return;
        }
        if (argc == 3 && !strcmp("unset", argv[1])) {
            NVConfig.remove(argv[2]);
            return;
        }
        if (argc == 2 && !strcmp("revert", argv[1])) {
            reloadConfig();
            writef("revert\n");
            return;
        }
        if (argc == 2 && !strcmp("defaults", argv[1])) {
            resetConfig();
            writef("reset\n");
            return;
        }
        if (argc == 2 && !strcmp("sn", argv[1])) {
            unsigned int sn = NVConfig.get1h();
            writef("S/N %hu\n", sn);
            return;
        }
        if (argc == 3 && !strcmp("sn", argv[1])) {
            char *endp;
            unsigned int sn = strtol(argv[2], &endp, 0);
            if (endp[0]) {
                writef("Bad number: %s\n", argv[2]);
                return;
            }
            if (sn != 0 && NVConfig.get1h() != 0) {
                writef("Can only replace zero value\n");
                return;
            }
            NVConfig.set1h(sn);
            sn = NVConfig.get1h();
            writef("S/N := %hu\n", sn);
            return;
        }
        writef("?\n");
    }
};

class WpsF : public Command::Function {
public:
    WpsF() : Function("wps") { }
    virtual void invoke( int argc, char **argv )
    {
        networkLearnWPS();
    }
};

class CfgF : public Command::Function {
public:
    CfgF() : Function("cfg") { }
    virtual void invoke( int argc, char **argv )
    {
        setMajorMode(3);
    }
};

class ResetF : public Command::Function {
public:
    ResetF() : Function("reset") { }
    virtual void invoke( int argc, char **argv )
    {
        ESP.reset();
    }
};

StatF statF;
NetstatF netstatF;
LogF logF;
NvF nvF;
WpsF wpsF;
CfgF cfgF;
ResetF resetF;

Command::Function *functions[] = {
    &statF,
    &netstatF,
    &logF,
    &nvF,
    &wpsF,
    &cfgF,
    &resetF,
    0
};
Command command(256, functions);

// XXX things implemting mode should just be subclasses of this
class MajorMode {
public:
    const char *name;
    void (*enter)();
    void (*poll)();
    void (*exit)();

    MajorMode(
        const char *name,
        void (*enter)(),
        void (*poll)(),
        void (*exit)() )
    : name(name), enter(enter), poll(poll), exit(exit) { }
};

MajorMode m0("None",         0,                 0,                0);
MajorMode m1("StartupDelay", startupDelayEnter, startupDelayPoll, startupDelayExit);
MajorMode m2("Normal",       normalEnter,       normalPoll,       normalExit);
MajorMode m3("Webconfig",    webconfigEnter,    webconfigPoll,    webconfigExit);

MajorMode *modetable[] = {
    &m0, &m1, &m2, &m3
};

int major_mode = 0;
int next_mode = 0;

void setMajorMode( int newmode )
{
    if (newmode >= 0 && newmode < sizeof(modetable)/sizeof(modetable[0]))
        next_mode = newmode;
}

void buttonHold()
{
    setMajorMode(3);
}

/**
 * run-once startup function
 */
void setup()
{
    if (!NVConfig.initialize(CONFIG_VERSION)) {
        if (!NVConfig.get("auth")[0])
            resetConfig();
    }

    platformSetup(version);
    setMajorMode(1);
}

/**
 * main loop
 */
void loop()
{
    platformPoll();
    command.poll();
    networkPoll();

    if (next_mode != major_mode) {
        logf("Change Major Mode %s -> %s",
            modetable[major_mode]->name, modetable[next_mode]->name);
        if (modetable[major_mode]->exit)
            modetable[major_mode]->exit();
        major_mode = next_mode;
        if (modetable[major_mode]->enter)
            modetable[major_mode]->enter();
    }

    if (modetable[major_mode]->poll)
        modetable[major_mode]->poll();
}

