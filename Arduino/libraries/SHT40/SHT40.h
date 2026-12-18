#ifndef SHT40_H
#define SHT40_H

/*
 *  SHT40 - library for reading SHT40 temp/RH sensor via I2C.
 */

namespace SHT40 {

/** ASCII representation of a sensor id */
typedef char IDstring[13];

/**
 * state of a particular sensor, passed to most operations.
 * be sure to initialize/finalize at startup, shutdown.
 */
class Sensor {
    char error[64];   // error message from last operation, or empty
    unsigned char id[6];
    unsigned char addr;

public:
    Sensor( unsigned char _addr = 0x44 );

    void getID( IDstring& );
    bool isError() { return error[0] ? true : false; };
    char *getError() { return error; };
    void clearError() { error[0] = 0; };

    /*
     *  sensor can only be used after initializing.
     *  this reads out and stores the sensor id.
     *  must also first initialize I2C (e.g. Wire.begin())
     */
    bool initialize();

    /*
     *  can reinitialize with a different bus address.
     */
    bool initialize( unsigned char _addr );

    /*
     *  do conversion and read out values.
     *  returns true on success, else false (and sets error).
     */
    bool
    readSensor(
        float &temp,
        float &rh );

    unsigned char getAddr() { return addr; }

private:
    void setError( const char *msg );
    bool sendRecv( byte cmd, unsigned char buf[6] );
};

};

#endif /*SHT40_H*/
