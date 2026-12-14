#include "ztest.h"
#include <psyz.h>
#include <psyz/gte.h>

#ifdef __psyz
// The GTE against a PS1's: ps1-tests' 1150 cases (gte_hardware_cases.h). Each
// clears the 64 registers, writes its own in order, runs its command (none in
// the 50 cases of the registers alone) and reads the 64 back, as ps1-tests'
// program does on the console; every register must read as the PS1's did.

typedef struct {
    unsigned int input[64], command, output[64];
} GteHardwareCase;

static const GteHardwareCase gte_hardware_cases[] = {
#include "gte_hardware_cases.h"
};

static void WriteRegister(int r, unsigned int value) {
    if (r < 32) {
        Psyz_GteDataWrite(r, value);
    } else {
        Psyz_GteCtrlWrite(r - 32, value);
    }
}

static unsigned int ReadRegister(int r) {
    return r < 32 ? Psyz_GteDataRead(r) : Psyz_GteCtrlRead(r - 32);
}

ZTEST(gte, hardware_cases) {
    int count = sizeof(gte_hardware_cases) / sizeof(*gte_hardware_cases);
    int failed = 0, shown = 0, i, r;
    zexpect_s32_eq(1150, count);
    for (i = 0; i < count; i++) {
        const GteHardwareCase* c = &gte_hardware_cases[i];
        int differs = 0;
        for (r = 0; r < 64; r++) {
            WriteRegister(r, 0);
        }
        for (r = 0; r < 64; r++) {
            WriteRegister(r, c->input[r]);
        }
        if (c->command != 0xFFFFFFFFu) {
            Psyz_GteCommand(c->command & 0x1FFFFFF);
        }
        for (r = 0; r < 64; r++) {
            unsigned int value = ReadRegister(r);
            if (value != c->output[r]) {
                if (shown++ < 16) {
                    zprintf("  case %d (command %08X), register %d: %08X, "
                            "the PS1's %08X\n",
                            i + 1, c->command, r, value, c->output[r]);
                }
                differs = 1;
            }
        }
        failed += differs;
    }
    zexpect_s32_eq(0, failed);
}
#endif
