#pragma once
#include <windows.h>

#define DSP_HDRVER 0x20

typedef struct winampDSPModule {
    char *description;
    HWND hwndParent;
    HINSTANCE hDllInstance;
    void (*Config)(struct winampDSPModule *this_mod);
    int (*Init)(struct winampDSPModule *this_mod);
    int (*ModifySamples)(struct winampDSPModule *this_mod, short int *samples,
                         int numsamples, int bps, int nch, int srate);
    void (*Quit)(struct winampDSPModule *this_mod);
    void *userData;
} winampDSPModule;

typedef struct {
    int version;
    char *description;
    winampDSPModule* (*getModule)(int);
} winampDSPHeader;
