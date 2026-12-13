#include "libspu_private.h"

static u16 volume_mode(short mode) {
    switch (mode) {
    case SPU_VOICE_LINEARIncN:
        return 0x8000;
    case SPU_VOICE_LINEARIncR:
        return 0x9000;
    case SPU_VOICE_LINEARDecN:
        return 0xA000;
    case SPU_VOICE_LINEARDecR:
        return 0xB000;
    case SPU_VOICE_EXPIncN:
        return 0xC000;
    case SPU_VOICE_EXPIncR:
        return 0xD000;
    case SPU_VOICE_EXPDec:
        return 0xE000;
    }
    return 0;
}

// A fixed volume with mode 0, a sweep with modes 1 to 7.
void SpuSetVoiceVolumeAttr(
    int vNum, short volL, short volR, short volModeL, short volModeR) {
    SPUW_RAW(vNum * 8, (volL & 0x7FFF) | volume_mode(volModeL));
    SPUW_RAW(vNum * 8 + 1, (volR & 0x7FFF) | volume_mode(volModeR));
    _spu_Fw1ts();
}
