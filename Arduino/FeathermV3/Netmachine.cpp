
#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <NVConfig.h>

#include "Platform.h"
#include "Netmachine.h"
#include "Sysstats.h"

static int netwk_state = NETWK_OFF;     // current network state
static int netwk_time = 0;              // time of last state change
static int wifi_status = -1;            // old wifi status to detect change

const char *network_states[] = {
    "OFF",
    "START",
    "RESTART",
    "BEGIN_PW",
    "BEGIN_WPS",
    "LEARN_WPS",
    "WAIT_WPS",
    "WAITUP",
    "UP",
    "AP_START",
    "AP_UP",
};

const char *networkStateName( int st )
{
    if (st >= 0 && st < sizeof(network_states)/sizeof(network_states[0]))
        return network_states[st];
    return "Unknown";
}

const char *wifiStatusName( int st )
{
    switch (st) {
    case WL_NO_SHIELD:       return "NO_SHIELD";
    case WL_IDLE_STATUS:     return "IDLE_STATUS";
    case WL_NO_SSID_AVAIL:   return "NO_SSID_AVAIL";
    case WL_SCAN_COMPLETED:  return "SCAN_COMPLETED";
    case WL_CONNECTED:       return "CONNECTED";
    case WL_CONNECT_FAILED:  return "CONNECT_FAILED";
    case WL_CONNECTION_LOST: return "CONNECTION_LOST";
    case WL_WRONG_PASSWORD:  return "WRONG_PASSWORD";
    case WL_DISCONNECTED:    return "DISCONNECTED";
    default: break;
    }
    return "Unknown";
}

static void set_network_state( int st )
{
    char buf[64];
    if (st != netwk_state) {
        ++sysstats.net_state_changes;
        logf("Net state %d(%s) -> %d(%s)",
            netwk_state, networkStateName(netwk_state),
            st, networkStateName(st));
    }
    netwk_state = st;
    netwk_time = getUptime();
}

static void set_wifi_status()
{
    int st = WiFi.status();
    if (st != wifi_status) {
        logf("WiFi status %d(%s) -> %d(%s)",
                wifi_status, wifiStatusName(wifi_status),
                st, wifiStatusName(st));
        wifi_status = st;
    }
}

static void count_failure()
{
    int thres = NVConfig.get_int("fails", 10);
    ++sysstats.net_fail_count;
    logf("Network fail count %d", sysstats.net_fail_count);
    if (thres > 0 && sysstats.net_fail_count >= thres) {
        logf("Network fail count threshold, restarting");
        delay(500);
        ESP.reset();
    }
}

void networkStart()
{
    if (netwk_state == NETWK_OFF)
        set_network_state(NETWK_START);
}

void networkStop()
{
    blueLED(false);
    if (!strcmp("wps", NVConfig.get("auth"))) {
        WiFi.disconnect(true, false);
    } else {
        WiFi.disconnect(true, true);
    }
    //WiFi.mode(WIFI_OFF);
    set_network_state(NETWK_OFF);
}

void networkRestart()
{
    set_network_state(NETWK_RESTART);
}

void networkLearnWPS()
{
    set_network_state(NETWK_LEARN_WPS);
}

void networkStartAP()
{
    if (netwk_state != NETWK_OFF)
        networkStop();
    logf("Network start AP");
    set_network_state(NETWK_AP_START);
}

bool networkUp()
{
    return netwk_state == NETWK_UP || netwk_state == NETWK_AP_UP;
}

int getNetworkState() {
    return netwk_state;
}

int getNetworkTime() {
    return netwk_time;
}

void networkPoll()
{
    switch (netwk_state) {
    case NETWK_OFF:
        break;

    case NETWK_START:
        set_wifi_status();
        if (wifi_status == WL_NO_SHIELD) {
            logf("No WiFi HW");
            set_network_state(NETWK_RESTART);
        } else {
            if (!strcmp("wps", NVConfig.get("auth"))) {
                set_network_state(NETWK_BEGIN_WPS);
            } else {
                set_network_state(NETWK_BEGIN_PW);
            }
        }
        break;

    case NETWK_RESTART:
        blueLED(getUptime() & 1 ? true : false);
        if (getUptime() >= netwk_time + 60) {
            if (!strcmp("wps", NVConfig.get("auth"))) {
                WiFi.disconnect(true, false);
            } else {
                WiFi.disconnect(true, true);
            }
            set_network_state(NETWK_START);
        }
        break;

    case NETWK_BEGIN_PW:
    {
        const char *ssid = NVConfig.get("ssid");
        const char *pass = NVConfig.get("password");
        if (ssid[0]) {
            logf("Attempting SSID: %s", ssid);
            WiFi.begin(ssid, pass);
            set_network_state(NETWK_WAITUP);
        } else {
            logf("No SSID configured");
            set_network_state(NETWK_RESTART);
        }
        break;
    }

    case NETWK_BEGIN_WPS:
        WiFi.begin();
        set_network_state(NETWK_WAITUP);
        break;

    case NETWK_WAITUP:
    {
        blueLED(true);
        set_wifi_status();
        if (wifi_status == WL_CONNECTED) {
            set_network_state(NETWK_UP);
        } else if (getUptime() >= netwk_time + 60) {
            logf("Net wait for up timed out");
            set_network_state(NETWK_RESTART);
            count_failure();
        }
        break;
    }

    case NETWK_UP:
        set_wifi_status();
        if (wifi_status != WL_CONNECTED) {
            set_network_state(NETWK_RESTART);
            count_failure();
        } else {
            blueLED(false);
            if (getUptime() >= netwk_time + 60)
                set_network_state(NETWK_UP);
            redLED(true);
            delay(50);
            redLED(false);
        }
        break;

    case NETWK_LEARN_WPS:
        blueLED(true);
        WiFi.disconnect(true, true);
        delay(500);
        WiFi.beginWPSConfig();
        set_network_state(NETWK_WAIT_WPS);
        break;

    case NETWK_WAIT_WPS:
        set_wifi_status();
        if (wifi_status == WL_CONNECTED) {
            set_network_state(NETWK_UP);
        } else if (getUptime() >= netwk_time + 60) {
            logf("Net wait for up timed out");
            set_network_state(NETWK_RESTART);
            count_failure();
        }
        blueLED(true);
        delay(200);
        blueLED(false);
        delay(200);
        blueLED(true);
        delay(200);
        blueLED(false);
        break;

    case NETWK_AP_START:
    {
        blueLED(true);
        // all this junk should be in a common place
        uint8_t mac[6];
        WiFi.macAddress(mac);
        char macstring[20];
        snprintf(macstring, sizeof(macstring), "%02x:%02x:%02x:%02x:%02x:%02x",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        logf("MAC %s", macstring);
        char ssid[20];
        snprintf(ssid, sizeof(ssid), "Featherm%02X%02X%02X", 0xff & mac[3], 0xff & mac[4], 0xff & mac[5]);
        logf("Start AP SSID %s", ssid);
        WiFi.softAP(ssid);
        IPAddress a = WiFi.softAPIP();
        logf("AP IP %d.%d.%d.%d", a[0], a[1], a[2], a[3]);
        set_network_state(NETWK_AP_UP);
        blueLED(false);
        break;
    }

    case NETWK_AP_UP:
        set_wifi_status();
        blueLED(getUptime() & 1 ? true : false);
        break;

    }
}

