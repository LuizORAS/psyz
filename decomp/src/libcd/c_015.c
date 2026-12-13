#include <common.h>
#include <libcd.h>
#include "libcd_stream.h"

// The ring's records free to read into (id 0) and those read but not taken
// yet, counted to the record that sends the reader back to the ring's start
// (id 1) when the reader is past the writer.
void StRingStatus(short* free_sectors, short* over_sectors) {
    s32 index = StRingSize;

    *free_sectors = 0;
    *over_sectors = StRingIdx1 - StRingIdx3;
    if (*over_sectors < 0) {
        for (index--; index >= 0; index--) {
            if (StRingAddr[index].id == 1) {
                break;
            }
        }
        index++;
        *over_sectors += index;
    }
    for (index--; index >= 0; index--) {
        if (StRingAddr[index].id == 0) {
            (*free_sectors)++;
        }
    }
}
