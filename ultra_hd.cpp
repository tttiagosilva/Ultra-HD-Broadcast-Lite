#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include "winamp_dsp.h"
#include "resource.h"

static HINSTANCE g_instance = NULL;
static bool g_enabled = true;

/* Simple RMS-following gain control.
   This is a lightweight first prototype, not a broadcast loudness standard. */
struct State {
    double envelope;
    double gain;
    double attack_coeff;
    double release_coeff;
    double gain_attack_coeff;
    double gain_release_coeff;
    int sample_rate;
};

static State g_state = {};

static double db_to_linear(double db) {
    return pow(10.0, db / 20.0);
}

static double clampd(double x, double lo, double hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static INT_PTR CALLBACK ConfigProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        CheckDlgButton(dlg, IDC_ENABLE, g_enabled ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            g_enabled = (IsDlgButtonChecked(dlg, IDC_ENABLE) == BST_CHECKED);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void Config(winampDSPModule *module) {
    if (!module || !module->hDllInstance) return;
    DialogBoxParamA(module->hDllInstance, MAKEINTRESOURCEA(IDD_CONFIG),
                    module->hwndParent, ConfigProc, 0);
}

static int Init(winampDSPModule *module) {
    (void)module;
    g_state.envelope = 0.0;
    g_state.gain = 1.0;
    g_state.sample_rate = 44100;
    return 0;
}

static void Quit(winampDSPModule *module) {
    (void)module;
}

/* Winamp DSP API passes signed 16-bit PCM in this callback.
   numsamples is the number of sample frames; nch is channel count. */
static int ModifySamples(winampDSPModule *module, short *samples,
                         int numsamples, int bps, int nch, int srate) {
    (void)module;
    if (!samples || numsamples <= 0 || bps != 16 || (nch != 1 && nch != 2))
        return numsamples;
    if (!g_enabled) return numsamples;

    if (srate < 8000 || srate > 192000) srate = 44100;

    const double dt = 1.0 / (double)srate;
    const double detector_attack = exp(-dt / 0.010);   // 10 ms
    const double detector_release = exp(-dt / 0.300);  // 300 ms
    const double gain_attack = exp(-dt / 0.080);       // 80 ms
    const double gain_release = exp(-dt / 0.700);      // 700 ms
    const double target = db_to_linear(-18.0);         // conservative RMS target
    const double max_gain = db_to_linear(9.0);
    const double min_gain = db_to_linear(-12.0);
    const double ceiling = 32767.0 * db_to_linear(-1.0);

    for (int i = 0; i < numsamples; ++i) {
        double frame_power = 0.0;
        for (int ch = 0; ch < nch; ++ch) {
            double x = (double)samples[i * nch + ch] / 32768.0;
            frame_power += x * x;
        }
        frame_power /= (double)nch;

        double coeff = (frame_power > g_state.envelope)
                     ? detector_attack : detector_release;
        g_state.envelope = coeff * g_state.envelope +
                           (1.0 - coeff) * frame_power;

        double rms = sqrt(g_state.envelope);
        double desired_gain = (rms > 0.0005) ? target / rms : 1.0;
        desired_gain = clampd(desired_gain, min_gain, max_gain);

        coeff = (desired_gain < g_state.gain) ? gain_attack : gain_release;
        g_state.gain = coeff * g_state.gain + (1.0 - coeff) * desired_gain;

        for (int ch = 0; ch < nch; ++ch) {
            double y = (double)samples[i * nch + ch] * g_state.gain;

            /* Fast peak protection. Soft-knee limiting near -1 dBFS. */
            if (y > ceiling) y = ceiling + (y - ceiling) * 0.08;
            if (y < -ceiling) y = -ceiling + (y + ceiling) * 0.08;

            y = clampd(y, -32768.0, 32767.0);
            samples[i * nch + ch] = (short)(y >= 0.0 ? y + 0.5 : y - 0.5);
        }
    }
    return numsamples;
}

static winampDSPModule g_module = {
    "Ultra HD Broadcast Lite (Auto Volume)",
    NULL, NULL, Config, Init, ModifySamples, Quit, NULL
};

static winampDSPModule *GetModule(int which) {
    return (which == 0) ? &g_module : NULL;
}

static winampDSPHeader g_header = {
    DSP_HDRVER,
    "Ultra HD Broadcast Lite",
    GetModule
};

extern "C" __declspec(dllexport)
winampDSPHeader *winampDSPGetHeader2(void) {
    return &g_header;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_instance = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
