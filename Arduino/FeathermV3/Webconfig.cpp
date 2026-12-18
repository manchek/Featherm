
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#include <NVConfig.h>

#include "Platform.h"
#include "Webconfig.h"
#include "Netmachine.h"
#include "ConfigMapper.h"
#include "Sysstats.h"

ESP8266WebServer server(80);
static bool server_up = false;
static int reboot = 0;          // uptime to reboot if nonzero

const char *page_header =
    "<html>"
    "<head>"
    "<style type=\"text/css\">"
    "body {"
    "font-family:Arial,Helvetica,sans-serif;"
    "background:#cef;"
    "}"
    ".val {"
    "font-family:\"Courier New\",Courier,monospace;"
    "}"
    ".dy {"
    "background:#feb;"
    "}"
    "a:link,a:visited {"
    "text-decoration:none;"
    "color:inherit;"
    "}"
    "</style>"
    "</head>"
    "<body>";

const char *page_tailer =
    "</body>"
    "</html>";

const char *root_body =
    "<button onclick=\"goc()\">Configure</button>"
    " <button onclick=\"gol()\">Live</button>"
    " <button onclick=\"gor()\">Restart</button>"
    "<script>"
    "function goh(){window.location=\"/\";}"
    "function goc(){window.location=\"/config\";}"
    "function gol(){window.location=\"/live\";}"
    "function gor(){window.location=\"/restart\";}"
    "</script>";

static void handle_root() {
    logf("HTTP Root");
    char buf[20];
    String s;
    s.reserve(2000);
    s += page_header;
    s += "<b>Featherm</b><br>";
    s += "<table>";
    s += "<tr><td>Serial Number</td><td class=\"val\">";
    snprintf(buf, sizeof(buf), "%d", getSN());
    s += buf;
    s += "</td></tr>";
    s += "<tr><td>Name</td><td class=\"val\">";
    s += NVConfig.get("devname");
    s += "</td></tr>";
    s += "<tr><td>Firmware</td><td class=\"val\">";
    s += sysstats.version;
    s += "</td></tr>";
    s += "<tr><td>MAC Address</td><td class=\"val\">";
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(buf, sizeof(buf), "%02x:%02x:%02x:%02x:%02x:%02x",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    s += buf;
    s += "</td></tr>";
    s += "<tr><td>Uptime</td><td class=\"val\">";
    snprintf(buf, sizeof(buf), "%d", getUptime());
    s += buf;
    s += "</td></tr>";
    s += "</table>";
    s += root_body;
    s += page_tailer;
    logf("reply len=%d", s.length());
    server.send(200, "text/html", s);
}

static void handle_restart() {
    logf("HTTP Restart");
    reboot = getUptime() + 2;
    String s;
    s.reserve(2000);
    s += page_header;
    s += "Restarting ...";
    s += page_tailer;
    server.send(200, "text/html", s);
}

static void handle_live() {
    logf("HTTP Live");
    String s;
    s.reserve(3000);
    s += page_header;
    s += "<b>Featherm Live</b><br>";
    s += "<table><tr><th>Sensor</th><th>Reading</th></tr>";

    char buf[256];

    s += "<tr><td colspan=\"2\" align=\"center\"><b>Builtin</b></td></tr>";
    SHT40::IDstring idbuf;
    float tc, rh;
    sht.clearError();
    sht.getID(idbuf);
    if (sht.readSensor(tc, rh)) {
        snprintf(buf, sizeof(buf),
                "<tr><td class=\"val\">%s_tc</td><td class=\"val\">%.1f</td></tr>", idbuf, tc);
        s += buf;
        snprintf(buf, sizeof(buf),
                "<tr><td class=\"val\">%s_rh</td><td class=\"val\">%.1f</td></tr>", idbuf, rh);
        s += buf;
    }
    snprintf(buf, sizeof(buf),
            "<tr><td>switch</td><td class=\"val\">%s</td></tr>",
            (digitalRead(DIGITAL_PIN) ? "off" : "on"));
    s += buf;

    if (NVConfig.get_int("ultra", 0)) {
        snprintf(buf, sizeof(buf),
                "<tr><td>range</td><td class=\"val\">%.3f</td></tr>",
                readDistance());
        s += buf;
    }

    if (NVConfig.get_int("cloop", 0)) {
        int adc = readADC();
        float curr = currentLoop(adc);
        snprintf(buf, sizeof(buf),
                "<tr><td>20mA Loop</td><td class=\"val\">%.1f (raw %d)</td></tr>",
                curr, adc);
        s += buf;
    }

    s += "<tr><td colspan=\"2\" align=\"center\"><b>Onewire</b></td></tr>";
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
                snprintf(buf, sizeof(buf),
                        "<tr><td class=\"val\">%s</td><td class=\"val\">%.1f</td></tr>", rom_str, t);
                s += buf;
                break;
            }
        }
    }

    s += "</table>";
    s += "<button onclick=\"goh()\">Exit</button> ";
    s += root_body;
    s += page_tailer;
    logf("reply len=%d", s.length());
    server.send(200, "text/html", s);
}

const char *config_preamble =
    //"<form method=\"post\" enctype=\"text/plain\">"
    "<form method=\"post\">"
    "<table>";

const char *config_postamble =
    "</table>"
    "<input type=\"submit\" value=\"Update Configuration\">"
    " <button name=\"defaults\" value=\"1\">Restore Defaults</button>"
    " <button name=\"revert\" value=\"1\">Revert</button>"
    " <button name=\"save\" value=\"1\">Save</button>"
    "</form>"
    "<button onclick=\"goh()\">Exit</button>"
    "<script>"
    "function goh(){window.location=\"/\";}"
    "</script>";

static void render_config( String msg ) {
    String s;
    s.reserve(4000);
    s += page_header;
    s += "<b>Featherm Config</b><br>";
    s += "<i>";
    s += msg;
    s += "</i><br>";
    s += config_preamble;
    int n = numConfigSpecs();
    ConfigSpec **c = configSpecs();
    for (int i = 0; i < n; i++) {
        c[i]->handler.generate_form(*(c[i]), s);
        s += "\n";
    }
    s += config_postamble;
    s += page_tailer;
    logf("reply len=%d", s.length());
    server.send(200, "text/html", s);
}

static void handle_config_get() {
    logf("HTTP Config Get");
    render_config("");
}

static void handle_config_post() {
    logf("HTTP Config Post");
    if (server.method() != HTTP_POST) {
        logf("Postless post");
        return;
    }

    // debug
    //logf("server.args = %d", server.args());
    //for (int i = 0; i < server.args(); i++) {
    //    logf("%s = %s", server.argName(i).c_str(), server.arg(i).c_str());
    //}

    int nc = numConfigSpecs();
    ConfigSpec **cs = configSpecs();
    bool defaults = false;
    bool revert = false;
    bool save = false;
    for (int i = 0; i < server.args(); i++) {
        logf("consider %s = %s", server.argName(i).c_str(), server.arg(i).c_str());
        const char *k = server.argName(i).c_str();
        for (int j = 0; j < nc; j++) {
            if (cs[j]->formname && !strcmp(k, cs[j]->formname)) {
                logf("match %s %s", cs[j]->formname, cs[j]->nvname);
                cs[j]->handler.update(*(cs[j]), server.arg(i));
                break;
            }
        }
        if (!strcmp(k, "defaults"))
            defaults = true;
        if (!strcmp(k, "revert"))
            revert = true;
        if (!strcmp(k, "save"))
            save = true;
    }
    logf("revert %d defaults %d save %d", revert, defaults, save);

    String msg;
    if (revert) {
        reloadConfig();
        msg = "Values restored";
    }
    if (defaults) {
        resetConfig();
        msg = "Factory defaults";
    }
    if (save) {
        logf("Save NV config");
        NVConfig.save();
        msg = "Config saved";
    }

    render_config(msg);
}

void webconfigEnter() {
    server_up = false;
    reboot = 0;
    networkStop();
    networkStartAP();
}

void webconfigPoll() {
    if (server_up) {
        if (reboot && getUptime() >= reboot) {
            logf("Restart from webconfig");
            delay(1000);
            ESP.reset();
        }
        server.handleClient();

    } else {
        if (networkUp()) {
            logf("Network ready");
            server_up = true;
            server.on("/", handle_root);
            server.on("/config", HTTP_GET, handle_config_get);
            server.on("/config", HTTP_POST, handle_config_post);
            server.on("/live", HTTP_GET, handle_live);
            server.on("/restart", HTTP_GET, handle_restart);
            server.begin();
        }
    }
}

void webconfigExit() {
    server_up = false;
    server.stop();
}
