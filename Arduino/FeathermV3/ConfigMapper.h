#ifndef CONFIGMAPPER_H
#define CONFIGMAPPER_H

class FormHandler;

class ConfigSpec {
public:
    const char *nvname;
    const char *formname;
    const char *description;
    FormHandler &handler;

    ConfigSpec(
        const char *nvname,
        const char *formname,
        const char *description,
        FormHandler &handler )
    : nvname(nvname), formname(formname), description(description), handler(handler)
    { }
};

class FormHandler {
public:
    virtual void generate_form( ConfigSpec &spec, String &out ) = 0;
    virtual void update( ConfigSpec &spec, String in ) = 0;
};

int numConfigSpecs();
ConfigSpec **configSpecs();

#endif /*CONFIGMAPPER_H*/
