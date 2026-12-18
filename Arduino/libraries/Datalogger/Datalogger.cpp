
#ifdef UNIT_TEST
#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
//typedef char int8_t;
typedef unsigned char uint8_t;

#else
#include <Arduino.h>
#endif

#include <Datalogger.h>

Datalogger::Datalogger(
    int samples,
    int reports )
{
    m_sample_size = samples;
    m_samples = new Sample[samples];
    m_report_size = reports;
    m_reports = new Report[reports];

    m_report_head = 0;
    m_report_tail = 0;
    m_sample_head = 0;
    m_sample_tail = 0;

    m_time = -1;
    m_id[0] = 0;
}

void Datalogger::set_id(
    const char *id )
{
    int n = strlen(id);
    if (n < sizeof(m_id))
        strcpy(m_id, id);
    else
        memcpy(m_id, id, sizeof(m_id));
    m_id[sizeof(m_id)-1] = 0;
}

static int
increment( int size, int value )
{
    if (++value == size)
        value = 0;
    return value;
}

static int
decrement( int size, int value )
{
    if (--value < 0)
        value += size;
    return value;
}

void Datalogger::retire_report()
{
    m_sample_tail = m_reports[m_report_tail].m_head;
    m_report_tail = increment(m_report_size, m_report_tail);
}

void Datalogger::new_report(
    int time )
{
    if (increment(m_report_size, m_report_head) == m_report_tail)
        retire_report();
    int r = m_report_head;
    m_report_head = increment(m_report_size, m_report_head);
    m_reports[r].init(time, m_sample_head);
    //std::cout << "begin_report [" << r << "]\n";
}

bool Datalogger::new_sample(
    const char *id,
    float value )
{
    // if we don't have an open report, just drop sample
    if (m_report_head == m_report_tail)
        return false;
    int r = decrement(m_report_size, m_report_head);
    if (m_reports[r].m_time == -1)
        return false;

    // might need to allocate sample space by deleting old reports
    while (increment(m_sample_size, m_sample_head) == m_sample_tail) {
        if (m_report_tail == r)
            return false;
        retire_report();
    }
    int s = m_sample_head;
    m_sample_head = increment(m_sample_size, m_sample_head);
    m_samples[s].set(id, value);
    m_reports[r].m_head = m_sample_head;
    return true;
}

bool Datalogger::new_sample(
    const char *id,
    int kind,
    float value )
{
    // if we don't have an open report, just drop sample
    if (m_report_head == m_report_tail)
        return false;
    int r = decrement(m_report_size, m_report_head);
    if (m_reports[r].m_time == -1)
        return false;

    // might need to allocate sample space by deleting old reports
    while (increment(m_sample_size, m_sample_head) == m_sample_tail) {
        if (m_report_tail == r)
            return false;
        retire_report();
    }
    int s = m_sample_head;
    m_sample_head = increment(m_sample_size, m_sample_head);
    m_samples[s].set(id, value);
    m_samples[s].m_kind = kind;
    m_reports[r].m_head = m_sample_head;
    return true;
}

bool Datalogger::new_sample(
    const char *id,
    int value,
    int noff,
    int non,
    int changes,
    int duration )
{
    // XXX todo: factor out this common code
    // if we don't have an open report, just drop sample
    if (m_report_head == m_report_tail)
        return false;
    int r = decrement(m_report_size, m_report_head);
    if (m_reports[r].m_time == -1)
        return false;

    // might need to allocate sample space by deleting old reports
    while (increment(m_sample_size, m_sample_head) == m_sample_tail) {
        if (m_report_tail == r)
            return false;
        retire_report();
    }
    int s = m_sample_head;
    m_sample_head = increment(m_sample_size, m_sample_head);
    m_samples[s].set(id, value, noff, non, changes, duration);
    m_reports[r].m_head = m_sample_head;
    return true;
}

void Datalogger::Sample::set(
    const char *id,
    float value )
{
    int n = strlen(id);
    if (n < sizeof(m_id))
        strcpy(m_id, id);
    else
        memcpy(m_id, id, sizeof(m_id));
    m_id[19] = 0;
    m_value = value;
    m_kind = SK_NONE;
}

void Datalogger::Sample::set(
    const char *id,
    int value,
    int noff,
    int non,
    int changes,
    int duration )
{
    int n = strlen(id);
    if (n < sizeof(m_id))
        strcpy(m_id, id);
    else
        memcpy(m_id, id, sizeof(m_id));
    m_id[19] = 0;
    m_kind = SK_SDIGITAL;
    m_value = value ? 1 : 0;
    m_noff = noff;
    m_non = non;
    m_changes = changes;
    m_duration = duration;
}

void Datalogger::get_json( Jsonwriter &w )
{
    char buf[64];
    w.addObject();
    if (m_id[0])
        w.addString("id", m_id);
    if (m_time != -1)
        w.addNumber("uptime", m_time);
    w.addArray("reports");
    int r = m_report_tail;
    while (r != m_report_head) {
        w.addObject();
        w.addNumber("time", m_reports[r].m_time);
        w.addArray("probes");
        int s = m_reports[r].m_tail;
        while (s != m_reports[r].m_head) {
            w.addObject();
            w.addString("id", m_samples[s].get_id());
            if (m_samples[s].m_kind != SK_NONE) {
                const char *k = "";
                switch (m_samples[s].m_kind) {
                case SK_TF:       k = "tf"; break;
                case SK_TC:       k = "tc"; break;
                case SK_RH:       k = "rh"; break;
                case SK_DIGITAL:  k = "d"; break;
                case SK_SDIGITAL: k = "sd"; break;
                case SK_RANGE:    k = "m"; break;
                case SK_20MA:     k = "ma"; break;
                default: break;
                }
                w.addString("kind", k);
            }
            // XXX todo: this junk should move into Sample serializer
            if (m_samples[s].m_kind != SK_SDIGITAL) {
                w.addNumber("value", m_samples[s].get_value(), 2);
            } else {
                w.addObject("value");
                w.addNumber("value", m_samples[s].m_value, 0);
                w.addNumber("off", m_samples[s].m_noff);
                w.addNumber("on", m_samples[s].m_non);
                w.addNumber("change", m_samples[s].m_changes);
                w.addNumber("duration", m_samples[s].m_duration);
                w.endObject();
            }
            w.endObject();

            s = increment(m_sample_size, s);
        }
        w.endArray();
        w.endObject();
        r = increment(m_report_size, r);
    }
    w.endArray();
    w.endObject();
}

void Datalogger::clear()
{
    m_report_head = 0;
    m_report_tail = 0;
    m_sample_head = 0;
    m_sample_tail = 0;
}

#ifdef UNIT_TEST

class OutputConsumer : public Jsonwriter::Consumer {
public:
    int length;
    OutputConsumer() : length(0) { }
    virtual void write( const char *str )
    {
        length += strlen(str);
        std::cout << str;
    }
    virtual void write( const char *str, int len )
    {
        length += len;
        for (int i = 0; i < len; i++)
            std::cout << str[i];
    }
};

class OutputLength : public Jsonwriter::Consumer {
public:
    int length;
    OutputLength() : length(0) { }
    virtual void write( const char *str )
    {
        length += strlen(str);
    }
    virtual void write( const char *str, int len )
    {
        length += len;
    }
};

int
main(
    int argc,
    char **argv )
{
    //std::cout << "Size of Sample: " << sizeof(Datalogger::Sample) << "\n";
    //std::cout << "Size of Report: " << sizeof(Datalogger::Report) << "\n";
    Datalogger logger(40, 5);
    {
        OutputConsumer c;
        Jsonwriter w(c);
        std::cout << "New empty logger\n";
        logger.get_json(w);
        std::cout << "Add id and time\n";
        logger.set_id("logger1234");
        logger.set_time(3);
        w.reset();
        logger.get_json(w);
        std::cout << "Clear id and time\n";
        logger.set_id("");
        logger.set_time(-1);
        w.reset();
        logger.get_json(w);
    }
    if (logger.new_sample("id", 1.0)) {
        std::cout << "FAIL could add sample to nothing\n";
        return 1;
    }
    logger.new_report(1);
    logger.new_sample("abcdefghijklmnopqrstuvwxyz", 1.0);
    for (int i = 1; i <= 100; i++) {
        std::cout << "New report " << 150000 + i << "\n";
        logger.new_report(150000 + i);
        for (int j = 1; j < i % 10 + 1; j++) {
            char buf[16];
            bool rc = false;
            if (j < 9) {
                snprintf(buf, sizeof(buf), "probe%06d", j);
                switch (j) {
                case 1:
                    rc = logger.new_sample(buf, Datalogger::SK_TF, i + j / 10.0);
                    break;
                case 2:
                    rc = logger.new_sample(buf, Datalogger::SK_TC, i + j / 10.0);
                    break;
                case 3:
                    rc = logger.new_sample(buf, Datalogger::SK_RH, i + j / 10.0);
                    break;
                default:
                    rc = logger.new_sample(buf, i + j / 10.0);
                    break;
                }
            } else {
                rc = logger.new_sample("switch", (i % 20) < 10, 1000 - i, i, i / 2, 1000);
            }
            if (!rc) {
                std::cout << "FAIL no room for sample\n";
                return 1;
            }
        }
        OutputLength l;
        Jsonwriter w(l);
        logger.get_json(w);
        std::cout << "Content-length: " << l.length << "\n";

        OutputConsumer c;
        Jsonwriter w2(c);
        logger.get_json(w2);
        std::cout << c.length << "\n";
        if (l.length != c.length) {
            std::cout << "FAIL length mismatch\n";
            return 1;
        }
    }
    return 0;
}

#endif /*UNIT_TEST*/
