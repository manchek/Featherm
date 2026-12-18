#ifndef NETMACHINE_H
#define NETMACHINE_H

/** network states */
enum {
    NETWK_OFF = 0,      // initial state; network not in use
    NETWK_START,        // begin network bringup as client with DHCP
    NETWK_RESTART,      // something is broken. wait then retry.
    NETWK_BEGIN_PW,     // begin trying to authenticate with pw
    NETWK_BEGIN_WPS,    // begin trying to authenticate with stored creds
    NETWK_LEARN_WPS,    // try to pair with router
    NETWK_WAIT_WPS,     // waiting for wps
    NETWK_WAITUP,       // waiting for network up after begin
    NETWK_UP,           // network available
    NETWK_AP_START,     // bring up soft AP
    NETWK_AP_UP,        // soft AP up
};

/** start network in client mode, if not already running */
void networkStart();

/** shut down network */
void networkStop();

/** restart network in client mode */
void networkRestart();

/** enter WPS learn mode */
void networkLearnWPS();

/** enter AP mode */
void networkStartAP();

/** true if network up (as client) */
bool networkUp();

/** get network state enum */
int getNetworkState();

/** get uptime of last network state change */
int getNetworkTime();

/** convert state enum to description */
const char *networkStateName( int st );

/** convert WiFi.status() to description */
const char *wifiStatusName( int st );

/**
 * maintain the network state machine, mainly trying to keep WiFi up.
 */
void networkPoll();

#endif /*NETMACHINE_H*/
