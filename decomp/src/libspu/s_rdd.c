#include "libspu_private.h"

// The game's version of the library reads, with flag 5, the two capture
// buffers of the CD's audio, with 6 those of voices 1 and 3, and with any
// other flag all four, from SPU address 0 (0x100 in eight-byte units for the
// voices' buffers). Returns 1 while the SPU writes the second half of each
// buffer (status bit 11).
long SpuReadDecodedData(SpuDecodeData* d_data, long flag) {
    unsigned char* addr = (unsigned char*)d_data->cd_left;
    unsigned short start = 0;
    unsigned size = sizeof(*d_data);

    switch (flag) {
    case 5:
        size = sizeof(*d_data) / 2;
        break;
    case 6:
        addr = (unsigned char*)d_data->voice1;
        start = 0x100;
        size = sizeof(*d_data) / 2;
        break;
    }
    SPUW(trans_addr, start);
    Psyz_SpuMemRead(start * 8, addr, size);
    _spu_DmaDone();
    return (SPUR(spustat) & 0x800) != 0;
}
