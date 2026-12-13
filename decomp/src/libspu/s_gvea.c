#include "libspu_private.h"

// The key state takes the values of the game's version of the library, which
// stores it as 16 bits of keyStat: 1 keyed on and sounding, 3 keyed on and
// silent, 2 keyed off and still sounding, 0 off and silent.
void SpuGetVoiceEnvelopeAttr(int vNum, long* keyStat, short* envx) {
    short envelope = SPUR_RAW(vNum * 8 + 6);

    *envx = envelope;
    if (_spu_keystat & (1 << vNum)) {
        *(short*)keyStat = envelope > 0 ? 1 : 3;
    } else {
        *(short*)keyStat = envelope > 0 ? 2 : 0;
    }
}
