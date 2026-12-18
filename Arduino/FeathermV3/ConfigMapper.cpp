
#ifndef UNIT_TEST
#include <Arduino.h>
#include <EEPROM.h>

#else /*UNIT_TEST*/
#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

class String {
    char *m_ptr;
    int m_len;
public:
    String() : m_ptr(0), m_len(0) { }
    ~String() { delete[] m_ptr; }
    String &operator+=( const char * s )
    {
        int l = strlen(s);
        char *p = new char[m_len + l + 1];
        if (m_ptr) {
            strcpy(p, m_ptr);
            delete[] m_ptr;
        }
        p[m_len] = 0;
        strcat(p, s);
        m_ptr = p;
        m_len += l;
    }
    const char *c_str() { return m_ptr ? m_ptr : ""; };
};

#endif /*UNIT_TEST*/

#include <NVConfig.h>

#include "ConfigMapper.h"

#ifdef UNIT_TEST

NVConfigMgr::Cursor
NVConfigMgr::insert( const char *key, const char *value, bool replace )
{
}

const char *NVConfigMgr::get( const char *key, const char *defval )
{
    return key;
}

int NVConfigMgr::get_int( const char *key, int defval ) { return 1; }

NVConfigMgr NVConfig;

#endif /*UNIT_TEST*/

class HeadingFormHandler : public FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out )
    {
        char buf[256];

        snprintf(buf, sizeof(buf),
                "<tr><td colspan=\"2\" align=\"center\"><b>%s</b></td></tr>",
                spec.description);
        out += buf;
    }

    virtual void update( ConfigSpec &spec, String value )
    {
    }
};

class StringFormHandler : public FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out )
    {
        char buf[256];
        bool dirty;
        const char *s = NVConfig.get(dirty, spec.nvname);
        snprintf(buf, sizeof(buf),
                "<tr><td%s>%s</td>"
                "<td><input type=\"text\" name=\"%s\" value=\"%s\"></td></tr>",
                (dirty ? " class=\"dy\"" : ""), spec.description, spec.formname, s);
        out += buf;
    }

    virtual void update( ConfigSpec &spec, String value )
    {
        NVConfig.insert(spec.nvname, value.c_str());
    }
};

class IntFormHandler : public FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out )
    {
        char buf[256];
        bool dirty;
        const char *s = NVConfig.get(dirty, spec.nvname);
        snprintf(buf, sizeof(buf),
                "<tr><td%s>%s</td>"
                "<td><input type=\"text\" name=\"%s\" value=\"%s\"></td></tr>",
                (dirty ? " class=\"dy\"" : ""), spec.description, spec.formname, s);
        out += buf;
    }

    virtual void update( ConfigSpec &spec, String value )
    {
        // validate as an int or don't set
        const char *p = value.c_str();
        if (p[0]) {
            char *endp;
            int v = strtol(p, &endp, 0);  // same rules as NVConfig
            if (endp[0])
                return;
        }
        NVConfig.insert(spec.nvname, value.c_str());
    }
};

class ChoiceFormHandler : public FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out )
    {
        char buf[256];
        bool dirty;
        const char *s = NVConfig.get(dirty, spec.nvname);
        int c = !strcmp(s, "duplicate") ? 2 : 1;
        snprintf(buf, sizeof(buf),
                "<tr><td%s>%s</td><td><fieldset>"
               "<input type=\"radio\" name=\"%s\" value=\"1\" %s>Fallback<br>"
               "<input type=\"radio\" name=\"%s\" value=\"2\" %s>Duplicate</fieldset></td</tr>",
                (dirty ? " class=\"dy\"" : ""), spec.description,
                spec.formname, (c == 1 ? "checked=\"true\"" : ""),
                spec.formname, (c == 2 ? "checked=\"true\"" : ""));
        out += buf;
    }

    virtual void update( ConfigSpec &spec, String value )
    {
        // validate as an int or don't set
        const char *p = value.c_str();
        int v = 0;
        if (p[0]) {
            char *endp;
            v = strtol(p, &endp, 0);  // same rules as NVConfig
            if (endp[0])
                return;
        }
        const char *x = (v == 2) ? "duplicate" : "fallback";
        NVConfig.insert(spec.nvname, x);
    }
};

class BoolFormHandler : public FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out )
    {
        char buf[256];
        bool dirty;
        int c = NVConfig.get_int(dirty, spec.nvname);
        snprintf(buf, sizeof(buf),
                "<tr><td%s>%s</td><td><fieldset>"
               "<input type=\"radio\" name=\"%s\" value=\"0\" %s>Off "
               "<input type=\"radio\" name=\"%s\" value=\"1\" %s>On</fieldset></td</tr>",
                (dirty ? " class=\"dy\"" : ""), spec.description,
                spec.formname, (c == 0 ? "checked=\"true\"" : ""),
                spec.formname, (c != 0 ? "checked=\"true\"" : ""));
        out += buf;
    }

    virtual void update( ConfigSpec &spec, String value )
    {
        // validate as an int or don't set
        const char *p = value.c_str();
        int v = 0;
        if (p[0]) {
            char *endp;
            v = strtol(p, &endp, 0);  // same rules as NVConfig
            if (endp[0])
                return;
        }
        const char *x = v ? "1" : "0";
        NVConfig.insert(spec.nvname, x);
    }
};

HeadingFormHandler zfh;
StringFormHandler sfh;
IntFormHandler ifh;
ChoiceFormHandler cfh;
BoolFormHandler bfh;

/*
 *  this defines the configuration web form.
 *  all these fields are put into a table within the form.
 *
 *              nv cfg name      elt     description             formatter
 */
ConfigSpec c00( 0,               0,      "Network",              zfh );
ConfigSpec c01( "devname",       "nam",  "Optional Unit Name",   sfh );
ConfigSpec c02( "ssid",          "ss",   "WiFi SSID",            sfh );
ConfigSpec c03( "password",      "pw",   "Password",             sfh );    
ConfigSpec c04( "altssid",       "ss2",  "Alternate SSID",       sfh );
ConfigSpec c05( "altpassword",   "pw2",  "Password",             sfh );    
ConfigSpec c06( "fails",         "fai",  "Restart after Fails",  ifh );

ConfigSpec c10( 0,               0,      "Data Collection",      zfh );
ConfigSpec c11( "sample",        "sam",  "Sample Period",        ifh );
ConfigSpec c12( "subsample",     "sub",  "Subsample Period",     ifh );
ConfigSpec c13( "report",        "rep",  "Report Period",        ifh );
ConfigSpec c14( "sysstats",      "sys",  "System Stats Period",  ifh );
ConfigSpec c15( "url",           "url",  "Server URL",           sfh );
ConfigSpec c16( "url2",          "u2",   "Second URL",           sfh );
ConfigSpec c17( "url2use",       "u2u",  "Second URL Use",       cfh );
ConfigSpec c18( "http_timeout",  "hto",  "Server Timeout",       ifh );

ConfigSpec c20( 0,               0,      "Options",                  zfh );
ConfigSpec c21( "ultra",         "ult",  "Enable Ultrasound",        bfh );
ConfigSpec c22( "cloop",         "cl",   "Enable 20mA Current Loop", bfh );
ConfigSpec c23( "cl4ma",         "c4",   "20mA Zero (4mA) Value",    ifh );
ConfigSpec c24( "cl20ma",        "c20",  "20mA Full Scale Value",    ifh );

static ConfigSpec *specs[] = {
    &c00, &c01, &c02, &c03, &c04, &c05, &c06,
    &c10, &c11, &c12, &c13, &c14, &c15, &c16, &c17, &c18,
    &c20, &c21, &c22, &c23, &c24
};

int numConfigSpecs()
{
    return sizeof(specs) / sizeof(specs[0]);
}

ConfigSpec **configSpecs()
{
    return specs;
}

#ifdef UNIT_TEST
int
main(
    int argc,
    char **argv )
{
    String s;
    s += "<form method=\"post\" enctype=\"text/plain\">";
    s += "<table>";

    for (int i = 0; i < sizeof(specs)/sizeof(specs[0]); i++) {
        specs[i]->handler.generate_form(*specs[i], s);
        s += "\n";
    }

s += "</table>";
s += "<input type=\"submit\" value=\"Update Configuration\">";
s += " <button name=\"defaults\" value=\"1\">Restore Defaults</button>";
s += " <button name=\"revert\" value=\"1\">Revert</button>";
s += " <button name=\"save\" value=\"1\">Save</button>";
s += "</form>";
s += "<button onclick=\"gohome()\">Exit</button>";

    std::cout << s.c_str() << "\n";
}
#endif /*UNIT_TEST*/
